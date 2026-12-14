#ifndef SERVO_CONFIG_H
#define SERVO_CONFIG_H

#include "servo.h"

void servoConfig_init(void);
void servoConfig_task(void);
void keyChangeMode(servoSwingState mode);
void servoConfig_setAngle(uint8_t angle);
void servoConfig_Faster(void);
void servoConfig_Slower(void);

#endif
