#ifndef MOTOR_H
#define MOTOR_H

#include "stdint.h"
#include "stdbool.h"

/* ---- 命名约定 ---------------------------------------------------------- */
/* s_ = 文件私有实例（static，只有本 .c 能碰）；k_ = 只读表（const，放 flash）
   结构体成员 camelCase；数值常量后缀小写 u；单位放在名字末尾 */

/* ============================================================================
 * motor 模块契约
 *
 * 硬件：TB6612FNG 单电机
 *   PWMA ← PA7 (TIM3_CH2)   20 kHz PWM
 *   AIN1 ← PB8              固定为高（只正转）
 *   AIN2 ← PB9              固定为低
 *   STBY ← 3.3 V            硬接，不受本模块控制
 *
 * 用户看到的速度单位是「0.1 圈/秒」（整数表达，25 就是 2.5 r/s）。
 * 占空比是"派生量"，不对外暴露：由转速 × 标定的满速转速反算。
 *
 * 只正转（D9）：没有换向逻辑，也没有换向时序保护。
 * 不碰灯、不读光敏、不认识串口命令。
 *
 * 停车方式（D6）：短接制动。先把 CCR 写 0，再把 AIN1/AIN2 拉成 H/H。
 * ==========================================================================*/

/* ---- 硬件参数 ---------------------------------------------------------- */
#define MOTOR_CH        TIM_CHANNEL_2   /* PA7，TIM3_CH2 */
#define MOTOR_ARR       3599u           /* TIM3 Period，20 kHz */
#define MOTOR_DUTY_MAX  1000u           /* 占空比满量程（千分比），内部量 */
#define MOTOR_DUTY_MIN  150u            /* 静摩擦死区下限，内部量（D7）*/

/* ---- 标定参数（实机只需要改这一行）------------------------------------ */
/* 满占空比空载转速，单位 r/min。默认 200 对应 TT 电机 1:48 齿轮箱的典型值。
   这个数决定「要 0.1 圈/秒 × N」时该给多少占空比。
   标定偏了，实际转速就跟着偏——但运行时长不受影响（时长只由秒数决定）*/
#define MOTOR_RPM_FULL  200u

/* ---- 转速范围：由上面的标定和死区自动推出，不要手改 ------------------- */
/* 可用的最大转速（0.1 圈/秒）：满占空比 */
#define MOTOR_RPS10_MAX ((uint16_t)((uint32_t)MOTOR_RPM_FULL / 6u))
/* 可用的最小转速（0.1 圈/秒）：刚好越过死区，向上取整保证算出的占空比 ≥ MIN */
#define MOTOR_RPS10_MIN ((uint16_t)(((uint32_t)MOTOR_RPM_FULL * MOTOR_DUTY_MIN + 5999u) / 6000u))

/* ---- 时长的硬上限 ------------------------------------------------------ */
/* 5 小时 = 18000 s = 900000 个 20 ms 时间片。不是防溢出，是防手抖打错 */
#define MOTOR_SEC_MAX   18000u

/* ---- 档位转速（0.1 圈/秒；改档位快慢只改这两行）------------------------ */
#define MOTOR_SLOW_RPS10 10u            /* 慢速档：1.0 圈/秒 */
#define MOTOR_FAST_RPS10 25u            /* 快速档：2.5 圈/秒 */

/* 档位：决定"转多快"，不决定跑多久（时长由 MOVE 的秒数决定）*/
typedef enum
{
    MOTOR_IDLE = 0,     /* 停（短接制动）→ 红 */
    MOTOR_SLOW,         /* 低速正转      → 黄 */
    MOTOR_FAST          /* 高速正转      → 绿 */
} MotorMode;

/* ---- 对外接口 ---------------------------------------------------------- */

void Motor_Init(void);
void Motor_Task(void);                      /* 每 20 ms 调一次 */
void Motor_SetMode(MotorMode mode);         /* 改档位，不动正在跑的命令运动 */

/* 命令运动：以 speedDs 跑 seconds 秒后自动停（hold）。
   seconds == 0 → 常态转，直到 STOP / 挡光 / 故障 */
void Motor_Run(uint16_t speedDs, uint16_t seconds);
void Motor_Stop(void);                      /* 短接制动 + hold（STOP 与安全停车共用）*/
void Motor_Abort(void);                     /* 取消命令运动，交回档位 */

/* ---- 两个"在动吗"，问的不是同一件事，别混用 --------------------------- */
/* 电机现在转不转：档位转、命令转都算 true。GET 的 STATE 用它 */
bool Motor_IsRunning(void);

/* 有串口命令运动在进行吗：只认 MOVE 下发的那一段。
   按键守卫用它——否则在慢速档转着的时候按键会被自己拒掉，永远切不回停档 */
bool Motor_IsCommandActive(void);

/* ---- 查询：速度用 0.1 圈/秒，时长用秒，都不暴露占空比和时间片 --------- */
uint16_t Motor_GetSpeedDs(void);            /* 当前转速；停着时 0 */
bool     Motor_IsValidSpeed(uint16_t speedDs);
uint16_t Motor_GetTotalSec(void);           /* 本次命令要跑多少秒；0 = 常态转 */
uint16_t Motor_GetRemainSec(void);          /* 还要跑多少秒；常态转时 0 */

#endif
