#include "uart.h"
#include "main.h"
#include "usart.h"
#include "motor.h"
#include "motor_config.h"
#include "history.h"

#define UART_FRAME_HEAD         0xAAu
#define UART_FRAME_SIZE         5u
#define UART_CMD_SET_TARGET     0x01u
#define UART_CMD_READ_HISTORY   0x02u
#define UART_RSP_HISTORY        0x82u
#define UART_HISTORY_FRAME_SIZE 6u
#define UART_HISTORY_READ_MAX   5u
#define UART_TX_TIMEOUT_MS      100u

typedef struct
{
    uint8_t frame[UART_FRAME_SIZE];
    uint8_t index;
    uint8_t frameReady;
} uartRxState;

static volatile uartRxState uartRx;
static uint8_t rxByte;

static void uart_sendHistoryRecord(const historyRecord *record)
{
    uint8_t frame[UART_HISTORY_FRAME_SIZE];
    uint8_t sum = 0u;
    uint8_t i;

    frame[0] = UART_FRAME_HEAD;
    frame[1] = UART_RSP_HISTORY;
    frame[2] = record->speedRp10s;
    frame[3] = (uint8_t)record->direction;
    frame[4] = (uint8_t)record->source;

    for (i = 0u; i < (UART_HISTORY_FRAME_SIZE - 1u); i++)
    {
        sum = (uint8_t)(sum + frame[i]);
    }

    frame[UART_HISTORY_FRAME_SIZE - 1u] = sum;
    HAL_UART_Transmit(&huart3, frame, UART_HISTORY_FRAME_SIZE, UART_TX_TIMEOUT_MS);
}

static void uart_handleFrame(void)
{
    uint8_t command = uartRx.frame[1];
    uint8_t speedRp10s = uartRx.frame[2];
    uint8_t direction = uartRx.frame[3];
    historyRecord records[UART_HISTORY_READ_MAX];
    uint8_t count;
    uint8_t i;

    switch (command)
    {
        case UART_CMD_SET_TARGET:
            if ((direction > (uint8_t)motorReverse) ||
                ((speedRp10s != 0u) &&
                 ((speedRp10s < MOTOR_SLOW_RP10S) || (speedRp10s > MOTOR_FAST_RP10S))))
            {
                break;
            }

            if (motorConfig_isBlocked() != 0u)
            {
                break;
            }

            motorConfig_setTarget(speedRp10s, (motorDirection)direction, motorSourceUart);
            break;

        case UART_CMD_READ_HISTORY:
            count = history_readRecent(records, UART_HISTORY_READ_MAX);
            for (i = 0u; i < count; i++)
            {
                uart_sendHistoryRecord(&records[i]);
            }
            break;

        default:
            break;
    }
}

void uart_init(void)
{
    uartRx.index = 0u;
    uartRx.frameReady = 0u;
    HAL_UART_Receive_IT(&huart3, &rxByte, 1u);
}

void uart_task(void)
{
    uint8_t sum = 0u;
    uint8_t i;

    if (uartRx.frameReady == 0u)
    {
        return;
    }

    for (i = 0u; i < (UART_FRAME_SIZE - 1u); i++)
    {
        sum = (uint8_t)(sum + uartRx.frame[i]);
    }

    if (sum == uartRx.frame[UART_FRAME_SIZE - 1u])
    {
        uart_handleFrame();
    }

    uartRx.frameReady = 0u;
}

void HAL_UART_RxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART3)
    {
        if (uartRx.frameReady == 0u)
        {
            if ((uartRx.index != 0u) || (rxByte == UART_FRAME_HEAD))
            {
                uartRx.frame[uartRx.index] = rxByte;
                uartRx.index++;

                if (uartRx.index >= UART_FRAME_SIZE)
                {
                    uartRx.index = 0u;
                    uartRx.frameReady = 1u;
                }
            }
        }

        HAL_UART_Receive_IT(&huart3, &rxByte, 1u);
    }
}

void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart->Instance == USART3)
    {
        HAL_UART_Receive_IT(&huart3, &rxByte, 1u);
    }
}
