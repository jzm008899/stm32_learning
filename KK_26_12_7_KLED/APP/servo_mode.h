#ifndef SERVO_MODE_H
#define SERVO_MODE_H

#include "stdint.h"
#include "stdbool.h"
#include "servo.h"

/* ---- 命名约定 ---------------------------------------------------------- */
/* s_ = 文件私有实例（static，只有本 .c 能碰）；k_ = 只读表（const，放 flash） */

/* 档位状态：整个项目唯一的"策略中心"。
   记住当前档、用户最后选的档、闪烁周期、传感器是否故障，
   再通过 Led_Set / Servo_SetMode 驱动硬件。
   注意：没有"上次挡光结论"这类边沿状态——任务是电平驱动的，
   每 1 ms 按当前输入重新算一遍结果。 */
typedef struct
{
    ServoMode CurrentMode;        /* 当前生效的档位：0 停止 / 1 慢速 / 2 快速 */
    ServoMode LastMode;           /* 用户最后选择的档位（只有按键能改）*/
    uint16_t  BlinkHalfMs;        /* 闪烁半周期，500 或 100 ms */
    bool      SensorError;        /* true = DO/AO 结论矛盾，传感器不可信 */
} ServoModeState;

void ServoMode_Init(void);
void ServoMode_Task(void);                 /* 每 1 ms 调一次 */

void ServoMode_Select(ServoMode mode);     /* 用户选择档位：挡光时拒绝 */

void ServoMode_BlinkFaster(void);          /* 闪烁半周期改 100 ms，随时可调 */
void ServoMode_BlinkSlower(void);          /* 闪烁半周期改 500 ms，随时可调 */

#endif
