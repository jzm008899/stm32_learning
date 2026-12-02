#include "app_led.h"
extern TIM_HandleTypeDef htim1;

static void ch_write(uint32_t ch, uint16_t duty)
{
    __HAL_TIM_SET_COMPARE(&htim1, ch, duty);
}

uint16_t Led_Duty(uint16_t phase)
{
    uint16_t duty = 0;

    if(phase < 2000U)
    {
        duty = 1000U;
    }
    else
    {
        uint32_t p = (uint32_t)(phase - 2000U) % 1000U;   /* 0..999 */
        /* ↑ 先减掉前 2 s 再对 1000 取模；除数是常量，编译器优化成乘法+移位 */

        duty = (p < 500U) ? (uint16_t)(1000U - p * 2U)    /* 1000 → 2 */
                          : (uint16_t)((p - 500U) * 2U);  /* 0 → 998 */
        /* ↑ p=0→1000，p=499→2，p=500→0，p=999→998：整体 1000→0→1000 */
    }
    if(phase<150U)
    {
        duty = (uint16_t)((uint32_t)duty * phase / 150U);
    }
    return duty;
}

void Led_Init(Led *e)
{
    e->phase = 0U;
    e->led = 0U;
    e->dir = 1;
    e->req = 0XFFU;
    e->since = 20U;

    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_1);
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_2);
    HAL_TIM_PWM_Start(&htim1, TIM_CHANNEL_3);

    ch_write(TIM_CHANNEL_1, 0U);
    ch_write(TIM_CHANNEL_2, 0U);
    ch_write(TIM_CHANNEL_3, 0U);
}

void Led_Key(Led *e, uint8_t led)
{
    if(led<3U)
    {
        e->req = led;
    }
}

void Led_Tick(Led *e)
{
    if(e->req != 0XFFU)
    {
        if(e->since >= 20U)
        {
            e->led = e->req;
            e->phase = 0U;
            e->since = 0U;
        }
        e->req = 0XFFU;
    }
    else if(++e->phase >= 5000U)
    {
        if(e->led == 2U) e->dir = -1;
        else if(e->led == 0U) e->dir = 1;//掉头

        e->led = (uint8_t)((int16_t)e->led + e->dir); //流动
        e->phase = 0U;//从头开始
    }
    if (e->since < 20U)
    {
        e->since++;
    }

    uint16_t d = Led_Duty(e->phase);

    ch_write(TIM_CHANNEL_1, (e->led == 0U) ? d : 0U);
    ch_write(TIM_CHANNEL_2, (e->led == 1U) ? d : 0U);
    ch_write(TIM_CHANNEL_3, (e->led == 2U) ? d : 0U);
}