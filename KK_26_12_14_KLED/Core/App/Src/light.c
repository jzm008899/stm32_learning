#include "light.h"
#include "main.h"
#include "adc.h"

#define LIGHT_ADC_SAMPLES  32u
#define LIGHT_ADC_DIV      10u

typedef enum {
    lightBright = 0,
    lightDark
} lightObstacleState;

static uint16_t adcBuf[LIGHT_ADC_SAMPLES];
static uint16_t adcAvg;
static uint8_t  tick;
static lightObstacleState obstacle;

static const uint16_t adcThreshold[2] = { 1500u, 2500u };

static uint16_t light_sampleAdc()
{
    uint32_t sum = 0u;
    uint32_t i;

    for (i = 0u; i < LIGHT_ADC_SAMPLES; i++)
    {
        sum += adcBuf[i];
    }

    return (uint16_t)(sum / LIGHT_ADC_SAMPLES);
}

void light_init()
{
    HAL_ADCEx_Calibration_Start(&hadc1);
    HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adcBuf, LIGHT_ADC_SAMPLES);
    __HAL_DMA_DISABLE_IT(hadc1.DMA_Handle, DMA_IT_TC);

    obstacle = (HAL_GPIO_ReadPin(LIGHT_DO_GPIO_Port, LIGHT_DO_Pin) == GPIO_PIN_SET) ? lightDark : lightBright;
}

void light_task()
{
    uint8_t doNow = (uint8_t)(HAL_GPIO_ReadPin(LIGHT_DO_GPIO_Port, LIGHT_DO_Pin) == GPIO_PIN_SET);

    if (++tick >= LIGHT_ADC_DIV)
    {
        tick = 0u;
        adcAvg = light_sampleAdc();

        if ((doNow != 0u) && (adcAvg >= adcThreshold[lightDark]))
        {
            obstacle = lightDark;
        }
        if ((doNow == 0u) && (adcAvg <= adcThreshold[lightBright]))
        {
            obstacle = lightBright;
        }
    }
}

uint8_t light_isObstacle()
{
    return (uint8_t)obstacle;
}
