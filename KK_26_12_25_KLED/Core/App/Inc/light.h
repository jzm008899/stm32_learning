#ifndef LIGHT_H
#define LIGHT_H

#include <stdint.h>

typedef enum {
    lightBright = 0,
    lightDark
} lightObstacleState;

void light_init();
void light_task();
uint8_t light_isObstacle();

#endif