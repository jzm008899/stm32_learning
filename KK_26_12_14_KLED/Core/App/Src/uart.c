#include "uart.h"
#include "main.h"
#include "usart.h"
#include "servo_config.h"

#define UART_ANGLE_MAX  180u

static uint8_t rxAngle;

void uart_init()
{
    HAL_UART_Receive_IT(&huart3, &rxAngle, 1u);
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART3)
    {
        if (rxAngle <= UART_ANGLE_MAX)
        {
            servoConfig_setAngle(rxAngle);
        }

        HAL_UART_Receive_IT(&huart3, &rxAngle, 1u);
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART3)
    {
        HAL_UART_Receive_IT(&huart3, &rxAngle, 1u);
    }
}
