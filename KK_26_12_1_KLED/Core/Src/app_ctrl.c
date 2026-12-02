#include "app_ctrl.h"
#include "app_led.h"
#include "app_servo.h"
#include "main.h"

volatile uint8_t  g_state;
volatile uint8_t  g_prev;
volatile uint16_t g_blink_ms;
volatile uint8_t  g_light_stop;

typedef struct
{
    LedColor  color;
    ServoMode servo;
} StateCfg;

/* 状态表：一行就是一个档位的全部表现，改需求只改这张表 */
static const StateCfg k_cfg[3] =
{
    { LED_RED,    SERVO_HOLD },   /* 0 停止 */
    { LED_YELLOW, SERVO_SLOW },   /* 1 慢速 */
    { LED_GREEN,  SERVO_FAST }    /* 2 快速 */
};

static uint8_t s_light_now;                      /* 上次采到的光敏结论 */
static uint8_t s_tick20;                         /* 20 ms 分频计数 */
static uint8_t s_render_state = 0xFFU;
static uint8_t s_render_phase = 0xFFU;

/* 只在"状态或亮灭相位变了"时才写 CCR */
static void render(void)
{
    uint8_t phase = Led_Phase();

    if (g_state == s_render_state && phase == s_render_phase) return;

    s_render_state = g_state;
    s_render_phase = phase;
    Led_Apply(k_cfg[g_state].color, phase);
}

static void set_state(uint8_t s)
{
    g_state = s;
    Servo_SetMode(k_cfg[s].servo);
    render();
}

static void req(uint8_t r)
{
    g_prev = r;
    if (!g_light_stop) set_state(r);     /* 有物体时只记档位，不切 */
}

static void set_blink(uint16_t ms)
{
    g_blink_ms = ms;
    Led_SetBlinkHalfMs(ms);
}

void Ctrl_Init(void)
{
    g_state      = 0U;
    g_prev       = 0U;
    g_blink_ms   = 500U;
    g_light_stop = 0U;

    s_light_now    = 0U;
    s_tick20       = 0U;
    s_render_state = 0xFFU;
    s_render_phase = 0xFFU;

    Led_SetBlinkHalfMs(g_blink_ms);
    Servo_SetMode(k_cfg[0].servo);
    render();
}

void Ctrl_Tick1ms(void)
{
    uint8_t now;

    /* ① 20 ms 一次：舵机走一步 */
    if (++s_tick20 >= 20U)
    {
        s_tick20 = 0U;
        Servo_Tick();
    }

    /* ② 光敏轮询：只有跳变那 1 ms 才动作 */
    now = (HAL_GPIO_ReadPin(LIGHT_DO_GPIO_Port, LIGHT_DO_Pin) == OBSTACLE_LEVEL) ? 1U : 0U;

    if (now != s_light_now)
    {
        s_light_now = now;

        if (now)
        {
            g_light_stop = 1U;
            set_state(0U);          /* 挡光：红灯 + 回中位 */
        }
        else
        {
            g_light_stop = 0U;
            set_state(g_prev);      /* 移开：回到遮挡前那一档 */
        }
    }

    /* ③ 渲染：相位被 TIM4 翻过才真正写 CCR */
    render();
}

void Ctrl_ReqStop(void)        { req(0U); }
void Ctrl_ReqSlow(void)        { req(1U); }
void Ctrl_ReqFast(void)        { req(2U); }
void Ctrl_ReqBlinkFaster(void) { set_blink(100U); }
void Ctrl_ReqBlinkSlower(void) { set_blink(500U); }
