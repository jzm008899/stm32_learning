/* ============================================================================
 * led.c —— 灯的显示层
 *
 * 职责：把"显示哪个颜色"翻译成 TIM1 三路 PWM 的 CCR 值。
 *       不知道档位、不知道光敏、不认识舵机。
 *
 * 谁调我：ServoMode_Task 每 1 ms 调 Led_Set(颜色)
 *          TIM4 中断回调调 Led_BlinkTick()
 * ==========================================================================*/

#include "led.h"
#include "tim.h"

/* ---- 硬件参数 ---------------------------------------------------------- */
/* 物理接线（实机确认）：红=PA10(CH3)、黄=PA9(CH2)、绿=PA8(CH1)
   通道号与 LedColor 编号一致，但通道仍用下面的宏表达，不要写死数字 */
#define LED_RED_CH      TIM_CHANNEL_3
#define LED_YELLOW_CH   TIM_CHANNEL_2
#define LED_GREEN_CH    TIM_CHANNEL_1

#define LED_DUTY_ON     1000U   /* TIM1 ARR=999，写 1000 = 100% 占空比 */
#define LED_HALF_MS_DEF 500U    /* 上电默认闪烁半周期 */

/* ---- 状态实例：本模块唯一的可变变量 ----------------------------------- */
static volatile Led s_led;
/* ↑ volatile 是因为 BlinkOn 会被 TIM4 中断改写 */

/* ---- 内部函数 ---------------------------------------------------------- */

/* 写一路 CCR。lit=1 表示这一路该亮。
   若板子改成低电平点亮，把 duty 改写成 (LED_DUTY_ON - duty) 即可 */
static void Led_WriteChannel(uint32_t channel, uint8_t lit)
{
    uint16_t duty = lit ? LED_DUTY_ON : 0U;

    __HAL_TIM_SET_COMPARE(&htim1, channel, duty);
}

/* 把"想要的颜色 + 当前相位"推到硬件；没有变化就直接返回 */
static void Led_Update(void)
{
    uint8_t on = (uint8_t)((s_led.WantColor != LED_OFF) && s_led.BlinkOn);

    if (s_led.WantColor == s_led.LastColor && on == s_led.LastOn)
    {
        return;                     /* 和上一次画的一样，不重复写寄存器 */
    }

    s_led.LastColor = s_led.WantColor;
    s_led.LastOn    = on;

    uint8_t is_red    = (uint8_t)(on && (s_led.WantColor == LED_RED));
    uint8_t is_yellow = (uint8_t)(on && (s_led.WantColor == LED_YELLOW));
    uint8_t is_green  = (uint8_t)(on && (s_led.WantColor == LED_GREEN));

    Led_WriteChannel(LED_RED_CH,    is_red);
    Led_WriteChannel(LED_YELLOW_CH, is_yellow);
    Led_WriteChannel(LED_GREEN_CH,  is_green);
}

/* ---- 对外接口 ---------------------------------------------------------- */

void Led_Init(void)
{
    HAL_TIM_PWM_Start(&htim1, LED_RED_CH);
    HAL_TIM_PWM_Start(&htim1, LED_YELLOW_CH);
    HAL_TIM_PWM_Start(&htim1, LED_GREEN_CH);

    Led_WriteChannel(LED_RED_CH,    0U);
    Led_WriteChannel(LED_YELLOW_CH, 0U);
    Led_WriteChannel(LED_GREEN_CH,  0U);

    s_led.BlinkOn    = 1U;
    s_led.WantColor  = LED_OFF;
    s_led.LastColor  = LED_OFF;
    s_led.LastOn     = 0U;
    s_led.BlinkHalfMs     = 0U;

    Led_SetSpeed(LED_HALF_MS_DEF);
}

void Led_Set(LedColor color)
{
    s_led.WantColor = color;
    Led_Update();
}

void Led_BlinkTick(void)
{
    /* 只翻标志，不写硬件。真正的 CCR 更新在下一个 1 ms 的 Led_Set 里完成 */
    s_led.BlinkOn = (uint8_t)!s_led.BlinkOn;
}

void Led_SetSpeed(uint16_t halfMs)
{
    if (halfMs == s_led.BlinkHalfMs)
    {
        return;                     /* 同一个值不重复写 */
    }

    s_led.BlinkHalfMs = halfMs;

    /* TIM4: PSC=7199 → 1 个计数 = 100 µs，所以 ms × 10 个计数，ARR 要减 1 */
    __HAL_TIM_SET_AUTORELOAD(&htim4, (uint32_t)halfMs * 10U - 1U);
}
