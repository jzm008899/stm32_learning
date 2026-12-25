#include "app.h"
#include "main.h"
#include "led.h"
#include "motor_ctrl.h"
#include "light.h"
#include "history.h"
#include "uart.h"
#include "oled.h"

static void app_run_1ms(void)
{
    uart_task();
    led_task();
}

static void app_run_10ms(void)
{
    light_task();
}

static void app_run_20ms(void)
{
    motor_task();
    motor_display_task();
    oled_task();
}

static sched_task_t sched_tasks[] =
{
    { app_run_1ms, 1000u, 0u, 0u },
    { app_run_10ms, 100u, 0u, 0u },
    { app_run_20ms, 50u, 0u, 0u },
};

#define TASK_COUNT (sizeof(sched_tasks) / sizeof(sched_tasks[0]))

void App_Init(void)
{
    uint32_t i;
    uint32_t now;

    led_init();
    light_init();
    motor_init();
    history_init();
    uart_init();
    oled_init();

    now = HAL_GetTick();
    for (i = 0u; i < TASK_COUNT; i++)
    {
        sched_tasks[i].interval_ticks = TICK_PER_SECOND / sched_tasks[i].rate_hz;
        if (sched_tasks[i].interval_ticks < 1) {
            sched_tasks[i].interval_ticks = 1;
        }
        sched_tasks[i].last_run = now;
    }
}

void App_Run(void)
{
    uint32_t now = HAL_GetTick();
    uint32_t i;

    for (i = 0u; i < TASK_COUNT; i++)
    {
        if ((now - sched_tasks[i].last_run) >= (uint32_t)sched_tasks[i].interval_ticks)
        {
            sched_tasks[i].last_run = now;
            sched_tasks[i].task_func();
        }
    }
}
