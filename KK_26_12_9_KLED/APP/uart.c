/* ============================================================================
 * uart.c —— 串口传输层（阶段 3：HAL 的 ReceiveToIdle + DMA）
 *
 * 职责：把 USART3 收到的字节拼成"以 \n 结尾的一行"交给上层；把应答用 DMA 发回。
 *       不认识命令、不解析、不碰舵机。
 *
 * 数据流：
 *   上位机 → PB11 → USART3->DR ─DMA1_Ch3 循环─▶ s_rxBuf[]
 *                        ↓ 线路空闲（IDLE）/ 半满 / 满 → USART3 中断
 *                  HAL_UARTEx_RxEventCallback(size)  ← size = 当前写到的绝对位置
 *                        ↓ 算差值 → s_lineBuf[] → 遇 '\n' 发布成一行
 *                  主循环 Uart_TryReadLine() → cmd 解析 → Uart_Reply() → DMA1_Ch2
 *
 * 谁调我：App_Init() → Uart_Init()
 *          USART3 中断 → HAL_UARTEx_RxEventCallback() / HAL_UART_ErrorCallback()
 *          主循环 → Uart_TryReadLine() / Uart_Reply()
 *          DMA1_Ch2 中断 → HAL_UART_TxCpltCallback()
 *
 * 注意：必须让 CubeMX 打开 USART3 全局中断（NVIC），否则 IDLE 中断不会进 CPU，
 *       RxEventCallback 永远不触发（DMA 照常在搬，但没人处理）。
 * ==========================================================================*/

#include "uart.h"
#include "usart.h"
#include "main.h"

/* ---- 模块状态 ---------------------------------------------------------- */
static uint8_t  s_rxBuf[UART_RX_BUF_SIZE];   /* DMA 循环写入，CPU 只读 */
static uint16_t s_rxLastPos;                 /* 上次处理到的环形位置 */

static char     s_lineBuf[UART_LINE_MAX];    /* 正在拼的这一行 */
static uint16_t s_lineLen;                   /* 已经拼了多少字节 */
static bool     s_lineOverflow;              /* 本行超长，已开始丢弃 */

static char           s_lineOut[UART_LINE_MAX + 1u];  /* 拼好待取的行 */
static UartLineResult s_lineResult;                   /* NONE / READY / TOO_LONG */

static uint8_t       s_txBuf[UART_TX_BUF_SIZE];       /* DMA 发送期间禁止改写 */
static volatile bool s_txBusy;                        /* 上一行还没发完 */

/* ---- 内部函数 ---------------------------------------------------------- */

/* 启动（或重启）"收到 IDLE 为止"的 DMA 接收 */
static void Uart_StartReceive(void)
{
    (void)HAL_UARTEx_ReceiveToIdle_DMA(&huart3, s_rxBuf, UART_RX_BUF_SIZE);
}

/* 一行结束：把 s_lineBuf 发布到 s_lineOut，并复位拼装状态。
   调用者：中断上下文 */
static void Uart_PublishLine(void)
{
    if (s_lineResult != UART_LINE_NONE)
    {
        /* 上一行还没被取走：丢弃本行，避免覆盖未处理的数据 */
        s_lineLen      = 0u;
        s_lineOverflow = false;
        return;
    }

    if (s_lineOverflow)
    {
        s_lineResult = UART_LINE_TOO_LONG;   /* 超长行：由上层回 ERR LENGTH */
    }
    else
    {
        for (uint16_t i = 0u; i < s_lineLen; i++)
        {
            s_lineOut[i] = s_lineBuf[i];
        }
        s_lineOut[s_lineLen] = '\0';

        s_lineResult = UART_LINE_READY;
    }

    s_lineLen      = 0u;
    s_lineOverflow = false;
}

/* 把 writePos 之前的新字节喂给行拼装器。
   writePos = HAL_UARTEx 给的 Size = 128 - CNDTR，即"当前写到的绝对位置" */
static void Uart_FeedBytes(uint16_t writePos)
{
    uint16_t count = 0u;

    if (writePos >= UART_RX_BUF_SIZE)
    {
        writePos = 0u;              /* 满缓冲：位置回到 0 */
    }

    while ((s_rxLastPos != writePos) && (count < UART_RX_BUF_SIZE))
    {
        uint8_t byte = s_rxBuf[s_rxLastPos];

        s_rxLastPos = (uint16_t)((s_rxLastPos + 1u) % UART_RX_BUF_SIZE);
        count++;

        if (byte == '\n')
        {
            Uart_PublishLine();
        }
        else if (byte == '\r')
        {
            /* 忽略：帧尾统一按 \n 判定 */
        }
        else if (s_lineLen < UART_LINE_MAX)
        {
            s_lineBuf[s_lineLen] = (char)byte;
            s_lineLen++;
        }
        else
        {
            s_lineOverflow = true;  /* 超长：继续吃到 '\n' 再整行丢弃 */
        }
    }
}

/* ---- 对外接口 ---------------------------------------------------------- */

void Uart_Init(void)
{
    s_rxLastPos    = 0u;
    s_lineLen      = 0u;
    s_lineOverflow = false;
    s_lineResult   = UART_LINE_NONE;
    s_txBusy       = false;

    Uart_StartReceive();
}

UartLineResult Uart_TryReadLine(char *line, uint16_t capacity)
{
    UartLineResult result = s_lineResult;

    if (result == UART_LINE_NONE)
    {
        return UART_LINE_NONE;
    }

    if (result == UART_LINE_READY)
    {
        uint16_t i = 0u;

        while ((s_lineOut[i] != '\0') && ((uint32_t)i + 1u < (uint32_t)capacity))
        {
            line[i] = s_lineOut[i];
            i++;
        }
        line[i] = '\0';
    }

    s_lineResult = UART_LINE_NONE;

    return result;
}

bool Uart_Reply(const char *text)
{
    uint16_t len = 0u;

    if (s_txBusy)
    {
        return false;               /* 上一行还没发完：不排队，直接拒发 */
    }

    while ((text[len] != '\0') && (len + 2u < UART_TX_BUF_SIZE))
    {
        s_txBuf[len] = (uint8_t)text[len];
        len++;
    }

    s_txBuf[len] = (uint8_t)'\r';
    len++;
    s_txBuf[len] = (uint8_t)'\n';
    len++;

    s_txBusy = true;
    if (HAL_UART_Transmit_DMA(&huart3, s_txBuf, len) != HAL_OK)
    {
        s_txBusy = false;           /* 启动失败：由上层下一轮重试 */
        return false;
    }

    return true;
}

/* ---- HAL 回调 ---------------------------------------------------------- */

/* IDLE / 半满 / 满：size 是"当前写到的绝对位置" */
void HAL_UARTEx_RxEventCallback(UART_HandleTypeDef *huart, uint16_t size)
{
    if (huart == &huart3)
    {
        Uart_FeedBytes(size);
    }
}

/* 出错（ORE/NE/FE/PE）：HAL 已经停了 DMA，这里清标志并重启接收 */
void HAL_UART_ErrorCallback(UART_HandleTypeDef *huart)
{
    if (huart != &huart3)
    {
        return;
    }

    __HAL_UART_CLEAR_OREFLAG(&huart3);

    if (huart3.RxState == HAL_UART_STATE_READY)
    {
        Uart_StartReceive();
    }
}

/* DMA1_Channel2 传输完成 */
void HAL_UART_TxCpltCallback(UART_HandleTypeDef *huart)
{
    if (huart == &huart3)
    {
        s_txBusy = false;
    }
}
