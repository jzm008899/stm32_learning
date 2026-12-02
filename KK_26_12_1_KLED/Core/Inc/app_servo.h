#ifndef APP_SERVO_H
#define APP_SERVO_H

#include "stdint.h"

typedef enum
{
    SERVO_HOLD = 0,    /* 缓慢回中位 1500 µs */
    SERVO_SLOW,        /* 10 µs / 20 ms 往返 */
    SERVO_FAST         /* 40 µs / 20 ms 往返 */
} ServoMode;

void Servo_Init(void);
void Servo_SetMode(ServoMode m);
void Servo_Tick(void);        /* 每 20 ms 调一次 */

#endif
