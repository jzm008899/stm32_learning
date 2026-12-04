/* ============================================================================
 * light.c —— 光敏层
 *
 * 职责：把 PB0 的电平翻译成"现在有没有遮挡"。
 *       不做跳变检测（那是 ServoMode 的事），不碰舵机和灯。
 *
 * 谁调我：任务表每 1 ms 调 Light_Task()
 *          ServoMode_Task 调 Light_IsObstacle()
 *
 * 硬件：光敏模块 DO → PB0，CubeMX 已配成"输入 + 内部上拉"，
 *       所以这里不重新配置 GPIO。
 * ==========================================================================*/

#include "light.h"
#include "main.h"

/* ---- 硬件参数 ---------------------------------------------------------- */
/* 实机确认：有遮挡时 DO = 1，无遮挡时 DO = 0 */
#define LIGHT_OBSTACLE_LEVEL  1U

/* ---- 状态实例：本模块唯一的可变变量 ----------------------------------- */
static volatile Light s_light;

/* ---- 对外接口 ---------------------------------------------------------- */

void Light_Init(void)
{
    /* 不读初始电平：上电一定进停止档，若此刻正好被挡，
       第一次 Light_Task 会读到 1，交给 ServoMode 当作"刚出现遮挡"处理 */
    s_light.Obstacle = 0U;
}

void Light_Task(void)
{
    uint8_t level = (uint8_t)HAL_GPIO_ReadPin(LIGHT_DO_GPIO_Port, LIGHT_DO_Pin);

    s_light.Obstacle = (uint8_t)(level == LIGHT_OBSTACLE_LEVEL);
}

uint8_t Light_IsObstacle(void)
{
    return s_light.Obstacle;
}
