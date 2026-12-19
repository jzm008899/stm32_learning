#ifndef MOTOR_CONFIG_H
#define MOTOR_CONFIG_H

#include <stdint.h>
#include "motor.h"

void motorConfig_init(void);
void motorConfig_task(void);
void motorConfig_setTarget(uint16_t speedRp10s, motorDirection direction, motorSource source);
uint8_t motorConfig_isBlocked(void);

#endif
