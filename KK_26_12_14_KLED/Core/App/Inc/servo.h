#ifndef SERVO_H
#define SERVO_H

#include <stdint.h>

typedef enum {
    servoStopMid = 0,
    servoSwingSlow,
    servoSwingFast,
    servoHold,
} servoSwingState;

typedef enum {
    servoLeft = 0,
    servoRight,
} servoDirection;

void servo_init();
void servo_setState(servoSwingState);
void servo_setAngle(uint8_t angle);
void servo_task();
#endif
