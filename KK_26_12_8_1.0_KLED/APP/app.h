#ifndef APP_H
#define APP_H

#include "stdint.h"

/* ---- 命名约定 ---------------------------------------------------------- */
/* s_ = 文件私有实例（static，只有本 .c 能碰）；k_ = 只读表（const，放 flash）
   结构体成员 camelCase；数值常量后缀小写 u；单位放在名字末尾 */

void App_Init(void);        /* 初始化所有模块 */
void App_Tick_1ms(void);    /* TIM2 中断里调，驱动任务表 */

#endif
