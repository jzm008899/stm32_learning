#include "app.h"
#include "led.h"
#include "servo.h"
#include "light.h"
#include "servo_config.h"
#include "uart.h"

typedef struct
{
    uint16_t cycleMs;
    uint16_t sinceLastMs;
    void   (*task)(void);
} Task;

static Task tasks[] =
{
    { 20u, 0u, servo_task       },//周期，上次距离现在时间，任务
    {  1u, 0u, light_task       },
    {  1u, 0u, servoConfig_task },
};

void App_Init(void)
{
    led_init();
    servo_init();
    light_init();
    servoConfig_init();
    uart_init();
}

void App_Tick_1ms(void)
{
    uint32_t i;

    for (i = 0u; i < (sizeof(tasks) / sizeof(tasks[0])); i++)
    {
        tasks[i].sinceLastMs++;

        if (tasks[i].sinceLastMs >= tasks[i].cycleMs)
        {
            tasks[i].sinceLastMs = 0u;
            tasks[i].task();
        }
    }
}
