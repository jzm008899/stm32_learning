# KK_26_12_3_KLED

在 `KK_26_12_2_KLED` 基础上做的一次**可读性重构**：功能完全不变，把原来三个文件
（`app_ctrl` / `app_led` / `app_servo`）按职责拆成六个模块，用任务表和按键表取代手写分支。

## 改了什么

### 1. 按职责拆成六个模块

| 层 | 文件 | 职责 | 谁调它 |
| --- | --- | --- | --- |
| 调度 | `app.c` / `app.h` | 初始化各模块；按周期跑任务表 | `main.c` |
| 状态机 | `servo_mode.c` / `servo_mode.h` | 决定当前档位并推给灯和舵机；**唯一同时认识 Led / Servo / Light 的模块** | 任务表（1 ms）、`key.c` |
| 舵机 | `servo.c` / `servo.h` | 按模式移动；持有位置与方向 | 任务表（20 ms） |
| 灯 | `led.c` / `led.h` | 颜色 + 闪烁相位；`Led_Set()` 内部去重 | `servo_mode`、TIM4 中断 |
| 按键 | `key.c` / `key.h` | 引脚 → 动作；只查表转发，无业务逻辑 | `HAL_GPIO_EXTI_Callback()` |
| 光敏 | `light.c` / `light.h` | PB0 电平 → 是否有遮挡；**不做跳变检测** | 任务表（1 ms） |

对照 12_2：`app_ctrl` → `app` + `servo_mode` + `light`；`app_led` → `led`；`app_servo` → `servo`。

### 2. 周期任务变成一张表

```c
static Task s_tasks[] =
{
    { 20U, 0U, Servo_Task     },   /* 舵机每 20 ms 走一步（对齐 50 Hz 帧）*/
    {  1U, 0U, Light_Task     },   /* 光敏每 1 ms 采一次 */
    {  1U, 0U, ServoMode_Task },   /* 状态机每 1 ms 跑一次（必须先采样再判断）*/
};
```

加一个周期任务 = 表里加一行，不用再在 TIM2 回调里手写分频判断。表的顺序就是执行顺序，
而 `Light_Task` 必须排在 `ServoMode_Task` 前面，否则状态机判断的是上一毫秒的采样值。

### 3. 按键变成查表

```c
const KeyEntry k_keys[] =
{
    { Key1_Pin,  Key_SelectStop        },  /* PA2 停止 */
    { Key2_Pin,  Key_SelectSlow        },  /* PA4 慢速 */
    { Key3_Pin,  Key_SelectFast        },  /* PA6 快速 */
    { KEY_A_Pin, ServoMode_BlinkFaster },  /* PB1 闪快 */
    { KEY_B_Pin, ServoMode_BlinkSlower },  /* PB5 闪慢 */
};
```

`Key_Dispatch(gpio_pin)` 遍历表、匹配引脚、调对应动作。加键 = 加一行。

### 4. 12_2 那个 bug 从「入口守卫」升级成「结构保证」

12_2 靠 `req()` 开头 `if (g_light_stop) return;` 挡住。12_3 把判断收进**唯一入口**：

```c
void ServoMode_Select(ServoMode mode)
{
    if (s_mode.StoppedByLight) return;   /* 挡光期间：不改档，也不记 LastMode */
    s_mode.LastMode = mode;
    ServoMode_ApplyMode(mode);
}
```

`ServoMode_ApplyMode()` 是 `static` 内部函数，外部拿不到。所以**没有任何一条外部路径能绕过
守卫去改 `LastMode`** —— 从「记得写判断」变成「写不出忘记判断」。光敏停机走
`ServoMode_ApplyMode()`（高权限），这是唯一的不受守卫限制的调用点。

### 5. 状态收进各模块自己的 static 实例

12_2 的四个全局变量 `g_state` / `g_prev` / `g_blink_ms` / `g_light_stop` 全部消失，
改为按模块归属：

| 12_2 全局变量 | 12_3 归到 |
| --- | --- |
| `g_state` / `g_prev` / `g_blink_ms` / `g_light_stop` | `servo_mode.c` 里的 `static volatile ServoModeState s_mode` |
| 光敏结论 | `light.c` 里的 `static volatile Light s_light` |
| LED 亮灭/颜色缓存 | `led.c` 里的 `static` 实例 |
| 舵机位置/方向 | `servo.c` 里的 `static` 实例 |

全工程已无 `g_` 前缀全局变量。

### 6. 按键明确不消抖，并写清了理由

`key.c` 顶部注释：

> 按键不消抖：所有动作都是写绝对值（设为某档、设为某个闪烁周期），
> 抖动导致重复执行十次，结果和一次相同。

因为每个动作都是幂等的，抖动只是重复写同一个值，不需要过滤。这个决定从此有据可查，
不用以后再来猜「当时是不是忘了」。

## 目录结构

| 路径 | 说明 |
| --- | --- |
| `Core/Src/app.c`、`Core/Inc/app.h` | 调度层：初始化 + 任务表 |
| `Core/Src/servo_mode.c` | 档位状态机（策略中心） |
| `Core/Src/servo.c` | 舵机驱动：模式、位置、扫描方向 |
| `Core/Src/led.c` | LED 驱动：颜色 + 闪烁相位 + 去重 |
| `Core/Src/key.c` | 按键查表分发 |
| `Core/Src/light.c` | 光敏采样 |
| `old/` | **重构前**的 `app_ctrl` / `app_led` / `app_servo` 原文件，**不参与编译**，留作对照 |
| `Core/Src/adc.c`、`Core/Src/dma.c` | ADC1 + DMA1 初始化（仍未接入，同 12_2） |
| `Core/Src/main.c` | 外设初始化；TIM2 → `App_Tick_1ms()`，TIM4 → `Led_BlinkTick()`，EXTI → `Key_Dispatch()` |
| `Drivers` | STM32F1xx HAL 与 CMSIS |
| `.eide` | EIDE 工程配置 |
| `KK_26_11_27_KLED.ioc` | CubeMX 工程文件（名字沿用最早的，内容是本版配置） |

`old/` 里的文件不在 `compile_commands.json` 的 32 个编译单元中，确认不参与构建。

## 构建

VS Code + EIDE 插件打开本目录，工具链选 GCC ARM，目标 `Debug`，产物在 `build/Debug/`。

## 和 12_2 的关系

**功能完全等价**：三个档位（停止 / 慢速 / 快速）、五个按键、光敏遮挡停机与恢复、
闪烁半周期 500 / 100 ms 调速，行为一模一样。改的是组织方式，不是行为。
`old/` 里保留着重构前的实现，可以直接对照。

## 仍然没解决的一件事

**ADC1 + DMA1 依旧没接入**：`adc.c` / `dma.c` 只做了初始化，全工程没有
`HAL_ADC_Start()` 或 `HAL_ADC_Start_DMA()`，光敏仍读 PB0 的数字量。

（12_2 里 `main.c` 那句 `/* PA0 */` 的错误注释，本版已经不存在 —— 按键分发挪到
`key.c` 的表格里，`main.c` 只剩一行 `Key_Dispatch()`，注释写的是 `PA2/PA4/PA6/PB1/PB5`。）
