/* ============================================================================
 * servo_mode.c —— 档位状态机
 *
 * 职责：决定"当前该是什么档位"，并把结果推给灯和舵机。
 *       它是唯一同时认识 Led、Servo、Light 的模块。
 *
 * 谁调我：任务表每 1 ms 调 ServoMode_Task()
 *          key.c 调 ServoMode_Select / BlinkFaster / BlinkSlower
 *
 * 规则：
 *   按键选档：挡光时不生效（连 LastMode 都不记）；否则 LastMode = 新档，立即生效
 *   光敏遮挡：强制进停止档，LastMode 保持不动
 *   遮挡消失：回到 LastMode
 * ==========================================================================*/

#include "servo_mode.h"
#include "led.h"
#include "light.h"

/* ---- 状态表：一行就是一个档位的全部表现 ------------------------------- */
/* 下标 = ServoMode 的值（HOLD=0 / SLOW=1 / FAST=2），必须与枚举顺序一致 */
typedef struct
{
    LedColor  Color;   /* 这个档位亮哪个灯 */
    ServoMode Servo;   /* 这个档位让舵机怎么走 */
} ModeEntry;

static const ModeEntry k_modes[3] =
{
    { LED_RED,    SERVO_HOLD },   /* 0 停止：红灯 + 回中位 */
    { LED_YELLOW, SERVO_SLOW },   /* 1 慢速：黄灯 + 慢扫 */
    { LED_GREEN,  SERVO_FAST },   /* 2 快速：绿灯 + 快扫 */
};

#define BLINK_HALF_MS_SLOW  500U
#define BLINK_HALF_MS_FAST  100U

/* ---- 状态实例：本模块唯一的可变变量 ----------------------------------- */
static volatile ServoModeState s_mode;

/* ---- 内部函数 ---------------------------------------------------------- */

/* 只改"当前档 + 舵机模式"，不碰 LastMode。
   光敏停机用它（高权限），按键生效时也用它 */
static void ServoMode_ApplyMode(ServoMode mode)
{
    s_mode.CurrentMode = mode;
    Servo_SetMode(k_modes[mode].Servo);
}

/* 改闪烁半周期。闪烁不受挡光限制，随时可调 */
static void ServoMode_SetBlinkHalfMs(uint16_t halfMs)
{
    s_mode.BlinkHalfMs = halfMs;
    Led_SetSpeed(halfMs);
}

/* ---- 对外接口 ---------------------------------------------------------- */

void ServoMode_Init(void)
{
    s_mode.CurrentMode       = SERVO_HOLD;
    s_mode.LastMode          = SERVO_HOLD;
    s_mode.BlinkHalfMs       = BLINK_HALF_MS_SLOW;
    s_mode.StoppedByLight    = 0U;
    s_mode.LastLightObstacle = 0U;

    Led_SetSpeed(s_mode.BlinkHalfMs);
    Servo_SetMode(k_modes[SERVO_HOLD].Servo);
    Led_Set(k_modes[SERVO_HOLD].Color);
}

void ServoMode_Task(void)
{
    /* ① 光敏跳变检测：Light 只报当前值，跳变在这里判断 */
    uint8_t lightObstacle = Light_IsObstacle();

    if (lightObstacle != s_mode.LastLightObstacle)
    {
        s_mode.LastLightObstacle = lightObstacle;

        if (lightObstacle)
        {
            s_mode.StoppedByLight = 1U;
            ServoMode_ApplyMode(SERVO_HOLD);        /* 挡光：强制停机，LastMode 不动 */
        }
        else
        {
            s_mode.StoppedByLight = 0U;
            ServoMode_ApplyMode(s_mode.LastMode);   /* 移开：回到用户最后选的档 */
        }
    }

    /* ② 把当前档位的颜色推到灯上（Led 内部去重，没变就不写寄存器）*/
    Led_Set(k_modes[s_mode.CurrentMode].Color);
}

void ServoMode_Select(ServoMode mode)
{
    if (s_mode.StoppedByLight)
    {
        return;                     /* 挡光期间按键完全无效：不改档、也不记 LastMode */
    }

    s_mode.LastMode = mode;         /* 先记住用户的选择 */
    ServoMode_ApplyMode(mode);      /* 再真正生效 */
}

void ServoMode_BlinkFaster(void)
{
    ServoMode_SetBlinkHalfMs(BLINK_HALF_MS_FAST);
}

void ServoMode_BlinkSlower(void)
{
    ServoMode_SetBlinkHalfMs(BLINK_HALF_MS_SLOW);
}
