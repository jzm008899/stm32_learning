/* ============================================================================
 * motor.c —— 电机层（执行器）
 *
 * 职责：把"当前档位/当前命令"变成 TIM3 的占空比和 PB8/PB9 的电平。
 *       不知道档位含义、不知道颜色、不读光敏、不认识串口命令。
 *
 * 谁调我：任务表每 20 ms 调 Motor_Task()
 *          motor_mode 模块调 Motor_SetMode() 换档
 *          cmd 模块调 Motor_Run() / Motor_Stop()
 *
 * 单位：对外一律「0.1 圈/秒」和「秒」。
 *       占空比是本模块内部的派生量，由标定的 MOTOR_RPM_FULL 反算，
 *       时间片（20 ms）更是纯内部概念，都不出这个文件。
 *
 * 只正转（D9）：方向脚恒定 AIN1=H / AIN2=L，没有换向逻辑，
 *               所以也没有"换向前先滑行"这种时序保护——那种风险已被设计规避。
 * ==========================================================================*/

#include "motor.h"
#include "main.h"
#include "tim.h"

/* 1 秒 = 50 个 20 ms 时间片。任务表就是按 20 ms 调 Motor_Task 的 */
#define MOTOR_TICKS_PER_SEC 50u

/* ---- 桥臂状态 ---------------------------------------------------------- */
/* 真值表（方案 §2.2）：
   OFF  : AIN1=L, AIN2=L → 输出关断（高阻）
   DRIVE: AIN1=H, AIN2=L → 按 PWM 正转
   BRAKE: AIN1=H, AIN2=H → 绕组短接，制动 */
typedef enum
{
    MOTOR_BRIDGE_OFF = 0,
    MOTOR_BRIDGE_DRIVE,
    MOTOR_BRIDGE_BRAKE
} MotorBridge;

/* ---- 状态实例：本模块唯一的可变变量 ----------------------------------- */
/* mode/appliedDuty/bridge 记的是"已下发到硬件的事实"，用来去重：
   每个 20 ms 都写一遍 CCR 没有意义，而且会让示波器上看到毛刺 */
typedef struct
{
    MotorMode   mode;           /* 当前档位 */
    uint16_t    appliedDuty;    /* 已写进 CCR 的占空比（千分比）*/
    MotorBridge bridge;         /* 已写进方向脚的桥臂状态 */
} Motor;

static volatile Motor s_motor;

/* ---- 命令运动状态 ------------------------------------------------------ */
/* running    ：正在按命令走
   hold       ：命令结束/STOP 后停住，压住档位分支
   continuous ：秒数给 0，常态转，不判终点
   total/done ：时间片计数，只在本文件里用 */
typedef struct
{
    bool     running;
    bool     hold;
    bool     continuous;
    uint32_t total;         /* 本次运动的时间片总数；continuous 时无意义 */
    uint32_t done;          /* 已走的时间片数 */
    uint16_t seconds;       /* 用户下达的秒数（0 = 常态转，只用于回显）*/
    uint16_t speedDs;       /* 用户下达的 0.1 圈/秒 */
} MotorMotion;

static MotorMotion s_motion;

/* ---- 内部函数 ---------------------------------------------------------- */

/* 全工程唯一写 TIM3 CCR 的地方。duty 是千分比，CCR 是计数值 */
static void Motor_SetDuty(uint16_t duty)
{
    uint32_t ccr;

    if (duty > MOTOR_DUTY_MAX)
    {
        duty = MOTOR_DUTY_MAX;
    }

    if (duty == s_motor.appliedDuty)
    {
        return;                     /* 和已下发的一样，不重复写寄存器 */
    }

    ccr = ((uint32_t)duty * (MOTOR_ARR + 1u)) / MOTOR_DUTY_MAX;

    if (ccr > MOTOR_ARR)
    {
        ccr = MOTOR_ARR;            /* 1000‰ 落在 99.97%，避开"CCR>ARR 恒高"的边界 */
    }

    __HAL_TIM_SET_COMPARE(&htim3, MOTOR_CH, ccr);

    s_motor.appliedDuty = duty;
}

/* 全工程唯一写 PB8/PB9 的地方 */
static void Motor_SetBridge(MotorBridge bridge)
{
    if (bridge == s_motor.bridge)
    {
        return;
    }

    switch (bridge)
    {
        case MOTOR_BRIDGE_OFF:
            HAL_GPIO_WritePin(MOTOR_AIN1_GPIO_Port, MOTOR_AIN1_Pin, GPIO_PIN_RESET);
            HAL_GPIO_WritePin(MOTOR_AIN2_GPIO_Port, MOTOR_AIN2_Pin, GPIO_PIN_RESET);
            break;

        case MOTOR_BRIDGE_DRIVE:
            HAL_GPIO_WritePin(MOTOR_AIN1_GPIO_Port, MOTOR_AIN1_Pin, GPIO_PIN_SET);
            HAL_GPIO_WritePin(MOTOR_AIN2_GPIO_Port, MOTOR_AIN2_Pin, GPIO_PIN_RESET);
            break;

        case MOTOR_BRIDGE_BRAKE:
            HAL_GPIO_WritePin(MOTOR_AIN1_GPIO_Port, MOTOR_AIN1_Pin, GPIO_PIN_SET);
            HAL_GPIO_WritePin(MOTOR_AIN2_GPIO_Port, MOTOR_AIN2_Pin, GPIO_PIN_SET);
            break;

        /* 不写 default：以后加新桥臂状态，-Wswitch 会警告 */
    }

    s_motor.bridge = bridge;
}

/* 转速（0.1 圈/秒）→ 占空比（千分比）：
   满转速 r/min 对应满占空比，转速与占空比按线性模型换算（开环假设）
   duty = speedDs / 10 × 60 / RPM_FULL × 1000 = speedDs × 6000 / RPM_FULL
   加一半做四舍五入：截断会让低速段少给占空比，正好落在死区里更不容易转 */
static uint16_t Motor_DutyForSpeed(uint16_t speedDs)
{
    uint32_t duty;

    duty = ((uint32_t)speedDs * 6000u + ((uint32_t)MOTOR_RPM_FULL / 2u)) / (uint32_t)MOTOR_RPM_FULL;

    if (duty > MOTOR_DUTY_MAX)
    {
        duty = MOTOR_DUTY_MAX;
    }

    return (uint16_t)duty;
}

/* 开始按某个转速转：先给定方向，再给占空比 */
static void Motor_ApplyRun(uint16_t speedDs)
{
    Motor_SetBridge(MOTOR_BRIDGE_DRIVE);
    Motor_SetDuty(Motor_DutyForSpeed(speedDs));
}

/* 停车：先把占空比清 0，再短接制动。
   顺序不能反——先制动再清 CCR，中间那一瞬间还是有驱动的 */
static void Motor_ApplyStop(void)
{
    Motor_SetDuty(0u);
    Motor_SetBridge(MOTOR_BRIDGE_BRAKE);
}

/* 本次运动的进度从哪来。开环 = 时间片计数；将来上编码器只改这一个函数（§3.5）*/
static uint32_t Motor_ReadProgress(void)
{
    return s_motion.done;
}

/* ---- 对外接口 ---------------------------------------------------------- */

void Motor_Init(void)
{
    /* CCR 已由 CubeMX 初始化为 0，所以 PWM 启动时是 0% 占空比，安全 */
    HAL_TIM_PWM_Start(&htim3, MOTOR_CH);

    /* 方向脚由 CubeMX 初始化为低低（输出关断），与此处记录的事实保持一致 */
    s_motor.mode        = MOTOR_IDLE;
    s_motor.appliedDuty = 0u;
    s_motor.bridge      = MOTOR_BRIDGE_OFF;

    s_motion.running    = false;
    s_motion.hold        = false;
    s_motion.continuous  = false;
    s_motion.total       = 0u;
    s_motion.done        = 0u;
    s_motion.seconds     = 0u;
    s_motion.speedDs     = 0u;
}

void Motor_Task(void)
{
    if (s_motion.running)
    {
        s_motion.done++;

        /* 常态转（秒数 0）没有终点；定长跑够了就停住并 hold */
        if (!s_motion.continuous && (Motor_ReadProgress() >= s_motion.total))
        {
            s_motion.running = false;
            s_motion.hold    = true;
            s_motion.done    = s_motion.total;   /* 回显"跑满了"，不显示多走的那一拍 */
            Motor_ApplyStop();
        }

        return;
    }

    if (s_motion.hold)
    {
        return;                     /* 命令结束 / STOP 之后：停在原地不动 */
    }

    /* 不写 default：以后加新档位忘了处理，编译器会用 -Wswitch 提醒 */
    switch (s_motor.mode)
    {
        case MOTOR_IDLE:
            Motor_ApplyStop();
            break;

        case MOTOR_SLOW:
            Motor_ApplyRun(MOTOR_SLOW_RPS10);
            break;

        case MOTOR_FAST:
            Motor_ApplyRun(MOTOR_FAST_RPS10);
            break;
    }
}

void Motor_SetMode(MotorMode mode)
{
    /* 只记档位，不动正在跑的命令运动；也不停车，下一拍由 Task 决定 */
    s_motor.mode = mode;
}

void Motor_Run(uint16_t speedDs, uint16_t seconds)
{
    /* 参数由 cmd 层校验，这里再兜一层：越界的命令不执行，也不改状态 */
    if (!Motor_IsValidSpeed(speedDs) || (seconds > MOTOR_SEC_MAX))
    {
        return;
    }

    s_motion.speedDs    = speedDs;
    s_motion.seconds    = seconds;
    s_motion.continuous = (seconds == 0u);
    s_motion.total      = (uint32_t)seconds * MOTOR_TICKS_PER_SEC;
    s_motion.done       = 0u;
    s_motion.running    = true;
    s_motion.hold       = true;

    Motor_ApplyRun(speedDs);
}

void Motor_Stop(void)
{
    /* 用户发 STOP：短接制动并 hold，不回档位（与舵机版"停在原地"一致）*/
    s_motion.running = false;
    s_motion.hold    = true;
    Motor_ApplyStop();
}

void Motor_Abort(void)
{
    /* 交回档位分支：不在这里停车，下一拍 Task 会按当前档位接管。
       ⚠️ 只在 hold 让位时用（按键、挡光/故障恢复），不要用来"停车" */
    s_motion.running = false;
    s_motion.hold    = false;
}

bool Motor_IsRunning(void)
{
    /* 只要 CCR 不是 0，绕组上就有驱动：档位转、命令转都算 */
    return (s_motor.appliedDuty != 0u);
}

bool Motor_IsCommandActive(void)
{
    /* 只认"MOVE 下发的那一段"，给按键守卫用 */
    return s_motion.running;
}

uint16_t Motor_GetSpeedDs(void)
{
    if (s_motion.running)
    {
        return s_motion.speedDs;
    }

    /* 不写 default：加新档位时 -Wswitch 会提醒这里也要给转速 */
    switch (s_motor.mode)
    {
        case MOTOR_IDLE:
            return 0u;

        case MOTOR_SLOW:
            return MOTOR_SLOW_RPS10;

        case MOTOR_FAST:
            return MOTOR_FAST_RPS10;
    }

    return 0u;
}

bool Motor_IsValidSpeed(uint16_t speedDs)
{
    return (speedDs >= MOTOR_RPS10_MIN) && (speedDs <= MOTOR_RPS10_MAX);
}

uint16_t Motor_GetTotalSec(void)
{
    return s_motion.seconds;        /* 0 = 常态转 */
}

uint16_t Motor_GetRemainSec(void)
{
    if (!s_motion.running || s_motion.continuous)
    {
        return 0u;                  /* 没在跑、或常态转没有"剩余"概念 */
    }

    if (s_motion.done >= s_motion.total)
    {
        return 0u;
    }

    return (uint16_t)((s_motion.total - s_motion.done) / MOTOR_TICKS_PER_SEC);
}
