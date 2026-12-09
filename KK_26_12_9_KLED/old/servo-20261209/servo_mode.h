#ifndef SERVO_MODE_H
#define SERVO_MODE_H

#include "stdint.h"
#include "stdbool.h"
#include "servo.h"

/* ---- 命名约定 ---------------------------------------------------------- */
/* s_ = 文件私有实例（static，只有本 .c 能碰）；k_ = 只读表（const，放 flash）
   结构体成员 camelCase；数值常量后缀小写 u；单位放在名字末尾 */

/* 档位状态：整个项目唯一的"策略中心"。
   记住当前档、用户最后选的档、闪烁周期、传感器是否故障，
   再通过 Led_Set / Servo_SetMode 驱动硬件。
   注意：没有"上次挡光结论"这类边沿状态——任务是电平驱动的，
   每 1 ms 按当前输入重新算一遍结果。 */
typedef struct
{
    ServoMode lastMode;           /* 用户最后选择的档位（只有按键能改）*/
    uint16_t  blinkHalfMs;        /* 闪烁半周期，500 或 100 ms */
    bool      sensorError;        /* true = DO/AO 结论矛盾，传感器不可信 */
} ServoModeState;

void ServoMode_Init(void);
void ServoMode_Task(void);                 /* 每 1 ms 调一次 */

/* 当前是否允许"运动类"操作（串口 MOVETO/MOVE 用）*/
typedef enum
{
    SERVO_MODE_READY = 0,   /* 正常 */
    SERVO_MODE_BLOCKED,     /* 挡光：回 ERR BLOCKED */
    SERVO_MODE_ERROR        /* 传感器故障：回 ERR SENSOR */
} ServoModeStatus;

ServoModeStatus ServoMode_GetStatus(void);

void ServoMode_TrySelect(ServoMode mode);     /* 用户选择档位：挡光时拒绝 */

void ServoMode_BlinkFaster(void);          /* 闪烁半周期改 100 ms，随时可调 */
void ServoMode_BlinkSlower(void);          /* 闪烁半周期改 500 ms，随时可调 */

#endif
