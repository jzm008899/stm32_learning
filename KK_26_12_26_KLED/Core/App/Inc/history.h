#ifndef HISTORY_H
#define HISTORY_H

#include <stdint.h>
#include "motor_ctrl.h"

typedef struct
{
    uint8_t speedLevel;
    motorDirection direction;
    motorControlSource controlSource;
} historyRecord;

void history_init(void);
void history_append(uint8_t speedLevel, motorDirection direction, motorControlSource controlSource);
uint8_t history_readRecent(historyRecord *records, uint8_t maxCount);

#endif
