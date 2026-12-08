#ifndef APP_LED_H
#define APP_LED_H

#include "stdint.h"
#include "main.h"

/* 物理接线（2026-12-01 实机确认）：
   红 = PA10 = TIM1_CH3
   黄 = PA9  = TIM1_CH2
   绿 = PA8  = TIM1_CH1
   注意：TIM1_CH1/2/3 对应 PA8/9/10，不是颜色顺序，别按 sizeof 去推 */
#define LED_RED_CH      TIM_CHANNEL_3   /* PA10 → 红灯 */
#define LED_YELLOW_CH   TIM_CHANNEL_2   /* PA9  → 黄灯 */
#define LED_GREEN_CH    TIM_CHANNEL_1   /* PA8  → 绿灯 */
#define LED_ACTIVE_LOW  0               /* 低电平点亮改 1 */

typedef enum
{
    LED_OFF = 0,
    LED_RED,
    LED_YELLOW,
    LED_GREEN
} LedColor;

void    Led_Init(void);
void    Led_Apply(LedColor c, uint8_t on);   /* 唯一写 CCR：颜色 + 明灭相位 */
uint8_t Led_Phase(void);                     /* 1 = 亮，0 = 灭 */
void    Led_TogglePhase(void);               /* TIM4 中断调，只翻标志 */
void    Led_SetBlinkHalfMs(uint16_t ms);     /* 改 TIM4 的 ARR：500 慢 / 100 快 */

#endif
