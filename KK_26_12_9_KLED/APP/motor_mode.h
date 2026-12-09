#ifndef MOTOR_MODE_H
#define MOTOR_MODE_H

#include "stdint.h"
#include "stdbool.h"
#include "motor.h"

/* ---- 命名约定 ---------------------------------------------------------- */
/* s_ = 文件私有实例（static，只有本 .c 能碰）；k_ = 只读表（const，放 flash）
   结构体成员 camelCase；数值常量后缀小写 u；单位放在名字末尾 */

/* ============================================================================
 * motor_mode 模块契约
 *
 * 职责：唯一策略中心。决定"当前该是什么档位"，并推给灯和电机。
 *       它是唯一同时认识 Led、Motor、Light 的模块。
 *
 * 优先级（方案 §6）：传感器故障 > 挡光 > 串口命令运动 > 按键档位 > hold
 * ==========================================================================*/

/* 按键守卫看的是"有没有串口命令在跑"，不是"电机在转"——
   否则在慢速档转着的时候按键会被自己拒掉，永远切不回停档 */
typedef struct
{
    MotorMode lastMode;         /* 用户最后选择的档位（只有按键能改）*/
    uint16_t  blinkHalfMs;      /* 闪烁半周期 */
    bool      sensorError;      /* DO/AO 结论矛盾 */
} MotorModeState;

typedef enum
{
    MOTOR_MODE_READY = 0,       /* 正常 */
    MOTOR_MODE_BLOCKED,         /* 挡光：回 ERR BLOCKED */
    MOTOR_MODE_ERROR            /* 传感器故障：回 ERR SENSOR */
} MotorModeStatus;

void MotorMode_Init(void);
void MotorMode_Task(void);                    /* 每 1 ms 调一次 */

MotorModeStatus MotorMode_GetStatus(void);

void MotorMode_TrySelect(MotorMode mode);     /* 用户选择档位：挡光/命令运动中拒绝 */
void MotorMode_BlinkFaster(void);             /* 闪烁半周期改 100 ms，随时可调 */
void MotorMode_BlinkSlower(void);             /* 闪烁半周期改 500 ms，随时可调 */

#endif
