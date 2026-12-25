# KK_26_12_25_KLED

在 12_22 的基础上加入 **OLED（SSD1306，I2C）状态显示**。这是第一个带界面的版本。

## 一、新增硬件

| 信号 | 引脚 | 说明 |
| --- | --- | --- |
| SCL | **PB6** | I2C1_SCL |
| SDA | **PB7** | I2C1_SDA |
| 模块地址 | 0x78（8 位）/ 0x3C（7 位） | 常见 0.96" 128×64 SSD1306 |
| I2C 速率 | Fast mode 400 kHz | CubeMX 生成 `i2c.c/h` |

## 二、屏幕显示内容

4 行 × 16 列，8×16 字体：

```
MOTOR STATUS
ACT  S05 FWD
TGT  S10 FWD
STOP:N REQ:KEY
```

| 行 | 含义 |
| --- | --- |
| `ACT  S05 FWD` | 当前速度等级 + 当前方向（`FWD`/`REV`/`STP`） |
| `TGT  S10 FWD` | 目标速度等级 + 目标方向 |
| `STOP:N REQ:KEY` | 是否因光敏停机；控制来源 `KEY`/`UART`/`LIGHT` |

## 三、OLED 实现

| 项 | 做法 |
| --- | --- |
| 驱动方式 | SSD1306 页寻址（每页 8 像素高、128 列） |
| 本地显存 | `oledBuffer[8][128]` = **1024 字节**（在 RAM 里） |
| 写字符 | `oled_showChar/String()` 只改显存，不碰总线 |
| 刷新 | `oled_refresh()` 把 8 页全标成待刷；`oled_task()` **每次只送 1 页** |
| 失败处理 | `oledReady = 0`，每秒重试一次 `oled_init()` |
| 上层 | `motor_display_task()` 只在状态变化时重绘（比较 7 个字段） |
| 新接口 | `motor_getState()`：一次性拷出 `motorState` 快照给显示层 |

`motorState` 结构体从 `motor_ctrl.c` 移到了 `motor_ctrl.h`，显示层才能拿到完整快照。

调度上 `motor_display_task()` 和 `oled_task()` 都被放进了 **20 ms** 的任务组。

## 四、⚠️ 实测问题：整页刷新太慢，斜坡看不清

**现象**：电机加速的斜坡在 OLED 上很难看出来。

### 原因链

1. `oled_refresh()` 一调用就把 `oledPagesLeft = 8`（整屏 8 页全部待刷）；
2. `oled_task()` 每 **20 ms 只送 1 页** → 整屏刷完需要 **8 × 20 = 160 ms**；
3. 斜坡期间 `speedLevel` **每 20 ms 变 1**，`motor_display_task()` 每次都能检测到状态变化 →
   又调用 `oled_refresh()`，而此时 `oledPagesLeft != 0`，只能置 `oledRefreshPending = 1` →
   **屏幕永远在追赶，显示的是滞后的旧数据**；
4. 每次 `oled_writePage()` 是**阻塞**的 `HAL_I2C_Mem_Write`（3 字节命令 + 128 字节数据），
   400 kHz 下约 3 ms；它和 `motor_task` 同在 20 ms 组里串行执行，会把这一轮主循环拉长，
   连带把 20 ms 节拍拖慢。

**结论**：不是电机斜坡有问题，是**屏幕刷新吞吐低于状态变化速度**。

### 可以怎么改（按性价比排序）

| 方案 | 效果 | 改动量 |
| --- | --- | --- |
| **只刷变化的页**（dirty page 位图） | 斜坡只改 `ACT` 这一行 → 2 页，8 页变 2 页，快 4 倍 | 中 |
| **限制刷新频率**（如 100~200 ms 一次） | 屏幕显示「采样时刻」的状态，不追每个速度步 | 小 |
| **`oled_task` 移出 20 ms 组**，放主循环空闲时跑 | 不拖累电机节拍 | 小 |
| I2C 改 DMA | 不阻塞 | 大 |

最直接的是前两条：显示降频 + 只刷变化页，基本就能看清斜坡。

## 五、构建与验证

| 步骤 | 结果 |
| --- | --- |
| 20 个源文件（12 生成 + 8 `Core/App`），`-Wall -Wextra` | 全部通过，零警告 |
| 17 个 HAL 驱动（新增 I2C） | 全部通过 |
| 链接 | 成功 |

EIDE 实际占用（`-Og`）：**Flash 21,404 B ≈ 20.9 KB（32.7% / 64 KB）**，
**RAM 3,784 B ≈ 3.7 KB（18.5% / 20 KB）**。

相比 12_22（14.5 KB / 2.2 KB）**增了约 6.4 KB Flash、1.5 KB RAM**，来自：

| 来源 | 约 |
| --- | --- |
| OLED 驱动 + 显示任务 | 2.1 KB |
| 字体表 `oledFont` | 0.9 KB |
| `snprintf` 引入的 libc | 2.0 KB |
| HAL I2C | 其余 |

RAM 增量主要是 1024 字节的显存 `oledBuffer`。

## 六、目录结构

```
KK_26_12_25_KLED/
├── Core/
│   ├── App/
│   │   ├── Inc/  app.h history.h key.h led.h light.h motor_ctrl.h oled.h oled_font.h uart.h
│   │   └── Src/  app.c history.c key.c led.c light.c motor_ctrl.c oled.c uart.c
│   ├── Src/               ← CubeMX 生成（新增 i2c.c）
│   └── Inc/
├── Drivers/               ← HAL 与 CMSIS（新增 I2C）
├── .eide/
└── KK_26_11_27_KLED.ioc
```

## 七、遗留问题

| 项 | 说明 |
| --- | --- |
| **OLED 整页刷新延迟** | 本版实测发现，见第四节 |
| **Flash 写仍在 EXTI 中断里** | 按键 → `motor_setTarget` → `history_append`（擦页 20~40 ms 在中断上下文） |
| **串口无 ACK** | SET_TARGET 无确认帧 |
| **`snprintf` 引入 libc 约 2 KB** | 手写整数转字符串可以省掉 |
| **标定值未实测** | 光敏阈值 1500/2500、`MOTOR_RPM_FULL = 200` |
