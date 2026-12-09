/* ============================================================================
 * servo_mode.c —— 档位状态机
 *
 * 职责：决定"当前该是什么档位"，并把结果推给灯和舵机。
 *       它是唯一同时认识 Led、Servo、Light 的模块。
 *
 * 谁调我：任务表每 1 ms 调 ServoMode_Task()
 *          key.c 调 ServoMode_TrySelect / BlinkFaster / BlinkSlower
 *
 * 规则（电平驱动：每 1 ms 按当前输入重算，不保存"上次挡光"这类边沿状态）：
 *   传感器故障（DO/AO 结论矛盾）：红灯常亮 + 停止，优先级最高
 *   挡光                        ：红灯闪 + 停止，lastMode 保持不动
 *   正常                        ：回到 lastMode
 *   按键选档时若正在故障或挡光，直接拒绝（连 lastMode 都不记）
 * ==========================================================================*/

#include "servo_mode.h"
#include "led.h"
#include "light.h"

/* ---- 状态表：一行就是一个档位的全部表现 ------------------------------- */
/* 下标 = ServoMode 的值（HOLD=0 / SLOW=1 / FAST=2），必须与枚举顺序一致 */
typedef struct
{
    LedColor  color;   /* 这个档位亮哪个灯 */
    ServoMode servo;   /* 这个档位让舵机怎么走 */
} ModeEntry;

static const ModeEntry k_modes[3] =
{
    { LED_RED,    SERVO_IDLE },   /* 0 停止：红灯 + 回中位 */
    { LED_YELLOW, SERVO_SLOW },   /* 1 慢速：黄灯 + 慢扫 */
    { LED_GREEN,  SERVO_FAST },   /* 2 快速：绿灯 + 快扫 */
};

#define BLINK_HALF_SLOW_MS  500u
#define BLINK_HALF_FAST_MS  100u

/* ---- 状态实例：本模块唯一的可变变量 ----------------------------------- */
static volatile ServoModeState s_mode;

/* ---- 内部类型：运行状态 ------------------------------------------------- */
/* 由光敏两路输入推导出来的三选一。加"第四种"时：枚举加一项 + Task 里给条件 +
   switch 加一个 case；漏加 case 会被 -Wswitch 抓到 */
typedef enum
{
    RUN_NORMAL = 0,     /* 正常：按用户选的档跑 */
    RUN_STOP,           /* 挡光：红灯闪 + 停止 */
    RUN_ERROR           /* 传感器故障：红灯常亮 + 停止 */
} RunState;

/* ---- 内部函数 ---------------------------------------------------------- */

/* 改"舵机模式"，不碰 lastMode。
   光敏停机用它（高权限），按键生效时也用它 */
static void ServoMode_ApplyMode(ServoMode mode)
{
    Servo_SetMode(k_modes[mode].servo);
}

/* 改闪烁半周期。闪烁不受挡光限制，随时可调 */
static void ServoMode_SetBlinkHalfMs(uint16_t halfMs)
{
    s_mode.blinkHalfMs = halfMs;
    Led_SetBlinkPeriod(halfMs);
}

/* ---- 对外接口 ---------------------------------------------------------- */

void ServoMode_Init(void)
{
    s_mode.lastMode    = SERVO_IDLE;
    s_mode.blinkHalfMs = BLINK_HALF_SLOW_MS;
    s_mode.sensorError = false;

    Led_SetBlinkPeriod(s_mode.blinkHalfMs);
    Servo_SetMode(k_modes[SERVO_IDLE].servo);
    Led_Set(k_modes[SERVO_IDLE].color, LED_SHOW_BLINK);
}

void ServoMode_Task(void)
{
    bool     doObstacle = Light_IsObstacle();
    uint16_t adcRaw     = Light_GetAdc();

    /* 由两路输入推导运行状态：故障 > 挡光 > 正常。
       一致性判据的两条都是"不可能发生"的组合（DO 断线卡 1 / AO 断线卡高等），
       中间的正常过渡区不参与判断，所以不会因为环境变暗而误报 */
    RunState runState = RUN_NORMAL;

    if ((doObstacle  && (adcRaw <= LIGHT_ADC_BRIGHT_MAX)) ||
        (!doObstacle && (adcRaw >= LIGHT_ADC_DARK_MIN)))
    {
        runState = RUN_ERROR;
    }
    else if (doObstacle)
    {
        runState = RUN_STOP;
    }

    /* 按键判据只看"是不是故障"，挡光由 Select 里直接读 DO */
    s_mode.sensorError = (runState == RUN_ERROR);

    switch (runState)
    {
        case RUN_ERROR:     /* 故障：最高优先级，打断串口命令运动 + 红灯常亮 */
            Servo_AbortMotion();
            ServoMode_ApplyMode(SERVO_IDLE);
            Led_Set(LED_RED, LED_SHOW_STEADY);
            break;

        case RUN_STOP:      /* 挡光：同样打断串口命令运动 + 红灯闪 */
            Servo_AbortMotion();
            ServoMode_ApplyMode(SERVO_IDLE);
            Led_Set(LED_RED, LED_SHOW_BLINK);
            break;

        case RUN_NORMAL:    /* 正常：回到用户选的档 */
            ServoMode_ApplyMode(s_mode.lastMode);
            Led_Set(k_modes[s_mode.lastMode].color, LED_SHOW_BLINK);
            break;

        /* 不写 default：以后加新状态，-Wswitch 会警告 */
    }
}

void ServoMode_TrySelect(ServoMode mode)
{
    /* 故障或挡光期间按键完全无效：不改档、也不记 lastMode */
    if (s_mode.sensorError || Light_IsObstacle())
    {
        return;
    }

    /* 按键优先于 hold：但命令运动进行中按键无效，等到位后才让位 */
    if (Servo_IsMoving())
    {
        return;
    }

    Servo_AbortMotion();

    s_mode.lastMode = mode;         /* 先记住用户的选择 */
    ServoMode_ApplyMode(mode);      /* 再真正生效 */
}

void ServoMode_BlinkFaster(void)
{
    ServoMode_SetBlinkHalfMs(BLINK_HALF_FAST_MS);
}

void ServoMode_BlinkSlower(void)
{
    ServoMode_SetBlinkHalfMs(BLINK_HALF_SLOW_MS);
}

ServoModeStatus ServoMode_GetStatus(void)
{
    if (s_mode.sensorError)
    {
        return SERVO_MODE_ERROR;
    }

    if (Light_IsObstacle())
    {
        return SERVO_MODE_BLOCKED;
    }

    return SERVO_MODE_READY;
}
