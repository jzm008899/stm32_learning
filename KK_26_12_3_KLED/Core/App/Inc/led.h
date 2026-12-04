#ifndef LED_H
#define LED_H

#include "stdint.h"

/* 三种颜色。顺序按 TIM1 通道号排：CH1=绿(PA8)、CH2=黄(PA9)、CH3=红(PA10)，
   所以编号和通道一一对应。但代码里仍用 LED_xxx_CH 宏表达通道，不靠编号推算 */
typedef enum
{
    LED_OFF = 0,
    LED_GREEN,      /* 1 → TIM_CHANNEL_1 / PA8  */
    LED_YELLOW,     /* 2 → TIM_CHANNEL_2 / PA9  */
    LED_RED         /* 3 → TIM_CHANNEL_3 / PA10 */
} LedColor;

/* 灯模块的全部可变状态（实例在 led.c 里，static）*/
typedef struct
{
    uint8_t  BlinkOn;       /* 闪烁相位：1=该亮 0=该灭；TIM4 中断翻转 */
    uint8_t  LastOn;        /* 上次写进硬件的亮灭 */
    LedColor WantColor;     /* 调用方要求显示的颜色 */
    LedColor LastColor;     /* 上次写进硬件的颜色 */
    uint16_t BlinkHalfMs;   /* 当前闪烁半周期，避免重复写 ARR */
} Led;

void Led_Init(void);
void Led_Set(LedColor color);         /* 唯一写 TIM1 CCR 的入口（内部去重）*/
void Led_BlinkTick(void);             /* TIM4 中断里调：翻一次亮灭 */
void Led_SetSpeed(uint16_t half_ms);  /* 半周期 ms：数值越大越慢（500 慢 / 100 快）*/

#endif
