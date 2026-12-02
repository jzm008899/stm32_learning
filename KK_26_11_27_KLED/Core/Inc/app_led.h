#ifndef APP_LED_H
#define APP_LED_H

#include <stdint.h>
#include "main.h"

typedef struct {
    uint16_t phase;//进度
    uint8_t led;//LED编号
    int8_t dir;//方向
    uint8_t req;//按键
    uint16_t since;//从上次按键持续时间
} Led;

uint16_t Led_Duty(uint16_t phase);      /* 纯函数：进度 → 亮度 0..1000，无副作用 */
void Led_Init(Led *e);//启动
void Led_Key(Led *e, uint8_t led);//记录按键
void Led_Tick(Led *e);//每1ms调用一次，更新状态

#endif