#include "app_led.h"
#include "tim.h"

#define PWM_FULL 1000U          /* TIM1 ARR=999，所以"满占空比"写 1000 */

/* 下标 i ↔ LedColor 的第 i+1 种颜色；通道号由 app_led.h 的宏给出
   0 红→CH3/PA10   1 黄→CH2/PA9   2 绿→CH1/PA8   */
static const uint32_t CH_OF[3] = { LED_RED_CH, LED_YELLOW_CH, LED_GREEN_CH };

static volatile uint8_t s_phase_on;   /* 1=亮 0=灭；TIM4 中断里翻，主循环里读 */

static void ch_write(uint32_t ch, uint16_t duty)
{
#if LED_ACTIVE_LOW
    duty = (uint16_t)(PWM_FULL - duty);   /* 低电平点亮：占空比取反 */
#endif
    __HAL_TIM_SET_COMPARE(&htim1, ch, duty);
}

void Led_Init(void)
{
    uint32_t i;

    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2);
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_3);

    for (i = 0U; i < 3U; i++)
    {
        ch_write(CH_OF[i], 0U);           /* 先全灭 */
    }

    s_phase_on = 1U;
    Led_SetBlinkHalfMs(500U);             /* 默认 500 ms 半周期 */
}

void Led_Apply(LedColor c, uint8_t on)
{
    uint32_t i;

    for (i = 0U; i < 3U; i++)
    {
        uint16_t duty = (on && (c == (LedColor)(i + 1U))) ? (uint16_t)PWM_FULL : 0U;
        ch_write(CH_OF[i], duty);
    }
}

uint8_t Led_Phase(void)
{
    return s_phase_on;
}

void Led_TogglePhase(void)
{
    s_phase_on = (uint8_t)!s_phase_on;    /* 只翻标志，不写 CCR */
}

void Led_SetBlinkHalfMs(uint16_t ms)
{
    /* TIM4 计 1 次 = 100 µs → ms 毫秒 = ms*10 次；ARR 要减 1 */
    __HAL_TIM_SET_AUTORELOAD(&htim4, (uint32_t)ms * 10U - 1U);
}
