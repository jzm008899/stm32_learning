# KK_26_12_2_KLED

在 `KK_26_12_1_KLED` 基础上的修正版：修掉「挡光期间按键仍会改写待恢复档位」的 bug，
并把状态切换拆成「执行层 / 用户层」两个入口。

## 改了什么

### 1. 修 bug：挡光期间不再改 `g_prev`

原版 `req()` 是这样：

```c
g_prev = r;                          /* ← 无条件赋值 */
if (!g_light_stop) set_state(r);
```

问题在 `g_prev` 那行没有守卫。挡光时（`g_light_stop = 1`）按任何键，档位虽然不切（还是红灯停止），
但 `g_prev` 已经被改成了新按下的那一档；等移开遮挡物执行 `set_state(g_prev)` 时，
恢复的是「挡光期间按下的档」，而不是「挡光前正在跑的档」。表现出来就是
**恢复到了错误的状态**，根因是记忆变量被中止条件偷偷改了。

修正后：

```c
if (g_light_stop) return;            /* 挡光期间按键直接忽略 */
g_prev = r;
set_state(r);
```

`g_prev` 只在真正生效时才更新，所以移开遮挡物恢复的永远是**遮挡前那一档**。

### 2. 拆成「执行层 / 用户层」两个入口

| 函数 | 守卫 | 谁在用 |
| --- | --- | --- |
| `apply_state()` | 无，无条件改状态 | 光敏停机、上电初始化 —— 这是系统强制，不该被按键决定 |
| `set_state()` | `g_light_stop` 为真就 return | 按键，以及以后新增的界面操作 |

守卫从 `req()` 里挪进 `set_state()`，集中在一处。以后加新的输入源（串口指令、旋钮）
直接调 `set_state()` 即可，不用每处各自判断一遍。

### 3. 闪烁速度在挡光期间仍可调（有意保留）

`set_blink()` 里那行守卫被注释掉了：挡光时按 KEY_A / KEY_B 依然能改闪烁快慢，
只是不会切档。

### 4. 新增 ADC1 + DMA1 初始化（暂未接入）

`.ioc` 里加了 ADC1_CH1（PA1）连续转换 + DMA1_Channel1 循环搬运，`main.c` 里也调了
`MX_DMA_Init()` / `MX_ADC1_Init()`。但**控制逻辑仍然读 PB0 的 `LIGHT_DO` 数字量**，
全工程没有 `HAL_ADC_Start_DMA()` 调用 —— 模拟量采样还没接进状态机，
属于给下一步（按模拟值调阈值）铺的路。

### 5. 光敏失效保护原样保留

PB0 仍是 `GPIO_PULLUP` 输入、`OBSTACLE_LEVEL` 仍是 `1U`，所以传感器断线 / 掉电 / 损坏时
依旧会被判成「有物体」并进停止档（红灯 + 舵机回中位保持）。机制和排查提示见
[`../KK_26_12_1_KLED/README.md`](../KK_26_12_1_KLED/README.md) 的「失效保护」一节。

注意：本版虽然加了 ADC/DMA，但 PB0 的下拉/上拉配置没变，这条保护**没有受到影响**。

## 目录结构

| 路径 | 说明 |
| --- | --- |
| `Core/Src/app_ctrl.c`、`Core/Inc/app_ctrl.h` | 状态机：状态表 `k_cfg`、渲染去重、按键与光敏处理 |
| `Core/Src/app_led.c` | LED：颜色 + 明灭相位，`Led_Apply()` 是唯一写 CCR 的地方 |
| `Core/Src/app_servo.c` | 舵机：保持 / 慢速 / 快速三档，`Servo_Tick()` 每 20 ms 一步 |
| `Core/Src/adc.c`、`Core/Src/dma.c` | 新增，ADC1 + DMA1 初始化（暂未使用） |
| `Core/Src/main.c` | 外设初始化与中断回调 |
| `Drivers` | STM32F1xx HAL 与 CMSIS |
| `.eide` | EIDE 工程配置 |
| `KK_26_11_27_KLED.ioc` | CubeMX 工程文件（名字沿用最早的，内容是本版的外设配置） |
| `STM32F103C8TX_FLASH.ld` | 链接脚本 |

## 构建

VS Code + EIDE 插件打开本目录（或用 `KK_26_11_27_KLED.code-workspace`），工具链选 GCC ARM，
目标 `Debug` 编译，产物在 `build/Debug/`（已被 `.gitignore` 排除）。

## 和上一版的实际差异

只动了 `Core/Src/app_ctrl.c` 的状态切换逻辑，以及新增 `adc.c` / `dma.c`；
`app_led.c`、`app_servo.c`、`tim.c` 的逻辑与 12_1 版完全一致。
`gpio.c`、`main.c`、`stm32f1xx_it.c` 的改动都来自 CubeMX 重新生成（加 ADC/DMA）。
