#ifndef APP_H
#define APP_H

#include "stdint.h"

void App_Init(void);        /* 初始化所有模块 */
void App_Tick_1ms(void);    /* TIM2 中断里调，驱动任务表 */

#endif
