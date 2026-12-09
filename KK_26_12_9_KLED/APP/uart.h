#ifndef UART_H
#define UART_H

#include "stdint.h"
#include "stdbool.h"

/* ---- 命名约定 ---------------------------------------------------------- */
/* s_ = 文件私有实例（static，只有本 .c 能碰）；k_ = 只读表（const，放 flash）
   结构体成员 camelCase；数值常量后缀小写 u；单位放在名字末尾 */

/* ============================================================================
 * uart 模块契约（传输层：只负责收发字节与成帧，不认识命令）
 *
 * 物理层：USART3，PB10 = TX、PB11 = RX，115200 8N1
 * 接收  ：DMA1_Channel3 循环模式 + HAL_UARTEx_ReceiveToIdle_DMA；
 *         线路空闲（IDLE）/ 半满 / 满 由 USART3 中断回调，HAL 给出"当前写到的位置"
 * 成帧  ：收到 '\n' 才算一行，'\r' 忽略；超长行整行丢弃并回 ERR LENGTH
 * 发送  ：DMA1_Channel2 普通模式，一次一行；忙时拒发，绝不阻塞
 *
 * 依赖：CubeMX 里必须打开 USART3 全局中断（NVIC），否则接收回调永不触发。
 * ==========================================================================*/

#define UART_RX_BUF_SIZE  128u   /* DMA 环形缓冲长度 */
#define UART_LINE_MAX      48u   /* 单帧上限（不含 \r\n）*/
#define UART_TX_BUF_SIZE   96u   /* 一行应答的缓冲（含 \r\n 与结尾 \0）*/

/* 取行结果：NONE = 还没收到完整行 */
typedef enum
{
    UART_LINE_NONE = 0,
    UART_LINE_READY,        /* 取到一行，line 里是去掉 \r\n 的内容 */
    UART_LINE_TOO_LONG      /* 上一行超过 UART_LINE_MAX，已丢弃 */
} UartLineResult;

void Uart_Init(void);   /* 启动"收到 IDLE 为止"的 DMA 接收，状态清零 */

/* 主循环调用：取一条完整命令行；返回 READY 时 line 里是内容（已补 \0）*/
UartLineResult Uart_TryReadLine(char *line, uint16_t capacity);

/* 发送一行应答（自动补 \r\n）；上一行还没发完则返回 false，不阻塞 */
bool Uart_Reply(const char *text);

#endif
