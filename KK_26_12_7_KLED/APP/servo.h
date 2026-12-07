#ifndef SERVO_H
#define SERVO_H

#include "stdint.h"

/* ---- 命名约定 ---------------------------------------------------------- */
/* s_ = 文件私有实例（static，只有本 .c 能碰）；k_ = 只读表（const，放 flash） */

/* 舵机模式：决定"怎么走"，不决定"走多快"（速度由步长常量决定） */
typedef enum
{
    SERVO_HOLD = 0,     /* 朝中位 1500 µs 移动，到了就停 */
    SERVO_SLOW,         /* 匀速扫描：10 µs / 20 ms */
    SERVO_FAST          /* 匀速扫描：40 µs / 20 ms */
} ServoMode;

/* 舵机模块的全部可变状态（实例在 servo.c 里，static）*/
typedef struct
{
    ServoMode Mode;             /* 当前模式 */
    uint16_t  PositionUs;       /* 当前舵机位置，用脉宽 µs 表达（500~2500）*/
    int8_t    SweepDirection;   /* 扫描方向：+1 往 2500 走，-1 往 500 走 */
} Servo;

void Servo_Init(void);
void Servo_Task(void);              /* 每 20 ms 调一次（任务表里配的周期）*/
void Servo_SetMode(ServoMode mode);

#endif
