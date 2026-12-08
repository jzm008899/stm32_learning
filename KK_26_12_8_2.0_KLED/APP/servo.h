#ifndef SERVO_H
#define SERVO_H

#include "stdint.h"
#include "stdbool.h"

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
uint16_t Servo_GetPosition(void);   /* 当前脉宽 µs（500~2500）*/

/* ---- 命令运动（串口 MOVETO / MOVE 用）--------------------------------- */
/* 到位后停住不动（hold），直到按键/挡光/故障把控制权交回档位 */
void     Servo_MoveTo(uint16_t targetUs, uint16_t stepUs, uint8_t tickEvery);
void     Servo_MoveBy(int16_t deltaUs, uint16_t stepUs, uint8_t tickEvery);
void     Servo_StopMotion(void);    /* 停在当前位置并保持（STOP 命令）*/
void     Servo_AbortMotion(void);   /* 取消命令运动，交回档位控制（安全路径/按键）*/
bool     Servo_IsMoving(void);      /* 正在按命令走 */
uint16_t Servo_GetTarget(void);     /* 命令目标位置；没有命令时等于当前值 */
bool     Servo_IsValidTarget(uint16_t targetUs);  /* 500~2500 之内 */
uint16_t Servo_GetTravelUs(void);   /* 满行程 µs（MAX − MIN）*/

#endif
