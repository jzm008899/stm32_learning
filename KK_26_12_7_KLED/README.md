# KK_26_12_7_KLED

在 `KK_26_12_3_KLED` 基础上的一版：**把 ADC 真正接进来**（光敏 AO 模拟量 + DMA 循环采样），
并据此加了**传感器故障判定**；状态机从「边沿触发」改成「电平驱动」；LED 拆出「颜色 / 显示状态」
两个维度；自己的代码从 `Core/App/` 移到项目根目录的 `APP/`。

## 和 12_3 比改了什么

### 1. 目录：`Core/App/` → 项目根 `APP/`

自己写的 12 个文件现在平铺在 `APP/`（`.c` 和 `.h` 同目录，一个包含路径搞定）。

| 配置 | 改动 |
| --- | --- |
| `.eide/eide.yml` | `srcDirs` 加 `APP`；`incList` 加 `APP`（Debug / Release 各一份） |
| `.vscode/c_cpp_properties.json` | `includePath` 和 `browse.path` 都加 `APP` |

`Core/` 只剩 CubeMX 生成的东西。`main.c` 和 `.ioc` 与 12_3 **完全一致** —— 这次没动任何外设，
只改应用层。

### 2. ADC 接上了：AO → PA1（ADC1_IN1）

```
AO ─PA1─ 连续转换 ─DMA1_Ch1─ 循环 ─▶ s_adcBuf[32] ─(每 10 ms)─ 32 点平均 ─▶ AdcRaw
DO ─PB0─(每 1 ms)─▶ Obstacle
```

- `Light_Init()`：先 `HAL_ADCEx_Calibration_Start()` 做自校准（F1 的 ADC 不校准读数会带固定失调），
  再 `HAL_ADC_Start_DMA()` 启动循环采样。
- 启动后立刻 `__HAL_DMA_DISABLE_IT(hadc1.DMA_Handle, DMA_IT_TC)` 关掉「传输完成」中断：
  `HAL_ADC_Start_DMA()` 会顺手打开它，可循环模式下每 181 µs 就触发一次，而我们根本不需要
  「搬完一轮」的通知。**没人处理还开着的中断，就是白烧 CPU。**
- 采样参数：ADCCLK 12 MHz、55.5 周期 → 单点约 5.67 µs，32 点一轮约 181 µs。
- `Light_AdcTask()` 每 10 ms 把缓冲求平均。半字写入是原子的，所以 CPU 读到的必定是某个完整采样值，
  不会读到撕裂数据（注释里写明了这一点）。
- **极性**：越亮 → AO 电压越低 → `AdcRaw` 越大。所以 `AdcRaw` 含义是「暗度」，0 = 最亮，4095 = 全黑。
- 上电初值取中值 2048，避免「还没采到第一个真实值」就被上层的一致性判据误判成故障。

### 3. 新增：传感器故障判定

这是本版最有价值的部分。判据是两条**不可能的组合**：

```c
if ((doObstacle  && (adcRaw <= LIGHT_ADC_BRIGHT_MAX)) ||   /* DO 说有物体，AO 说很亮 */
    (!doObstacle && (adcRaw >= LIGHT_ADC_DARK_MIN)))       /* DO 说没物体，AO 说很黑 */
{
    runState = RUN_ERROR;
}
```

DO 和 AO 出自**同一个传感器**，正常情况下结论必须一致。不一致就说明两路里有一路坏了
（DO 断线被上拉卡 1、AO 断线卡高……）。

中间的正常过渡区（1000 ~ 3600）**不参与判断**，所以环境变暗不会被误报成故障 —— 这个设计细节
决定了它可用：只用「两端不可能出现的组合」，不用阈值型判断。

### 4. 用灯区分两种停机原因

| 灯的表现 | 含义 | 舵机 |
| --- | --- | --- |
| 红灯**闪** | 被遮挡 | 停止、缓慢回中位 |
| 红灯**常亮** | 传感器故障，数据不可信 | 停止、缓慢回中位 |
| 黄灯闪 | 正常慢速 | 往返扫描 |
| 绿灯闪 | 正常快速 | 往返扫描 |

12_3 只有「红灯」，分不出「被挡了」和「传感器坏了」。现在看灯就知道该不该去查接线。

### 5. 状态机改成电平驱动

12_3 存了 `LastLightObstacle` 做跳变（边沿）检测。12_7 把这个状态**删了** —— 每 1 ms 按当前
输入重新算一遍结果：

```c
RunState runState = RUN_NORMAL;
if (故障)      runState = RUN_ERROR;
else if (挡光) runState = RUN_STOP;
```

好处是没有「上次的值」要维护：输入恢复，状态自动恢复；也不会因为某次边沿没被捕捉而卡死。
`ServoModeState` 里因此只剩档位、闪烁周期、故障标志，不再有历史量。

### 6. LED 拆成「颜色」+「显示状态」两个维度

| 12_3 | 12_7 |
| --- | --- |
| `LedColor` 含 `LED_OFF` | `LedColor` 只有 GREEN=1 / YELLOW=2 / RED=3（灭不是颜色） |
| `Led_Set(color)` | `Led_Set(color, show)`，唯一入口 |
| 亮灭靠 `BlinkOn` 隐含 | 新增 `LedShow`：`OFF` / `BLINK` / `STEADY` |

- 颜色编号 = TIM1 通道号，但通道仍用 `LED_xxx_CH` 宏表达，不靠编号推算。
- 相位 `BlinkOn` **只在 BLINK 状态下**由 TIM4 推进，STEADY 时冻结。所以「常亮 → 闪烁」是从
  冻结的相位继续，不会刚切换就灭一次。
- `Led_SetSpeed()` 同值不重复写 ARR —— TIM4 开了 AutoReloadPreload，重复写会把新值推迟到下一个
  更新事件，反而出问题。
- 去重仍是「意图 vs 事实」两对比较：`WantColor/LastColor`、`BlinkOn/LastOn`。

### 7. 两处编译期防错

- **`switch` 不写 `default`**：以后给 `RunState` 或 `LedShow` 加枚举值，`-Wswitch` 会直接报警。
- **`Led_Update()` 里 `on` 默认 `false`**：万一漏处理新状态，落回「全灭」而不是乱亮某个颜色。

## 目录结构

```
KK_26_12_7_KLED/
├── APP/                    ← 我写的代码（不受 CubeMX 重新生成影响）
│   app.c/.h  key.c/.h  led.c/.h  light.c/.h  servo.c/.h  servo_mode.c/.h
├── Core/                   ← CubeMX 生成：main.c gpio.c tim.c adc.c dma.c ...
├── Drivers/                ← HAL 与 CMSIS
├── old/                    ← 重构前的 app_ctrl / app_led / app_servo，不参与编译
├── .eide/                  ← EIDE 工程配置（srcDirs 含 APP，incList 含 APP）
├── .vscode/
├── KK_26_11_27_KLED.ioc    ← CubeMX 工程文件（名字沿用最早的）
└── STM32F103C8TX_FLASH.ld
```

## 构建与验证

| 步骤 | 结果 |
| --- | --- |
| 16 个源文件（10 个生成 + 6 个 `APP`），`-Wall -Wextra` | 全部通过，零警告 |
| 15 个 HAL 驱动 | 全部通过 |
| 链接 | 成功 |

EIDE 实际构建的占用（优化 `-Og`）：

| 项目 | 已用 | 占比 |
| --- | --- | --- |
| Flash | **11,436 B ≈ 11.2 KB** | 17.45% / 64 KB |
| RAM | **2,112 B ≈ 2.1 KB** | 10.3% / 20 KB |

> 自己用命令行量体积时，必须带 `-ffunction-sections -fdata-sections` 和 `-Wl,--gc-sections`，
> 否则 15 个 HAL 驱动里没用到的函数会被整段链进去，量出来能虚高 4~5 倍。
> 也别拿 `-O0` 的数字当准 —— 优化等级直接决定代码体积。

## 标定值（换硬件要重测）

| 常量 | 值 | 依据 |
| --- | --- | --- |
| `LIGHT_ADC_BRIGHT_MAX` | 1000 | 正常室内环境亮端一般 ≤ 1000 |
| `LIGHT_ADC_DARK_MIN` | 3600 | 遮挡 / 全黑端一般 ≥ 3600 |
| `LIGHT_DO_ACTIVE` | `GPIO_PIN_SET` | 有遮挡时 DO = 高 |
| ADC 极性 | 越亮数值越大 | 实机确认，换模块可能反过来 |

这两个阈值只用来判「不可能组合」，不参与任何阈值型控制，所以留了很宽的余量。
