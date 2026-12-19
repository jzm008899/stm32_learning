#ifndef MOTOR_H
#define MOTOR_H

#include <stdint.h>

#define MOTOR_SLOW_RP10S  5u
#define MOTOR_FAST_RP10S  10u
#define MOTOR_DUTY_MAX    1000u
#define MOTOR_RPM_FULL    200u

typedef enum
{
    motorForward = 0,
    motorReverse,
    motorStop
} motorDirection;

typedef enum
{
    motorSourceKey = 0,
    motorSourceUart,
    motorSourceLightStop
} motorSource;

void motor_init(void);
void motor_setTarget(uint16_t speedRp10s, motorDirection direction);
void motor_task(void);
void motor_stop(void);
void motor_setSource(motorSource source);
uint16_t motor_getSpeed(void);
uint16_t motor_getTargetSpeed(void);
motorDirection motor_getDirection(void);
motorDirection motor_getTargetDirection(void);
motorSource motor_getSource(void);

#endif
