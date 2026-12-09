/* ============================================================================
 * servo.c —— 舵机层
 *
 * 职责：把"当前模式"变成 TIM3 的脉宽，每 20 ms 走一步。
 *       不知道档位、不知道颜色、不读光敏。
 *
 * 谁调我：任务表每 20 ms 调 Servo_Task()
 *          ServoMode 模块调 Servo_SetMode() 换模式
 *
 * 为什么是 20 ms：舵机信号是 50 Hz，每 20 ms 才读一次脉宽。
 *                 比 20 ms 更快它不看，更慢就丢帧、动作变顿。
 * ==========================================================================*/

#include "servo.h"
#include "tim.h"

/* ---- 硬件参数 ---------------------------------------------------------- */
#define SERVO_CH          TIM_CHANNEL_2   /* PA7，TIM3_CH2 */
#define SERVO_MIN_US      500u            /* 位置下限 */
#define SERVO_MID_US      1500u           /* 中位 */
#define SERVO_MAX_US      2500u           /* 位置上限 */

/* ---- 速度参数（改速度只改这三个数）------------------------------------ */
#define SERVO_SWEEP_SPEED_SLOW  10u   /* 慢扫每步 µs → 2000 µs 需 200 步 = 4 s 单向 */
#define SERVO_SWEEP_SPEED_FAST  40u   /* 快扫每步 µs → 2000 µs 需  50 步 = 1 s 单向 */
#define SERVO_MID_STEP          10u   /* 回中位每步 µs，与扫描步长独立 */

/* ---- 状态实例：本模块唯一的可变变量 ----------------------------------- */
/* static：内部链接，只有本文件能访问；volatile：无中断改写，但保持与 Led 模块一致的写法 */
static volatile Servo s_servo;

/* ---- 命令运动状态 ------------------------------------------------------ */
/* moving：正在按命令走
   hold  ：命令运动已结束（或 STOP），停在原地，压住"档位分支"不让它把舵机拉走 */
typedef struct
{
    bool     moving;
    bool     hold;
    uint16_t targetUs;
    uint16_t stepUs;
    uint8_t  tickEvery;     /* 每几个 20 ms 走一步 */
    uint8_t  tickCount;
} ServoMotion;

static ServoMotion s_motion;

/* ---- 内部函数 ---------------------------------------------------------- */

/* 把位置夹到 500~2500 µs */
static uint16_t Servo_ClampUs(int32_t positionUs)
{
    if (positionUs < (int32_t)SERVO_MIN_US)
    {
        return SERVO_MIN_US;
    }
    if (positionUs > (int32_t)SERVO_MAX_US)
    {
        return SERVO_MAX_US;
    }

    return (uint16_t)positionUs;
}

/* 唯一写 TIM3 CCR 的地方。先夹紧，防止越界打舵机限位 */
static void Servo_SetPulse(uint16_t positionUs)
{
    if (positionUs < SERVO_MIN_US)
    {
        positionUs = SERVO_MIN_US;
    }
    if (positionUs > SERVO_MAX_US)
    {
        positionUs = SERVO_MAX_US;
    }

    __HAL_TIM_SET_COMPARE(&htim3, SERVO_CH, positionUs);
}

/* 朝中位移动一步；离得不足一步就直接到位，避免在中位附近来回抖 */
static void Servo_MoveToMid(void)
{
    if (s_servo.positionUs > SERVO_MID_US)
    {
        uint16_t distance = (uint16_t)(s_servo.positionUs - SERVO_MID_US);

        if (distance <= SERVO_MID_STEP)
        {
            s_servo.positionUs = SERVO_MID_US;
        }
        else
        {
            s_servo.positionUs = (uint16_t)(s_servo.positionUs - SERVO_MID_STEP);
        }
    }
    else if (s_servo.positionUs < SERVO_MID_US)
    {
        uint16_t distance = (uint16_t)(SERVO_MID_US - s_servo.positionUs);

        if (distance <= SERVO_MID_STEP)
        {
            s_servo.positionUs = SERVO_MID_US;
        }
        else
        {
            s_servo.positionUs = (uint16_t)(s_servo.positionUs + SERVO_MID_STEP);
        }
    }
}

/* 沿扫描方向走一步；撞到 500 或 2500 先夹住，下一帧再掉头 */
static void Servo_SweepStep(uint16_t stepUs)
{
    switch (s_servo.sweepDirection)
    {
        case SWEEP_UP:
            s_servo.positionUs = (uint16_t)(s_servo.positionUs + stepUs);

            if (s_servo.positionUs >= SERVO_MAX_US)
            {
                s_servo.positionUs = SERVO_MAX_US;
                s_servo.sweepDirection = SWEEP_DOWN;
            }
            break;

        case SWEEP_DOWN:
            s_servo.positionUs = (uint16_t)(s_servo.positionUs - stepUs);

            if (s_servo.positionUs <= SERVO_MIN_US)
            {
                s_servo.positionUs = SERVO_MIN_US;
                s_servo.sweepDirection = SWEEP_UP;
            }
            break;

        /* 不写 default：以后加新方向，-Wswitch 会警告 */
    }
}

/* 命令运动走一步（每 20 ms 调一次）：
   先按 tickEvery 分频；剩余不足一步就一次落位，避免在目标附近来回抖 */
static void Servo_RunMotion(void)
{
    int32_t  remain;
    uint32_t step;

    s_motion.tickCount++;

    if (s_motion.tickCount < s_motion.tickEvery)
    {
        return;
    }
    s_motion.tickCount = 0u;

    remain = (int32_t)s_motion.targetUs - (int32_t)s_servo.positionUs;

    if (remain == 0)
    {
        s_motion.moving = false;        /* 到位：hold 仍为 true，停在这里 */
        return;
    }

    step = (remain > 0) ? (uint32_t)remain : (uint32_t)(-remain);

    if (step > (uint32_t)s_motion.stepUs)
    {
        step = s_motion.stepUs;
    }

    if (remain > 0)
    {
        s_servo.positionUs = (uint16_t)(s_servo.positionUs + step);
    }
    else
    {
        s_servo.positionUs = (uint16_t)(s_servo.positionUs - step);
    }
}

/* ---- 对外接口 ---------------------------------------------------------- */

void Servo_Init(void)
{
    HAL_TIM_PWM_Start(&htim3, SERVO_CH);

    s_servo.mode           = SERVO_IDLE;
    s_servo.positionUs     = SERVO_MID_US;
    s_servo.sweepDirection = SWEEP_UP;

    s_motion.moving    = false;
    s_motion.hold      = false;
    s_motion.targetUs  = SERVO_MID_US;
    s_motion.stepUs    = SERVO_MID_STEP;
    s_motion.tickEvery = 1u;
    s_motion.tickCount = 0u;

    Servo_SetPulse(s_servo.positionUs);
}

void Servo_Task(void)
{
    if (s_motion.moving)
    {
        Servo_RunMotion();          /* 命令运动优先 */
    }
    else if (!s_motion.hold)
    {
        /* 不写 default：以后加新模式忘了处理，编译器会用 -Wswitch 提醒 */
        switch (s_servo.mode)
        {
            case SERVO_IDLE:
                Servo_MoveToMid();
                break;

            case SERVO_SLOW:
                Servo_SweepStep(SERVO_SWEEP_SPEED_SLOW);
                break;

            case SERVO_FAST:
                Servo_SweepStep(SERVO_SWEEP_SPEED_FAST);
                break;
        }
    }
    else
    {
        /* 命令运动结束 / STOP：停在原地，不动 */
    }

    Servo_SetPulse(s_servo.positionUs);
}

void Servo_SetMode(ServoMode mode)
{
    /* 只记模式，不动位置：切换瞬间角度不跳变；方向也不重置，从当前位置连续走 */
    s_servo.mode = mode;
}

uint16_t Servo_GetPosition(void)
{
    return s_servo.positionUs;
}

void Servo_MoveTo(uint16_t targetUs, uint16_t stepUs, uint8_t tickEvery)
{
    if ((stepUs == 0u) || (tickEvery == 0u))
    {
        return;                     /* 参数由 cmd 层校验，这里再兜一层 */
    }

    s_motion.targetUs  = Servo_ClampUs((int32_t)targetUs);
    s_motion.stepUs    = stepUs;
    s_motion.tickEvery = tickEvery;
    s_motion.tickCount = 0u;
    s_motion.moving    = true;
    s_motion.hold      = true;
}

void Servo_MoveBy(int16_t deltaUs, uint16_t stepUs, uint8_t tickEvery)
{
    int32_t target = (int32_t)s_servo.positionUs + (int32_t)deltaUs;

    Servo_MoveTo(Servo_ClampUs(target), stepUs, tickEvery);
}

void Servo_StopMotion(void)
{
    s_motion.moving   = false;
    s_motion.hold     = true;
    s_motion.targetUs = s_servo.positionUs;   /* GET 里"目标 = 当前" */
}

void Servo_AbortMotion(void)
{
    s_motion.moving   = false;
    s_motion.hold     = false;                /* 交回档位分支 */
    s_motion.targetUs = s_servo.positionUs;
}

bool Servo_IsMoving(void)
{
    return s_motion.moving;
}

uint16_t Servo_GetTarget(void)
{
    return s_motion.targetUs;
}

bool Servo_IsValidTarget(uint16_t targetUs)
{
    return (targetUs >= SERVO_MIN_US) && (targetUs <= SERVO_MAX_US);
}

uint16_t Servo_GetTravelUs(void)
{
    return (uint16_t)(SERVO_MAX_US - SERVO_MIN_US);
}
