# KK_26_11_27_KLED

STM32F103C8T6 三色 LED 的「呼吸流动 + 按键跳转」练习。
是 `KK_26_12_1_KLED`（加了舵机和光敏）之前的一版，只做灯。

## 功能

- **三路 PWM**：LED 挂在 TIM1_CH1 / CH2 / CH3（PA8 / PA9 / PA10），ARR = 999、预分频 71，
  即 72 MHz / 72 / 1000 = **1 kHz**，占空比 0..1000 共 10 位。
- **呼吸**：`Led_Duty(phase)` 是纯函数，把进度映射成亮度 —— 前 2 s 恒亮 1000，之后按 1 s 周期跑
  1000 → 0 → 1000 的三角波；上电头 150 ms 额外做一次淡入，避免一亮就满功率。
- **流动**：每 5 s 换下一个灯，方向在两端掉头，走 0 → 1 → 2 → 1 → 0 ……
- **按键跳转**：PA2 / PA4 / PA6 分别直接跳到 LED3 / LED2 / LED1；带 20 ms 防抖窗口，
  按下后短时间内连按不会重复触发。
- **时基**：TIM2 每 1 ms 进一次 `HAL_TIM_PeriodElapsedCallback`，里面调 `Led_Tick()`。

## 目录结构

| 路径 | 说明 |
| --- | --- |
| `Core/Src/app_led.c`、`Core/Inc/app_led.h` | 全部逻辑：状态结构 `Led`、亮度曲线、流动与按键处理 |
| `Core/Src/main.c` | 外设初始化 + TIM2 / EXTI 回调，主循环是空的 |
| `Core/Src/tim.c`、`gpio.c` | CubeMX 生成的 TIM1/TIM2 与 GPIO/EXTI 配置 |
| `Drivers` | STM32F1xx HAL 与 CMSIS |
| `.eide` | EIDE 工程配置 |
| `KK_26_11_27_KLED.ioc` | CubeMX 工程文件 |
| `STM32F103C8TX_FLASH.ld` | 链接脚本 |
| `Core/Src/app_old.txt` | 旧版实现，留作对照，不参与编译 |

## 构建

VS Code + EIDE 插件打开本目录（或用 `KK_26_11_27_KLED.code-workspace`），工具链选 GCC ARM，
目标 `Debug` 编译，产物在 `build/Debug/`（已被 `.gitignore` 排除）。

## 和下一版的差别

`KK_26_12_1_KLED` 在这版基础上加了舵机（TIM3_CH2）、5 个按键、光敏自动停车和 1 ms 状态机，
LED 部分改成了「颜色 + 明灭相位」的写法。
