# KK_26_12_8_1.0_KLED

按 [`vow0328` 提的 issue #1](https://github.com/jzm008899/stm32_learning/issues/1)
做的一轮代码审查整改。基准是 `KK_26_12_7_KLED`，**功能与行为零改变**，只动命名、注释、
类型表达和结构一致性。

> 方向选择：issue 里问「保持仓库现状，还是统一到 `StateEngine`」。本版选的是**保持仓库现状**
> （函数 `模块_大驼峰`、结构体字段 camelCase），只求仓库内部一致，没有改成 `Xxx_t` 那套风格。

## 命名整改（P1）

| 旧 | 新 | 理由 |
| --- | --- | --- |
| `LastOn` | `lastState` | 语义是「上次写进硬件的亮灭」，不是动词 |
| `WantColor` | `expectedColor` | `Want` 不是工程用语；与「事实」侧形成 期望/已应用 配对 |
| `LastColor` | `lastAppliedColor` | 明确是「上次真正写进硬件」的颜色 |
| `BlinkHalfMs` | `blinkHalfMs` | 字段统一 camelCase |
| `Obstacle` | `obstacleDetected` | 布尔量要能读成一个判断 |
| `Led_WriteChannel` | `Led_SetChannel` | 设置硬件参数用 `Set` 动词 |
| `Servo_WritePulse` | `Servo_SetPulse` | 同上 |
| `Led_SetSpeed(halfMs)` | `Led_SetBlinkPeriod(halfPeriodMs)` | 原参数名 `halfMs` 会被读成「半毫秒」 |
| `SERVO_SWEEP_STEP_SLOW/FAST` | `SERVO_SWEEP_SPEED_SLOW/FAST` | 它表达的是速度 |
| `LED_HALF_MS_DEF` | `LED_HALF_DEF_MS` | 单位放名字末尾 |
| `BLINK_HALF_MS_SLOW/FAST` | `BLINK_HALF_SLOW_MS` / `BLINK_HALF_FAST_MS` | 同上 |
| `LIGHT_ADC_UNKNOWN` | `LIGHT_ADC_MID` | 值就是中值 2048，名字说 UNKNOWN 与注释冲突 |
| `SERVO_HOLD` | `SERVO_IDLE` | `HOLD`（保持）与「回中位」语义冲突，一并修了注释 |
| `ServoMode_Select` | `ServoMode_TrySelect` | 这是会失败的操作，名字要提示调用方 |

`ServoMode_TrySelect` 是 issue 里**唯一没勾选**的一条，本版补上了 —— 挡光或传感器故障时它会
直接 return，叫 `Try` 比叫 `Select` 更诚实。

## 类型与常量（P1 / P2）

- **扫描方向从 `int8_t` 的 `+1 / -1` 改成枚举**：

  ```c
  typedef enum { SWEEP_UP = 0, SWEEP_DOWN } SweepDir;   /* 往 2500 / 往 500 */
  ```

  读代码不用再记「+1 是往哪边」。`servo.h` 因此多了 8 行，`SweepDirection` 字段改名 `sweepDirection`。
- 数值常量后缀 `U` → `u`，共 26 处。
- 结构体字段全部 camelCase（`mode` / `positionUs` / `sweepDirection` / `periodMs` / `elapsedMs` /
  `taskFunc` / `show` / `expectedColor` / `lastAppliedColor` / `blinkOn` / `lastState` / `blinkHalfMs`）。

## 结构与可维护性（P2）

- **外设启动从 `main.c` 搬进 `App_Init()`**：

  ```c
  /* app.c */
  HAL_TIM_Base_Start_IT(&htim2);   /* 1 ms 节拍，驱动任务表 */
  HAL_TIM_Base_Start_IT(&htim4);   /* 闪烁节拍，只翻相位标志 */
  ```

  `main.c` 现在只剩一句 `App_Init()`，应用层的外设启动归应用层管。
- `led.c` 里 `lit ? LED_DUTY_ON : 0U` 的三目改成 `if/else`。
- `static volatile Led s_led;` 补了注释：`static` 是内部链接、每个模块一份实例；`volatile` 是因为
  TIM4 中断会改 `blinkOn`。
- `servo.c` 把回中位和扫描拆成 `Servo_MoveToMid()` / `Servo_SweepStep()` 两个内部函数。

## 行为没变的证据

两版用同一套参数（`-Og` + `-ffunction-sections -fdata-sections` + `--gc-sections`）编译：

| | 12_7 | 12_8_1.0 |
| --- | --- | --- |
| text | 11388 | **11388** |
| data | 44 | **44** |
| bss | 2068 | **2068** |

字节数一模一样。改名和拆分内部函数没有生成任何额外代码 —— 如果哪次「纯重构」之后体积变了，
那就说明不小心动了逻辑。

## 构建与验证

| 步骤 | 结果 |
| --- | --- |
| 16 个源文件（10 个生成 + 6 个 `APP`），`-Wall -Wextra` | 全部通过，零警告 |
| 15 个 HAL 驱动 | 全部通过 |
| 链接 | 成功 |

EIDE 实际占用（`-Og`）：**Flash 11,432 B ≈ 11.2 KB（17.45% / 64 KB）**，
**RAM 2,112 B ≈ 2.1 KB（10.3% / 20 KB）**。

## 目录结构

与 `KK_26_12_7_KLED` 相同：

```
KK_26_12_8_1.0_KLED/
├── APP/        ← 自己的代码：app / key / led / light / servo / servo_mode
├── Core/       ← CubeMX 生成
├── Drivers/    ← HAL 与 CMSIS
├── old/        ← 重构前的旧实现，不参与编译
├── .eide/      ← srcDirs 含 APP，incList 含 APP
└── KK_26_11_27_KLED.ioc
```

## issue #1 落实情况

| 分类 | 条目 | 状态 |
| --- | --- | --- |
| P1 · 命名 | 12 条 | 全部完成 |
| P1 · 注释与实现不符 | 2 条 | 全部完成 |
| P2 · 可维护性 | 3 条 | 全部完成 |
| P2 · 大小写与后缀 | 2 条 | 全部完成 |
| 遗留 | `ServoMode_Select` 统一 | 已完成（改为 `ServoMode_TrySelect`） |

## 说明

- 12_3 和 12_2 里被点名的同类问题**没有同步**（issue 建议先改 12_3 再同步 12_7）。这两版作为历史
  版本保留原样，只在最新版上保持一致性。
- 目录名带点号（`12_8_1.0`），在命令行里不影响使用，git 也不需要转义。
