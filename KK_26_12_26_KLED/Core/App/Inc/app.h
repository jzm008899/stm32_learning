#ifndef APP_H
#define APP_H

#include <stdint.h>

#define TICK_PER_SECOND	1000
#define TICK_US	(1000000/TICK_PER_SECOND)

void App_Init(void);
void App_Run(void);

typedef struct
{
void(*task_func)(void);
uint16_t rate_hz;
uint16_t interval_ticks;
uint32_t last_run;
}sched_task_t;

#endif
