#ifndef LIGHT_H
#define LIGHT_H

#include "stdint.h"
#include "stdbool.h"

/* ---- 命名约定 ---------------------------------------------------------- */
/* s_ = 文件私有实例（static，只有本 .c 能碰）；k_ = 只读表（const，放 flash）
   结构体成员 camelCase；数值常量后缀小写 u；单位放在名字末尾 */

/* ============================================================================
 * light 模块契约
 *
 * 光敏模块两路输出：
 *   DO  数字量 → PB0，1 ms 轮询，回答"现在有没有遮挡"
 *   AO  模拟量 → PA1(ADC1_IN1)，ADC + DMA 后台循环采样，本模块定期取平均
 *
 * 只报告事实（当前遮挡？当前原始值？），不做跳变判断（那是 MotorMode 的事），
 * 不碰灯和舵机。
 * ==========================================================================*/

typedef struct
{
    bool     obstacleDetected;   /* DO：true = 当前有遮挡 */
    uint16_t adcRaw;     /* AO：最近一轮 N 点平均（0..4095）。
                            实机极性：越亮 → 电压越低 → 数值越大越暗 */
} Light;

/* AO 的极值判据（实测标定，单位 LSB）：
   正常室内环境下，亮端一般 ≤ 1000，遮挡/全黑端一般 ≥ 3600。
   这两个值只用来判"不可能组合"，不参与任何阈值型控制 */
#define LIGHT_ADC_BRIGHT_MAX  1000u
#define LIGHT_ADC_DARK_MIN    3600u

void Light_Init(void);        /* ADC 自校准 → 启动 ADC/DMA 循环采样 → 状态清零 */
void Light_DoTask(void);        /* 1 ms：读 DO，更新 obstacleDetected */
void Light_AdcTask(void);     /* 10 ms：把 DMA 缓冲求平均，更新 adcRaw */
bool Light_IsObstacle(void);  /* 当前是否遮挡 */
uint16_t Light_GetAdc(void);  /* 当前 AO 平均值 */

#endif
