#include "app.h"
#include "main.h"
#include "led.h"
#include "motor.h"
#include "light.h"
#include "motor_config.h"
#include "history.h"
#include "uart.h"

typedef struct
{
    uint16_t cycleMs;
    uint32_t lastRunMs;
    void   (*task)(void);
} Task;

static Task tasks[] =
{
    {  1u, 0u, uart_task        },
    {  1u, 0u, led_task         },
    { 10u, 0u, light_task       },
    {  1u, 0u, motorConfig_task },
    { 20u, 0u, motor_task       },
};

#define TASK_COUNT (sizeof(tasks) / sizeof(tasks[0]))

void App_Init(void)
{
    uint32_t i;
    uint32_t now;

    led_init();
    motor_init();
    light_init();
    motorConfig_init();
    history_init();
    uart_init();

    now = HAL_GetTick();
    for (i = 0u; i < TASK_COUNT; i++)
    {
        tasks[i].lastRunMs = now;
    }
}

void App_Run(void)
{
    uint32_t now = HAL_GetTick();
    uint32_t i;

    for (i = 0u; i < TASK_COUNT; i++)
    {
        if ((now - tasks[i].lastRunMs) >= tasks[i].cycleMs)
        {
            tasks[i].lastRunMs = now;
            tasks[i].task();
        }
    }
}
