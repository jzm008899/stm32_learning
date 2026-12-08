#ifndef SERVO_H
#define SERVO_H

#include "stdint.h"

/* ---- 命名约定 ---------------------------------------------------------- */
/* s_ = 文件私有实例（static，只有本 .c 能碰）；k_ = 只读表（const，放 flash）
   结构体成员 camelCase；数值常量后缀小写 u；单位放在名字末尾 */

/* 舵机模式：决定"怎么走"，不决定"走多快"（速度由步长常量决定） */
typedef enum
{
    SERVO_IDLE = 0,     /* 回中位并保持 1500 µs */
    SERVO_SLOW,         /* 匀速扫描：10 µs / 20 ms */
    SERVO_FAST          /* 匀速扫描：40 µs / 20 ms */
} ServoMode;

/* 扫描方向：比 int8_t 的 +1 / -1 更明确，读代码不用记符号含义 */
typedef enum
{
    SWEEP_UP = 0,       /* 往 2500 µs 走 */
    SWEEP_DOWN          /* 往 500 µs 走 */
} SweepDir;

/* 舵机模块的全部可变状态（实例在 servo.c 里，static）*/
typedef struct
{
    ServoMode mode;             /* 当前模式 */
    uint16_t  positionUs;       /* 当前舵机位置，用脉宽 µs 表达（500~2500）*/
    SweepDir  sweepDirection;   /* 扫描方向 */
} Servo;

void Servo_Init(void);
void Servo_Task(void);              /* 每 20 ms 调一次（任务表里配的周期）*/
void Servo_SetMode(ServoMode mode);

#endif
