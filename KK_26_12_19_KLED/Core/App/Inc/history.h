#ifndef HISTORY_H
#define HISTORY_H

#include <stdint.h>
#include "motor.h"

typedef struct
{
    uint8_t speedRp10s;
    motorDirection direction;
    motorSource source;
} historyRecord;

void history_init(void);
void history_append(uint8_t speedRp10s, motorDirection direction, motorSource source);
uint8_t history_readRecent(historyRecord *records, uint8_t maxCount);

#endif
