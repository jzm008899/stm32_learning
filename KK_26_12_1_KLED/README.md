# KK_26_12_1_KLED

STM32F103C8T6（Blue Pill）上的「三色 LED + 舵机 + 按键 + 光敏」联动示例。
STM32CubeMX 生成外设初始化，EIDE（VS Code Embedded IDE）+ GCC 工具链构建，基于 HAL 库。

## 功能

- **三色 LED**：PA8 / PA9 / PA10 复用为 TIM1_CH1 / CH2 / CH3 硬件 PWM，红黄绿三路独立控制。
  注意通道号与颜色不是顺序对应，接线说明见 `Core/Inc/app_led.h` 顶部注释。
- **闪烁节拍**：TIM4 中断只翻转「亮/灭」标志，不直接写 CCR；实际电平统一由 `Led_Apply()` 刷，
  避免中断和主循环抢寄存器。改闪烁频率靠 `Led_SetBlinkHalfMs()` 重设 TIM4 ARR（慢 500 / 快 100）。
- **舵机**：50 Hz PWM，三种模式 —— `SERVO_HOLD` 缓慢回中位 1500 µs、`SERVO_SLOW` 慢速往返、
  `SERVO_FAST` 快速往返。
- **按键**：全部走 EXTI 中断。PA2 停止 / PA4 慢速 / PA6 快速 / PB1 闪烁变快 / PA0 闪烁变慢。
- **光敏**：PB0 读 DO 判断是否遮挡，检测到物体时自动停车；`g_light_stop` 用于区分「停止」是
  按键触发的还是光敏触发的，恢复时能回到原来的档位。
- **1 ms 状态机**：TIM2 中断驱动 `Ctrl_Tick1ms()`，状态机、光敏采样、舵机分频都在这里推进。

## 目录结构

| 路径 | 说明 |
| --- | --- |
| `Core/Src`、`Core/Inc` | 应用代码：`app_ctrl.c` 状态机与按键/光敏，`app_led.c` 灯，`app_servo.c` 舵机 |
| `Drivers` | STM32F1xx HAL 驱动与 CMSIS |
| `.eide` | EIDE 工程配置（`build/` 与日志已忽略） |
| `KK_26_11_27_KLED.ioc` | CubeMX 工程文件，改外设后重新生成代码 |
| `STM32F103C8TX_FLASH.ld` | 链接脚本 |
| `Core/Src/app_old.txt` | 旧版实现，留作对照，不参与编译 |

## 构建

1. VS Code 安装 EIDE 插件，打开本目录（或用 `KK_26_11_27_KLED.code-workspace`）；
2. 工具链选 GCC ARM（`arm-none-eabi-gcc`）；
3. 目标选 `Debug` 编译，产物在 `build/Debug/`（`.elf` / `.hex` / `.map`）。

## 说明

- `build/`、`.settings/`、`.eide/log` 已写进 `.gitignore`，提交时不要 `git add -f` 把编译产物带进来。
- 外设改动请改 `.ioc` 再重新生成，避免手写 `main.c` 里的 `USER CODE` 区块之外的内容被覆盖。
