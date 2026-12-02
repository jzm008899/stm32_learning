#ifndef APP_CTRL_H
#define APP_CTRL_H

#include "stdint.h"

/* 光敏"有物体"时 PB0 的电平：2026-12-01 实机确认 = 1（无物体时 DO=0） */
#define OBSTACLE_LEVEL  1U

extern volatile uint8_t  g_state;       /* 0 停止 / 1 慢速 / 2 快速 */
extern volatile uint8_t  g_prev;        /* 最后一次按键选的档 */
extern volatile uint16_t g_blink_ms;    /* 闪烁半周期：500 慢 / 100 快 */
extern volatile uint8_t  g_light_stop;  /* 1 = 当前的"停止"是光敏造成的 */

void Ctrl_Init(void);
void Ctrl_Tick1ms(void);        /* TIM2 1 ms 中断里调 */

void Ctrl_ReqStop(void);        /* PA2 */
void Ctrl_ReqSlow(void);        /* PA4 */
void Ctrl_ReqFast(void);        /* PA6 */
void Ctrl_ReqBlinkFaster(void); /* PB1 */
void Ctrl_ReqBlinkSlower(void); /* PA0 */

#endif
