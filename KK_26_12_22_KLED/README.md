# KK_26_12_22_KLED

在 12_19 基础上的一轮**结构收敛**：把电机硬件层与策略层合并成 `motor_ctrl.c`，
调度器改成「按频率」定义，接口命名统一。**功能与 12_19 等价**，没有新增外设。

## 一、与 12_19 的差异

### 1. 电机层合并：`motor` + `motor_config` → `motor_ctrl`

| 12_19 | 12_22 |
| --- | --- |
| `motor.c`（占空比 / 方向 / 渐变） | `motor_ctrl.c` 一个文件全包 |
| `motor_config.c`（目标 / 光敏 / LED / 历史） | 同上 |
| `motorConfig_setTarget()` | `motor_setTarget(speed, dir, source)` |
| `motorConfig_task()`（1 ms，光敏） | 光敏检测并入 `motor_task()`（20 ms） |
| `motorConfig_isBlocked()` | `motor_isBlocked()` |

`motor_stop()` 被 `motor_setOutput(0u, motorStop)` 取代 —— 光敏停机时**不再清掉目标速度和方向**，
所以恢复时不需要额外记住 `lastSpeed / lastDirection`（12_19 里要存一堆 last*，这版靠
`targetSpeedLevel` 本身就保留着，状态更少）。

### 2. 调度器改成「按频率」

12_19 的任务表是 `{周期毫秒, 上个时间戳, 函数}`；12_22 的调度项是：

```c
typedef struct
{
    void (*task_func)(void);
    uint16_t rate_hz;          /* 多快跑一次（Hz） */
    uint16_t interval_ticks;   /* 由 TICK_PER_SECOND / rate_hz 算出来 */
    uint32_t last_run;
} sched_task_t;
```

调度项从 5 条缩成 3 条，把同一频率的任务合并成一个组：

| 频率 | 函数 | 干什么 |
| --- | --- | --- |
| **1000 Hz** | `app_run_1ms()` | `uart_task()` + `led_task()` |
| **100 Hz** | `app_run_10ms()` | `light_task()` |
| **50 Hz** | `app_run_20ms()` | `motor_task()`（含光敏检测与渐变） |

写法更接近「多快跑一次」的直觉；`interval_ticks` 会夹到至少 1，不会出现 0。

如果 `rate_hz > TICK_PER_SECOND`（1000），`TICK_PER_SECOND / rate_hz` 会得 0，初始化时
夹到 1 —— 也就是最快只能每 1 ms 一次，不会变成死循环。

### 3. 接口命名统一

| 12_19 | 12_22 |
| --- | --- |
| `keyFindRunMap()` | `keyHandlePin()` |
| `speedRp10s` | `speedLevel` |
| `source` / `motorSource*` | `controlSource` / `motorControlSource*` |
| `uint8_t stoppedByLight` | 枚举 `motorLightStop { noByLight, byLight }` |
| `uartRx.frameReady` | 枚举 `uartFrameState { noReady, ready }` |
| `lightObstacleState` 定义在 light.c 内部 | 移到 `light.h`，可被 motor_ctrl 使用 |

`light_isObstacle()` 现在返回 `lightObstacleState` 的语义（`lightBright` / `lightDark`），
`motor_task` 里可以直接写 `if (light_isObstacle() != lightBright)`。

### 4. 行为上的一处变化：光敏停机变慢了

12_19 里光敏检测由 **1 ms** 的 `motorConfig_task` 负责 —— 挡光后 1 ms 内就停。
12_22 里这段逻辑并进了 **20 ms** 的 `motor_task`。

所以最坏响应时间变成：`light_task` 最多 10 ms 才更新一次 + `motor_task` 最多 20 ms 才检查一次
≈ **30 ms**（12_19 约 11 ms）。

对「电机加减速」这种应用通常无所谓；但如果挡光停机要求更快（比如机械臂防夹），
建议把光敏检测单独留一个 1 ms 的任务，或直接在 `light_task` 里触发 `motor_setOutput(0u, motorStop)`。

## 二、模块

| 文件 | 职责 |
| --- | --- |
| `app.c/.h` | 调度器（频率 → ticks）+ 初始化 |
| `motor_ctrl.c/.h` | 目标设置、光敏停机/恢复、渐变、占空比、方向、LED 颜色、历史记录 |
| `history.c/.h` | Flash 环形记录（写 / 读最近 N 条） |
| `uart.c/.h` | 帧解析（`0xAA` 帧头 + 校验）与历史应答 |
| `led.c/.h` | LED 颜色 + 闪烁（`HAL_GetTick` 驱动） |
| `light.c/.h` | 光敏 DO + ADC 平均 |
| `key.c/.h` | 按键表：停止/慢/快/正转/反转 |

## 三、协议（与 12_19 相同，未变）

上行 5 字节：`AA cmd speed dir sum`
- `0x01` SET_TARGET（speed 0 或 5~10）
- `0x02` READ_HISTORY

下行 6 字节：`AA 82 speed dir source sum`（source：0 按键 / 1 串口 / 2 光敏停机）

校验和 = 前面所有字节相加取低 8 位。`SET_TARGET` 没有 ACK。

## 四、构建与验证

| 步骤 | 结果 |
| --- | --- |
| 18 个源文件（11 生成 + 7 `Core/App`），`-Wall -Wextra` | 全部通过，零警告 |
| 16 个 HAL 驱动 | 全部通过 |
| 链接 | 成功 |

EIDE 实际占用（`-Og`）：**Flash 14,872 B ≈ 14.5 KB（22.7% / 64 KB）**，
**RAM 2,232 B ≈ 2.2 KB（10.9% / 20 KB）**。

## 五、目录结构

```
KK_26_12_22_KLED/
├── Core/
│   ├── App/
│   │   ├── Inc/  app.h history.h key.h led.h light.h motor_ctrl.h uart.h
│   │   └── Src/  app.c history.c key.c led.c light.c motor_ctrl.c uart.c
│   ├── Src/               ← CubeMX 生成
│   └── Inc/
├── Drivers/
├── .eide/
└── KK_26_11_27_KLED.ioc
```

## 六、保留的已知问题

| 项 | 说明 |
| --- | --- |
| **Flash 写仍在中断里** | 按键 → `motor_setTarget` → `history_append` → 擦写 Flash（擦页 20~40 ms）发生在 EXTI 中断上下文 |
| **光敏响应变慢** | 1 ms → 约 30 ms（见第一节第 4 点） |
| **串口无 ACK** | SET_TARGET 无确认帧 |
| **阈值未标定** | 光敏 1500/2500 需按实际模块标定；`MOTOR_RPM_FULL = 200` 也需实测 |
| **命名仍不统一** | 本版内部 `app_run_1ms` / `interval_ticks` 是下划线风格，`motorControlSourceKey` 是驼峰风格 |
