#ifndef LIGHT_H
#define LIGHT_H

#include "stdint.h"

/* 光敏模块的可变状态（实例在 light.c 里，static）
   以后接 ADC 时，在这里加 AdcRaw 之类的字段即可 */
typedef struct
{
    uint8_t Obstacle;   /* 1 = 当前有遮挡（最新一次采样结果）*/
} Light;

void    Light_Init(void);
void    Light_Task(void);          /* 每 1 ms 调一次：读 DO，更新 Obstacle */
uint8_t Light_IsObstacle(void);    /* 1 = 有遮挡 */

#endif
