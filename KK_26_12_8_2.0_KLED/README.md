# KK_26_12_8_2.0_KLED

在 `KK_26_12_8_1.0_KLED` 基础上加入**电脑通过串口控制舵机**：USART3 + DMA 收命令，
支持绝对位置、相对位移、步长、节拍四种参数组合，步数 / 速度 / 方向都能设。

> 这是第一个带对外通信的版本。之前的版本全部是本地控制（按键 + 光敏 + 定时器）。

## 一、命令参考

### 命令表

| 命令 | 参数 | 说明 |
| --- | --- | --- |
| `MOVETO` | `<targetUs> <stepUs> <tickEvery>` | 运动到绝对位置（500~2500 µs） |
| `MOVE` | `<+\|-> <steps> <stepUs> <tickEvery>` | 相对运动，总位移 = `steps × stepUs` |
| `STOP` | 无 | 停在当前位置并保持（不回中位） |
| `GET` | 无 | 查询位置、目标、状态 |
| `VER` | 无 | 查询固件版本 |

参数含义：

| 参数 | 范围 | 作用 |
| --- | --- | --- |
| `targetUs` | 500 ~ 2500 | 目标脉宽，超出回 `ERR RANGE` |
| `steps` | ≥ 1 | 相对运动走几步 |
| `stepUs` | ≥ 1 | 每步移动多少 µs |
| `tickEvery` | 1 ~ 255 | 每几个 20 ms 走一步，越大越慢 |

**速度的算式**：`速度 = stepUs / (tickEvery × 20 ms)`。

`MOVE` 的总位移超过满行程（2000 µs）时会自动夹到满行程，不会撞限位。

### 一次完整会话

```
> VER
VER KK_26_12_8_2.0 UART3 115200

> MOVETO 2000 10 1
OK MOVETO FROM 1500 TO 2000 STEPS 50 TIME 1000ms

> GET
POS 1730 TARGET 2000 STATE MOVING

> STOP
OK STOP AT 1730

> MOVE + 50 10 2
OK MOVE FROM 1730 TO 2000 STEPS 50

> MOVETO 3000 10 1
ERR RANGE
```

（`>` 是上位机发的，其余是单片机回的。应答都以 `\r\n` 结尾。）

### 错误码

| 码 | 触发条件 |
| --- | --- |
| `ERR SYNTAX` | 命令字不认识 / 参数个数不对 / 数字解析失败 / 多余参数 |
| `ERR RANGE` | `targetUs` 越界、`stepUs` = 0、`tickEvery` = 0 或 > 255、`steps` = 0 |
| `ERR LENGTH` | 一行超过 `UART_LINE_MAX` |
| `ERR BLOCKED` | 正在挡光，拒绝运动 |
| `ERR SENSOR` | 传感器故障，拒绝运动 |

---

## 二、实现分层

| 层 | 文件 | 职责 |
| --- | --- | --- |
| 传输 | `APP/uart.c` | 字节流 → 以 `\n` 结尾的一行；应答 DMA 发回。不认识命令 |
| 协议 | `APP/cmd.c` | 拆参数、范围检查、组应答。唯一认识命令字的地方 |
| 运动 | `APP/servo.c` | 按 `targetUs / stepUs / tickEvery` 每 20 ms 走一步 |
| 安全 | `APP/servo_mode.c` | 故障 / 挡光时打断串口命令运动 |

### 数据流

```
上位机 → PB11 → USART3->DR ─DMA1_Ch3 循环─▶ s_rxBuf[]
                    ↓ 线路空闲（IDLE）/ 半满 / 满
             HAL_UARTEx_RxEventCallback(size)
                    ↓ 算环形差值 → 行拼装器，遇 '\n' 发布一行
             主循环 Uart_TryReadLine()
                    ↓
             Cmd_Task() → 解析 → Servo_MoveTo / MoveBy / StopMotion
                    ↓
             Uart_Reply() → HAL_UART_Transmit_DMA → DMA1_Ch2 → PB10
```

### uart.c 的几个关键设计

| 设计 | 为什么 |
| --- | --- |
| `HAL_UARTEx_ReceiveToIdle_DMA()` | IDLE、半满、满都会回调，不用自己轮询 IDLE 标志 |
| 环形缓冲 + `s_rxLastPos` | DMA 循环写，CPU 只读，靠「当前位置减上次位置」算新增字节 |
| **行边界靠 `\n`，不靠 IDLE** | 上位机逐字节慢发时 IDLE 会把一帧切成多段 |
| `\r` 忽略 | 兼容 `\r\n` 和 `\n` 两种终端 |
| 双缓冲 `s_lineBuf` → `s_lineOut` | 中断里拼行，整行拼好才发布，上层没取走时新行会被丢弃而不是覆盖 |
| 超长行标记 `s_lineOverflow` | 继续吃到 `\n` 再整行丢弃，回 `ERR LENGTH` |
| `HAL_UART_ErrorCallback` 清 ORE 并重启接收 | 不处理溢出错误的话串口会永久失聪 |
| 应答 DMA + `s_txBusy` 忙标志 | 阻塞发送 20 字节要 1.7 ms，会吃掉 1 ms 节拍；忙时直接拒发不排队 |

### 安全优先级

```
传感器故障  >  挡光  >  串口指令  >  按键档位
```

- `RUN_ERROR` / `RUN_STOP` 都会调 `Servo_AbortMotion()`，打断正在执行的串口运动
- 按键选档（`ServoMode_TrySelect`）也会 `AbortMotion()`，把控制权交回档位
- 故障或挡光时发运动命令，回 `ERR SENSOR` / `ERR BLOCKED`，舵机不动

`Servo_StopMotion()` 和 `Servo_AbortMotion()` 的区别：

| 接口 | 效果 |
| --- | --- |
| `Servo_StopMotion()` | 停在当前位置并保持，不再受档位控制（`STOP` 命令用） |
| `Servo_AbortMotion()` | 取消命令运动，交回档位状态机（安全路径、按键用） |

---

## 三、硬件连接

| 信号 | 引脚 | 接到 |
| --- | --- | --- |
| USART3_TX | PB10 | USB-TTL 的 **RX** |
| USART3_RX | PB11 | USB-TTL 的 **TX** |
| GND | GND | USB-TTL 的 **GND**（必须共地） |

- 模块电平跳线拨到 **3.3V**（PB11 不耐 5V）
- 模块的 VCC **不要接**（板子已由 ST-Link 供电）
- 波特率 **115200，8N1，无流控**

> 为什么用 USART3：USART1 的 PA9/PA10 被 LED 占了，USART2 的 PA2 被 Key1 占了。
> DMA 通道：RX = DMA1_CH3，TX = DMA1_CH2（CH1 已被光敏 ADC 占用）。

---

## 四、构建与验证

| 步骤 | 结果 |
| --- | --- |
| 19 个源文件（11 生成 + 8 `APP`），`-Wall -Wextra` | 全部通过，零警告 |
| 16 个 HAL 驱动 | 全部通过 |
| 链接 | 成功 |

EIDE 实际占用（`-Og`）：**Flash 17,016 B ≈ 16.6 KB（26% / 64 KB）**，
**RAM 2,792 B ≈ 2.7 KB（13.6% / 20 KB）**。

相比 12_8_1.0（11.4 KB / 2.1 KB），UART + 命令解析大约多占 5.6 KB Flash。

---

## 五、目录结构

```
KK_26_12_8_2.0_KLED/
├── APP/                     ← 自己的代码
│   ├── app.c/.h             调度层：初始化 + 任务表 + 主循环
│   ├── cmd.c/.h             协议层：命令解析与应答
│   ├── uart.c/.h            传输层：USART3 + DMA + 行拼装
│   ├── servo.c/.h           舵机：档位扫描 + 命令运动
│   ├── servo_mode.c/.h      档位状态机（策略中心）
│   ├── led.c/.h             LED：颜色 + 显示状态
│   ├── light.c/.h           光敏：DO 数字量 + AO 模拟量（DMA 平均）
│   └── key.c/.h             按键查表分发
├── Core/                    ← CubeMX 生成（含 usart.c / dma.c）
├── Drivers/                 ← HAL 与 CMSIS（已含 UART 模块）
├── old/                     ← 重构前的旧实现，不参与编译
├── .eide/                   ← srcDirs 含 APP，incList 含 APP
└── KK_26_11_27_KLED.ioc     ← CubeMX 工程文件
```

---

## 六、调试提示

| 现象 | 可能原因 |
| --- | --- |
| 发命令没任何回应 | USB-TTL 的 TX/RX 接反；或波特率不是 115200；或模块跳线不是 3.3V |
| 收到乱码 | 没共地；或波特率不匹配 |
| 只回第一次，之后没反应 | TX 的 DMA 模式不是 `Normal`（循环模式会重复发送并搞乱 HAL 状态） |
| 回 `ERR LENGTH` | 一行超过 64 字节，或发命令时没换行导致的累积 |
| 回 `ERR BLOCKED` 但没挡光 | 光敏 DO 被拉高（接线松了、或环境太暗触发阈值） |
| 舵机不动但回了 `OK` | 舵机供电不足（必须独立 5V）；或 PA7 没接对 |

**手工验证顺序建议**：`VER` → `GET` → `MOVETO 2000 10 1` → `STOP` → `MOVE + 50 10 2`。
先短距离、单步，确认方向和幅度都对，再试大行程。

---

## 七、未做的事

- **CRC 校验**：协议里预留了 `*XX` 的位置，解析器能容忍但没校验。短距离 USB-TTL 一般不需要。
- **上位机脚本**：目前只能用串口助手手敲。要做自动化测试需要 Python + pyserial。
- **应答排队**：`s_txBusy` 为真时新应答直接丢弃。连续快速发命令时可能丢回包。
