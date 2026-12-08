#ifndef LED_H
#define LED_H

#include "stdint.h"
#include "stdbool.h"

/* ---- 命名约定 ---------------------------------------------------------- */
/* s_ = 文件私有实例（static，只有本 .c 能碰）；k_ = 只读表（const，放 flash）
   结构体成员 camelCase；数值常量后缀小写 u；单位放在名字末尾 */

/* ============================================================================
 * led 模块契约
 *
 * 只回答两个问题："亮什么颜色" 和 "怎么亮"。
 * 不认业务：不知道档位、不知道光敏、不认识舵机。
 *
 * 对外只有一个设置入口 Led_Set(颜色, 状态)，其余全是查询/节拍。
 * ==========================================================================*/

/* 三种颜色。显式编号 = TIM1 通道号：CH1=绿(PA8)、CH2=黄(PA9)、CH3=红(PA10)。
   这里没有 LED_OFF：编号要和通道号对得上，而"灭"是显示状态，不是颜色。
   代码里仍用 LED_xxx_CH 宏表达通道，不靠编号推算 */
typedef enum
{
    LED_GREEN  = 1,     /* 1 → TIM_CHANNEL_1 / PA8  */
    LED_YELLOW = 2,     /* 2 → TIM_CHANNEL_2 / PA9  */
    LED_RED    = 3      /* 3 → TIM_CHANNEL_3 / PA10 */
} LedColor;

/* 显示状态：灭 / 闪 / 常亮。
   "怎么亮"只由这一个变量决定——闪和常亮是同一状态机的两个取值，不可能同时成立：
     LED_SHOW_BLINK   亮灭由相位 blinkOn 决定，TIM4 每半周期翻一次
     LED_SHOW_STEADY  相位冻结，恒亮；从常亮切回闪烁时按冻结的相位继续，不跳变
     LED_SHOW_OFF     三路全灭，颜色保留，下次点亮还是它 */
typedef enum
{
    LED_SHOW_OFF = 0,
    LED_SHOW_BLINK,
    LED_SHOW_STEADY
} LedShow;

/* 灯模块的全部可变状态。实例在 led.c 里是 static，外部只能通过函数改 */
typedef struct
{
    LedShow  show;               /* 怎么亮：灭 / 闪 / 常亮 */
    LedColor expectedColor;      /* 期望：调用方要求显示的颜色 */
    LedColor lastAppliedColor;   /* 事实：上次真正写进硬件的颜色 */
    bool     blinkOn;            /* 闪烁相位：true=该亮 false=该灭；仅 SHOW_BLINK 下被 TIM4 推进 */
    bool     lastState;          /* 事实：上次真正写进硬件的亮灭 */
    uint16_t blinkHalfMs;        /* 当前闪烁半周期（ms），用于"同值不重复写 ARR" */
} Led;

/* ---- 对外接口 ---------------------------------------------------------- */

void Led_Init(void);                              /* 三路 PWM 启动，全灭，默认 500 ms 半周期 */
void Led_Set(LedColor color, LedShow show);       /* 唯一设置入口：亮什么 + 怎么亮 */
void Led_BlinkTick(void);                         /* TIM4 中断里调：只在闪烁状态下翻相位 */
void Led_SetBlinkPeriod(uint16_t halfPeriodMs);   /* 闪烁半周期 ms：数值越大越慢 */

#endif
