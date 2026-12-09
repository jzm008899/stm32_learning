/* ============================================================================
 * app.c —— 调度层
 *
 * 职责：初始化各模块，并在一张任务表里按各自的周期调用它们。
 *       它不知道灯、电机、光敏的任何细节，只知道"谁该在什么时候跑"。
 *
 * 谁调我：main.c 的 App_Init() / TIM2 中断回调 App_Tick_1ms()
 *
 * 为什么只有一张表：所有周期任务都由 TIM2 的 1 ms 节拍驱动，
 *   各自用 periodMs 分频。加一个周期任务 = 表里加一行。
 * ==========================================================================*/

#include "app.h"
#include "led.h"
#include "motor.h"
#include "light.h"
#include "motor_mode.h"
#include "uart.h"
#include "cmd.h"
#include "tim.h"        /* App_Init 负责启动 TIM2/TIM4 的节拍 */

/* ---- 一个周期任务 ------------------------------------------------------ */
typedef struct
{
    uint16_t periodMs;          /* 周期：每多少毫秒跑一次 */
    uint16_t elapsedMs;         /* 已经过了多少毫秒 */
    void   (*taskFunc)(void);   /* 时间到就调它 */
} Task;

/* ---- 任务表：顺序就是执行顺序 ----------------------------------------- */
static Task s_tasks[] =
{
    { 20u, 0u, Motor_Task     },   /* 电机每 20 ms 走一步（一个"步"= 20 ms 时间片）*/
    {  1u, 0u, Light_DoTask     },   /* 光敏 DO：每 1 ms 采一次 */
    { 10u, 0u, Light_AdcTask  },   /* 光敏 AO：每 10 ms 取一次平均 */
    {  1u, 0u, MotorMode_Task },   /* 状态机每 1 ms 跑一次（必须先采样再判断）*/
};

#define TASK_COUNT  (sizeof(s_tasks) / sizeof(s_tasks[0]))

/* ---- 对外接口 ---------------------------------------------------------- */

void App_Init(void)
{
    /* 顺序有依赖：MotorMode_Init 会调 Led_Set 和 Motor_SetMode，
       所以 Led 和 Motor 必须先初始化 */
    Led_Init();
    Motor_Init();
    Light_Init();
    MotorMode_Init();
    Uart_Init();                 /* 启动 USART3 的 RX DMA */

    /* 外设启动收在 App 层：main 只负责调用 App_Init */
    HAL_TIM_Base_Start_IT(&htim2);   /* 1 ms 节拍，驱动任务表 */
    HAL_TIM_Base_Start_IT(&htim4);   /* 闪烁节拍，只翻相位标志 */
}

void App_Tick_1ms(void)
{
    for (uint32_t i = 0u; i < TASK_COUNT; i++)
    {
        s_tasks[i].elapsedMs++;

        if (s_tasks[i].elapsedMs < s_tasks[i].periodMs)
        {
            continue;               /* 还没到周期 */
        }

        s_tasks[i].elapsedMs = 0u;
        s_tasks[i].taskFunc();
    }
}

void App_MainLoop(void)
{
    /* 主循环只做"事件处理"：解析串口命令、回话。周期任务都在 Timer 中断里 */
    Cmd_Task();
}
