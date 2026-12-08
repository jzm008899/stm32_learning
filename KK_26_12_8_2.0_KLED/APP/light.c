/* ============================================================================
 * light.c —— 光敏层
 *
 * 职责：把光敏模块的两路输出翻译成"有没有遮挡"和"光强原始值"。
 *       不做跳变检测（那是 ServoMode 的事），不碰舵机和灯。
 *
 * 数据流：
 *   AO ─PA1(ADC1_IN1)─ 连续转换 ─DMA1_Ch1─ 循环 ─▶ s_adcBuf[32]
 *                                                    │
 *                              Light_AdcTask(10 ms) ─┴─▶ 32 点平均 ─▶ s_light.adcRaw
 *
 *   DO ─PB0─ Light_DoTask(1 ms) ─▶ s_light.obstacleDetected
 *
 * 谁调我：任务表 1 ms 调 Light_DoTask()，10 ms 调 Light_AdcTask()
 *          ServoMode_Task 调 Light_IsObstacle()
 * ==========================================================================*/

#include "light.h"
#include "main.h"
#include "adc.h"

/* ---- 硬件参数 ---------------------------------------------------------- */
/* 实机确认：有遮挡时 DO = 高电平 */
#define LIGHT_DO_ACTIVE  GPIO_PIN_SET

/* AO 采样：ADCCLK 12 MHz、55.5 周期采样 → 单点约 5.67 µs，
   32 点一轮约 181 µs，DMA 循环覆盖；CPU 不参与单次转换 */
#define LIGHT_ADC_BUF_SIZE  32u

/* 上电初值取中值：既不算"极亮"也不算"极黑"，
   所以还没采到第一个真实值之前，不会触发上层的一致性判据 */
#define LIGHT_ADC_MID  2048u

/* ---- 模块状态 ---------------------------------------------------------- */
/* DMA 会异步写这块内存，编译器不能缓存它，所以必须 volatile */
static volatile uint16_t s_adcBuf[LIGHT_ADC_BUF_SIZE];

static volatile Light s_light;   /* 本模块唯一的可变状态 */

/* ---- 对外接口 ---------------------------------------------------------- */

/* 上电初始化：ADC 自校准 → 启动 ADC + DMA 连续采样 → 状态清零。
   必须在 MX_ADC1_Init() 之后调用（App_Init 的顺序已满足）*/
void Light_Init(void)
{
    s_light.obstacleDetected = false;
    s_light.adcRaw   = LIGHT_ADC_MID;

    /* F1 的 ADC 上电必须先自校准，否则读数带固定失调 */
    (void)HAL_ADCEx_Calibration_Start(&hadc1);

    /* 启动后硬件自己往 s_adcBuf 里循环填，不需要 CPU 参与 */
    (void)HAL_ADC_Start_DMA(&hadc1, (uint32_t *)s_adcBuf, LIGHT_ADC_BUF_SIZE);

    /* HAL_ADC_Start_DMA 会顺手打开"传输完成"中断，这里立刻关掉：
       循环模式下它每 181 µs 触发一次，我们不需要知道"搬完一轮" */
    __HAL_DMA_DISABLE_IT(hadc1.DMA_Handle, DMA_IT_TC);
}

/* 每 1 ms：读一次 DO。只更新事实，不做跳变判断 */
void Light_DoTask(void)
{
    s_light.obstacleDetected =
        (HAL_GPIO_ReadPin(LIGHT_DO_GPIO_Port, LIGHT_DO_Pin) == LIGHT_DO_ACTIVE);
}

/* 每 10 ms：把 DMA 缓冲里的 N 点求平均。
   半字写入是原子的，CPU 读到的一定是某个完整的采样值，不会读到撕裂数据；
   循环 DMA 让缓冲持续刷新，所以这次平均反映的是最近 181 µs 的光强。

   极性（实机确认）：越亮 → AO 电压越低 → adcRaw 越小。
   所以 adcRaw 是"暗度"，0 = 最亮，4095 = 全黑 */
void Light_AdcTask(void)
{
    uint32_t sum = 0u;

    for (uint32_t i = 0u; i < LIGHT_ADC_BUF_SIZE; i++)
    {
        sum += s_adcBuf[i];
    }

    s_light.adcRaw = (uint16_t)(sum / LIGHT_ADC_BUF_SIZE);
}

bool Light_IsObstacle(void)
{
    return s_light.obstacleDetected;
}

uint16_t Light_GetAdc(void)
{
    return s_light.adcRaw;
}
