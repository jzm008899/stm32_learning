/* ============================================================================
 * led.c —— 灯的显示层
 *
 * 职责：把"亮什么颜色、怎么亮"翻译成 TIM1 三路 PWM 的 CCR 值。
 *       不知道档位、不知道光敏、不认识舵机。
 *
 * 显示状态机（唯一状态变量 s_led.show），所有转移都只有一个入口：
 *
 *   Led_Set(颜色, LED_SHOW_BLINK)   → 按相位闪烁
 *   Led_Set(颜色, LED_SHOW_STEADY)  → 恒亮，相位冻结
 *   Led_Set(颜色, LED_SHOW_OFF)     → 三路全灭
 *
 * 谁调我：ServoMode_Task 每 1 ms 调 Led_Set(颜色, 状态)
 *          TIM4 中断回调调 Led_BlinkTick()
 *
 * 硬件：TIM1 CH1/CH2/CH3 → PA8/PA9/PA10，1 kHz，高电平点亮
 * ==========================================================================*/

#include "led.h"
#include "tim.h"

/* ---- 硬件参数 ---------------------------------------------------------- */
/* 物理接线（实机确认）：红=PA10(CH3)、黄=PA9(CH2)、绿=PA8(CH1)
   通道号与 LedColor 编号一致，但通道仍用下面的宏表达，不要写死数字 */
#define LED_RED_CH      TIM_CHANNEL_3
#define LED_YELLOW_CH   TIM_CHANNEL_2
#define LED_GREEN_CH    TIM_CHANNEL_1

/* TIM1 ARR=999 → 写 1000 就是 100% 占空比，写 0 就是 0% */
#define LED_DUTY_ON     1000u
#define LED_DUTY_OFF    0u
#define LED_HALF_DEF_MS 500u    /* 上电默认闪烁半周期 */

/* ---- 状态实例：本模块唯一的可变变量 ----------------------------------- */
/* static：内部链接，只有本文件能访问，每个模块各一份实例；
   volatile：blinkOn 会被 TIM4 中断改写，编译器不能把它缓存到寄存器 */
static volatile Led s_led;

/* ---- 内部函数 ---------------------------------------------------------- */

/* 写一路 CCR。on=true 表示这一路该亮。
   这是全工程唯一碰 TIM1 CCR 的地方（极性、亮度策略都只改这一处）。
   若板子改成低电平点亮，把 duty 改写成 (LED_DUTY_ON - duty) 即可 */
static void Led_SetChannel(uint32_t channel, bool on)
{
    uint16_t duty;

    if (on)
    {
        duty = LED_DUTY_ON;
    }
    else
    {
        duty = LED_DUTY_OFF;
    }

    __HAL_TIM_SET_COMPARE(&htim1, channel, duty);
}

/* 把"显示状态 + 期望的颜色"推到硬件；没有变化就直接返回。
   去重靠 expectedColor/lastAppliedColor 与 on/lastState 两对"期望 vs 事实"比较 */
static void Led_Update(void)
{
    bool on = false;    /* 默认全灭：将来漏处理新状态时也落回安全侧（-Wswitch 仍会警告） */

    switch (s_led.show)
    {
        case LED_SHOW_BLINK:  on = s_led.blinkOn; break;   /* 相位决定亮灭 */
        case LED_SHOW_STEADY: on = true;          break;   /* 常亮 */
        case LED_SHOW_OFF:    on = false;         break;   /* 全灭 */
        /* 不写 default：以后加新状态，-Wswitch 会警告 */
    }

    if (s_led.expectedColor == s_led.lastAppliedColor && on == s_led.lastState)
    {
        return;                     /* 和上一次画的一样，不重复写寄存器 */
    }

    s_led.lastAppliedColor = s_led.expectedColor;
    s_led.lastState        = on;

    /* 三路显式写，不用表 + 循环：3 路是固定的，显式写让"颜色 ↔ 通道"关系一眼可见 */
    bool isRed    = on && (s_led.expectedColor == LED_RED);
    bool isYellow = on && (s_led.expectedColor == LED_YELLOW);
    bool isGreen  = on && (s_led.expectedColor == LED_GREEN);

    Led_SetChannel(LED_RED_CH,    isRed);
    Led_SetChannel(LED_YELLOW_CH, isYellow);
    Led_SetChannel(LED_GREEN_CH,  isGreen);
}

/* ---- 对外接口 ---------------------------------------------------------- */

/* 启动三路 PWM、把硬件和状态都置成"全灭"，再设默认闪烁半周期。
   硬件置灭和状态置灭必须一致，否则第一次点亮会被去重误判成"没变化" */
void Led_Init(void)
{
    HAL_TIM_PWM_Start(&htim1, LED_RED_CH);
    HAL_TIM_PWM_Start(&htim1, LED_YELLOW_CH);
    HAL_TIM_PWM_Start(&htim1, LED_GREEN_CH);

    Led_SetChannel(LED_RED_CH,    false);
    Led_SetChannel(LED_YELLOW_CH, false);
    Led_SetChannel(LED_GREEN_CH,  false);

    s_led.show        = LED_SHOW_OFF;   /* 硬件全灭，状态也记为灭 */
    s_led.expectedColor = LED_RED;      /* 颜色此时无意义，取个合法值 */
    s_led.lastAppliedColor = LED_RED;
    s_led.blinkOn     = true;           /* 从"亮"相位起步：首次闪烁先亮半个周期 */
    s_led.lastState   = false;
    s_led.blinkHalfMs = 0u;

    Led_SetBlinkPeriod(LED_HALF_DEF_MS);
}

/* 唯一设置入口：亮什么颜色 + 怎么亮。
   颜色在"灭"状态下也会被记住，下次点亮沿用；相位不受影响，
   所以常亮 → 闪烁是"从冻结的相位继续"，不会刚亮就灭 */
void Led_Set(LedColor color, LedShow show)
{
    s_led.expectedColor = color;
    s_led.show          = show;
    Led_Update();
}

/* TIM4 中断里调：每半周期来一次。
   只有闪烁状态才推进相位——常亮/灭时相位冻结。
   这里绝不写 CCR：CCR 只有 Led_Update 一个写者，中断与主循环不会抢写 */
void Led_BlinkTick(void)
{
    if (s_led.show != LED_SHOW_BLINK)
    {
        return;
    }

    s_led.blinkOn = !s_led.blinkOn;
}

/* 改闪烁半周期。数值越大越慢：500 = 1 Hz 全周期，100 = 5 Hz。
   TIM4 是 PSC=7199 → 1 个计数 = 100 µs，所以 ms × 10 个计数，ARR 要减 1。
   同值不重复写：TIM4 开了 AutoReloadPreload，重复写 ARR 会把新值推迟到下一个更新事件 */
void Led_SetBlinkPeriod(uint16_t halfPeriodMs)
{
    if (halfPeriodMs == s_led.blinkHalfMs)
    {
        return;
    }

    s_led.blinkHalfMs = halfPeriodMs;

    __HAL_TIM_SET_AUTORELOAD(&htim4, (uint32_t)halfPeriodMs * 10u - 1u);
}
