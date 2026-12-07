/* ============================================================================
 * app.c —— 调度层
 *
 * 职责：初始化各模块，并在一张任务表里按各自的周期调用它们。
 *       它不知道灯、舵机、光敏的任何细节，只知道"谁该在什么时候跑"。
 *
 * 谁调我：main.c 的 App_Init() / TIM2 中断回调 App_Tick_1ms()
 *
 * 为什么只有一张表：所有周期任务都由 TIM2 的 1 ms 节拍驱动，
 *   各自用 PeriodMs 分频。加一个周期任务 = 表里加一行。
 * ==========================================================================*/

#include "app.h"
#include "led.h"
#include "servo.h"
#include "light.h"
#include "servo_mode.h"

/* ---- 一个周期任务 ------------------------------------------------------ */
typedef struct
{
    uint16_t PeriodMs;          /* 周期：每多少毫秒跑一次 */
    uint16_t ElapsedMs;         /* 已经过了多少毫秒 */
    void   (*TaskFunc)(void);   /* 时间到就调它 */
} Task;

/* ---- 任务表：顺序就是执行顺序 ----------------------------------------- */
static Task s_tasks[] =
{
    { 20U, 0U, Servo_Task     },   /* 舵机每 20 ms 走一步（对齐 50 Hz 帧）*/
    {  1U, 0U, Light_DoTask     },   /* 光敏 DO：每 1 ms 采一次 */
    { 10U, 0U, Light_AdcTask  },   /* 光敏 AO：每 10 ms 取一次平均 */
    {  1U, 0U, ServoMode_Task },   /* 状态机每 1 ms 跑一次（必须先采样再判断）*/
};

#define TASK_COUNT  (sizeof(s_tasks) / sizeof(s_tasks[0]))

/* ---- 对外接口 ---------------------------------------------------------- */

void App_Init(void)
{
    /* 顺序有依赖：ServoMode_Init 会调 Led_Set 和 Servo_SetMode，
       所以 Led 和 Servo 必须先初始化 */
    Led_Init();
    Servo_Init();
    Light_Init();
    ServoMode_Init();
}

void App_Tick_1ms(void)
{
    for (uint32_t i = 0U; i < TASK_COUNT; i++)
    {
        s_tasks[i].ElapsedMs++;

        if (s_tasks[i].ElapsedMs < s_tasks[i].PeriodMs)
        {
            continue;               /* 还没到周期 */
        }

        s_tasks[i].ElapsedMs = 0U;
        s_tasks[i].TaskFunc();
    }
}
