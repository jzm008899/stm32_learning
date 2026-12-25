#ifndef MOTOR_CTRL_H
#define MOTOR_CTRL_H

#include <stdint.h>

#define MOTOR_SPEED_SLOW      5u
#define MOTOR_SPEED_FAST      10u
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
    noByLight = 0,
    byLight
} motorLightStop;

typedef enum
{
    motorControlSourceKey = 0,
    motorControlSourceUart,
    motorControlSourceLightStop
} motorControlSource;

typedef struct
{
    motorDirection direction;
    uint16_t speedLevel;
    uint16_t appliedDuty;
    uint16_t targetSpeedLevel;
    motorDirection targetDirection;
    motorLightStop stoppedByLight;
    motorControlSource controlSource;
} motorState;

void motor_init(void);
void motor_setTarget(uint16_t speedLevel, motorDirection direction, motorControlSource controlSource);
void motor_task(void);
motorLightStop motor_isBlocked(void);
uint16_t motor_getSpeed(void);
uint16_t motor_getTargetSpeed(void);
motorDirection motor_getDirection(void);
motorDirection motor_getTargetDirection(void);
motorControlSource motor_getControlSource(void);
void motor_getState(motorState *state);

#endif
