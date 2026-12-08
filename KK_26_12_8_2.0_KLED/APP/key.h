#ifndef KEY_H
#define KEY_H

#include "stdint.h"

/* ---- 命名约定 ---------------------------------------------------------- */
/* s_ = 文件私有实例（static，只有本 .c 能碰）；k_ = 只读表（const，放 flash）
   结构体成员 camelCase；数值常量后缀小写 u；单位放在名字末尾 */

/* 一个按键 = 一个引脚 + 一个动作 */
typedef struct
{
    uint16_t  pin;              /* 触发这个键的引脚 */
    void    (*action)(void);    /* 按下后调用这个函数 */
} KeyEntry;

/* 按键表：声明在这里，定义在 key.c（全工程只有一份）*/
extern const KeyEntry k_keys[];

void Key_Dispatch(uint16_t gpio_pin);   /* EXTI 回调里调：查表分发 */

#endif
