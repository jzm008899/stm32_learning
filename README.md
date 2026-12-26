# stm32_learning

STM32 学习过程的练习工程合集。主力板子是 STM32F103C8T6（Blue Pill），从点灯一路练到定时器、PWM、舵机和传感器联动。

## 工程列表

| 目录 | 内容 | 用到的外设 |
| --- | --- | --- |
| [`KK_26_11_27_KLED`](KK_26_11_27_KLED/) | 三色 LED 呼吸流动 + 按键跳转 | TIM1_CH1/2/3 PWM（1 kHz）、TIM2 1 ms 节拍、EXTI 按键 |
| [`KK_26_12_1_KLED`](KK_26_12_1_KLED/) | 三色 LED + 舵机 + 按键 + 光敏联动 | TIM1_CH1/2/3 PWM、TIM2 1 ms 节拍、TIM3_CH2 舵机、TIM4 闪烁、EXTI 按键、GPIO 光敏 |
| [`KK_26_12_2_KLED`](KK_26_12_2_KLED/) | 修正版：修掉挡光期间误改待恢复档位的 bug | 同 12_1，另加 ADC1 + DMA1 初始化（暂未接入控制逻辑） |
| [`KK_26_12_3_KLED`](KK_26_12_3_KLED/) | 可读性重构：拆成六个模块、任务表 + 按键表、全局变量收进模块 static；自作代码独立到 `Core/App/` | 与 12_2 功能等价，外设不变 |
| [`KK_26_12_7_KLED`](KK_26_12_7_KLED/) | ADC 接入 + 传感器故障判定 + 电平驱动状态机；代码移到根目录 `APP/` | 启用 ADC1_CH1 + DMA1 循环采样（外设配置与 12_3 相同） |
| [`KK_26_12_8_1.0_KLED`](KK_26_12_8_1.0_KLED/) | 按 [issue #1](https://github.com/jzm008899/stm32_learning/issues/1) 整改：命名、注释、类型表达统一，行为零改变 | 同 12_7（Flash 11.4 KB / RAM 2.1 KB） |
| [`KK_26_12_8_2.0_KLED`](KK_26_12_8_2.0_KLED/) | **加入串口控制舵机**：`MOVETO` / `MOVE` / `STOP` / `GET` / `VER`，步数、速度、方向可设 | 新增 USART3（PB10/PB11）+ DMA1_CH2/CH3（Flash 16.6 KB / RAM 2.7 KB） |
| [`KK_26_12_9_KLED`](KK_26_12_9_KLED/) | **舵机换成直流电机**：TB6612 + 20 kHz PWM，串口控转速与时长（方向固定正转，无编码器） | PB8/PB9 方向脚，PA7 复用为 20 kHz PWM（Flash 16.2 KB / RAM 2.7 KB） |
| [`KK_26_12_14_KLED`](KK_26_12_14_KLED/) | **回到舵机并重写**：单字节角度串口控制 + 三档摆动；代码移到 `Core/App/{Inc,Src}`，LED 改普通 GPIO | 舵机 PA7（50 Hz）、USART3 保留；移除 TB6612（Flash 12.8 KB / RAM 2.1 KB） |
| [`KK_26_12_19_KLED`](KK_26_12_19_KLED/) | **换回直流电机并补齐**：方向可逆 + 速度渐变 + 二进制帧协议（AA 帧头/校验和）+ 指令历史写 Flash；调度改主循环 `HAL_GetTick` | TB6612（PB8/PB9 方向 + PA7 20 kHz PWM），USART3 保留（Flash 14.6 KB / RAM 2.2 KB） |
| [`KK_26_12_22_KLED`](KK_26_12_22_KLED/) | **结构收敛**：`motor` + `motor_config` 合并为 `motor_ctrl`；调度器改为按频率（1000/100/50 Hz）；接口命名统一 | 外设与协议同 12_19（Flash 14.5 KB / RAM 2.2 KB） |
| [`KK_26_12_25_KLED`](KK_26_12_25_KLED/) | 加入 **OLED（I2C1，SSD1306）状态显示**：当前/目标速度、方向、停机标志、控制来源 | 新增 I2C1（PB6 SCL / PB7 SDA）；**实测问题：整页刷新慢，斜坡看不清**（Flash 20.9 KB / RAM 3.7 KB） |
| [`KK_26_12_26_KLED`](KK_26_12_26_KLED/) | **OLED 改写为增量刷新**：删掉显存和整屏队列，只重画变化字段；字体扩到 95 个 ASCII | 外设同 12_25（Flash 21.4 KB / RAM 2.7 KB，RAM 省了 1 KB） |

每个子目录都有独立的 `README.md` 和 `.gitignore`，编译产物（`build/`）不会进仓库。

## 硬件环境

- MCU：STM32F103C8T6，HSE 8 MHz × PLL9 = 72 MHz
- 外设初始化：STM32CubeMX（工程 `.ioc` 与代码一起提交，改外设后重新生成）
- 编译：EIDE（VS Code Embedded IDE）+ `arm-none-eabi-gcc`
- 下载调试：ST-Link

## 怎么打开一个工程

1. VS Code 装 EIDE 插件；
2. 直接用 VS Code 打开对应子目录（或该目录下的 `*.code-workspace`）；
3. 工具链选 GCC ARM，目标 `Debug`，编译产物落在该子目录的 `build/Debug/`。

## 新增一个练习

```bash
# 在 CubeMX 里生成到本目录下的新子文件夹后
git add 新子目录
git commit -m "add: 练习名"
git push
```

新工程的 `.gitignore` 记得至少挡住 `build/`、`.settings/`、`.eide/log`。
