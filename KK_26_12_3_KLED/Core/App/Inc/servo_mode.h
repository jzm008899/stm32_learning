#ifndef SERVO_MODE_H
#define SERVO_MODE_H

#include "stdint.h"
#include "servo.h"

/* 档位状态：整个项目唯一的"策略中心"。
   记住当前档、用户最后选的档、闪烁周期、挡光状态，
   再通过 Led_Set / Servo_SetMode 驱动硬件。 */
typedef struct
{
    ServoMode CurrentMode;        /* 当前生效的档位：0 停止 / 1 慢速 / 2 快速 */
    ServoMode LastMode;           /* 用户最后选择的档位（只有按键能改）*/
    uint16_t  BlinkHalfMs;        /* 闪烁半周期，500 或 100 ms */
    uint8_t   StoppedByLight;     /* 1 = 这次停止是光敏造成的 */
    uint8_t   LastLightObstacle;  /* 上次采到的光敏结论，用于检测跳变 */
} ServoModeState;

void ServoMode_Init(void);
void ServoMode_Task(void);                 /* 每 1 ms 调一次 */

void ServoMode_Select(ServoMode mode);     /* 用户选择档位：挡光时拒绝 */

void ServoMode_BlinkFaster(void);          /* 闪烁半周期改 100 ms，随时可调 */
void ServoMode_BlinkSlower(void);          /* 闪烁半周期改 500 ms，随时可调 */

#endif
