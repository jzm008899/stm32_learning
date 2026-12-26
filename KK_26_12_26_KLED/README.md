# KK_26_12_26_KLED

在 12_25 基础上**重写 OLED 显示层**，针对 12_25 实测的「整页刷新太慢、斜坡看不清」做改造：
去掉显存和整屏刷新队列，改成**只重画变化的字段**。

## 一、对 12_25 那个问题的回应

### 12_25 为什么慢

```
oled_refresh() → 8 页全部待刷
oled_task()    → 每 20 ms 只写 1 页 → 整屏 160 ms
斜坡           → 每 20 ms 速度变 1 → 每 20 ms 都请求刷新 → 永远在追
```

### 12_26 怎么改的

| | 12_25 | 12_26 |
| --- | --- | --- |
| 显存 | `oledBuffer[8][128]`（1024 B） | **无**，直接写屏 |
| 刷新方式 | 整屏 8 页排队 | **只重画变化字段** |
| 一次刷新耗时 | 整屏 160 ms | 斜坡时只有 2 个数字（约 2 个字符） |
| 字符表 | 59 个字符 | **95 个 ASCII**（`' '` ~ `'~'`） |
| 显示任务 | `motor_display_task()` + `oled_task()` | 合并为 `oledTask()` |

`oledTask()` 每 20 ms 比较一次 `motorState` 快照，只重画这些字段：

- `ACT` 行的速度、方向
- `TGT` 行的目标速度、目标方向
- `STOP` 标志、`REQ` 来源

画完结算 `displayedMotor = current`，下次没变就什么都不写。
斜坡时只有速度那两个数字在变，所以每次只刷 2 个字符。

## 二、OLED 层的变化

### 新增 / 保留的接口

```c
void oledInit(void);
void oledClear(void);
void oledShowChar(uint8_t line, uint8_t column, char character);
void oledShowString(uint8_t line, uint8_t column, const char *text);
void oledShowNum(uint8_t line, uint8_t column, uint32_t number, uint8_t length);
void oledShowSignedNum(...);
void oledShowHexNum(...);
void oledShowBinNum(...);
void oledTask(void);
```

### 删除的东西

- `motor_display_task()`（并入 `oledTask()`）
- `oledReady` 状态与「每 1 s 重试 `oled_init`」的失败恢复逻辑
- `oled_refresh()` 和刷新队列（`oledPagesLeft` / `oledRefreshPending`）
- 1000 字节的显存缓冲

### 其它改动

- 函数名从下划线改成驼峰（`oled_init` → `oledInit`）：这是仓库里第 4 种命名风格
- `oledInit()` 开头加了 `HAL_Delay(100)` —— 等 OLED 上电稳定，开机多 100 ms
- 字符坐标改成 1 起始（`line` 1..4、`column` 1..16）

## 三、需要留意的新代价

### 1. 逐字节 I2C

```c
static void oledWriteData(uint8_t data)
{
    (void)HAL_I2C_Mem_Write(&hi2c1, OLED_ADDRESS, OLED_CONTROL_DATA,
                            I2C_MEMADD_SIZE_8BIT, &data, 1u, OLED_TIMEOUT_MS);
}
```

一屏 1 字符 = 2 次 `setCursor`（6 条单字节命令）+ 16 次单字节数据 = **22 次 I2C 事务**。
每次事务都带 START / 地址 / 控制字节 / 数据 / STOP，开销比 12_25 的「一页 128 字节一次传」大得多。

- **斜坡时**：每次只重画 2 个字符 → 几十次事务，估计几毫秒 —— 能跟上 20 ms 的斜坡（这就是这次改动换来的）
- **开机首次整屏**：约 34 个字符，在 `oledInit()` 里同步画完 → 可能几十毫秒
- **如果要再快**：把 `oledShowChar` 里 8 个字节合成一次 `HAL_I2C_Mem_Write(..., 8)`，
  事务数从 22 降到 2，是最划算的下一步优化

### 2. 没有失败检测

`oledReady` 删掉后，I2C 返回值都被 `(void)` 忽略。OLED 没插或地址不对时：
静默无显示；若总线卡住，每次 `HAL_I2C_Mem_Write` 最多等 10 ms 超时，20 ms 任务会被拖慢。

### 3. 字符范围不再检查

`oledShowChar()` 里 `code = character - ' '`，然后直接 `oledFont[code]`。
目前全是字面量，安全；但若传入 `\n` 或控制字符会越界读字体表，要保证调用方只传 ASCII 可见字符。

### 4. `snprintf` 仍在

`oledTask()` 用 `snprintf` 拼 `%02u` / `%-3s`，libc 约 2 KB 还在（和 12_25 一样）。

## 四、构建与验证

| 步骤 | 结果 |
| --- | --- |
| 20 个源文件（12 生成 + 8 `Core/App`），`-Wall -Wextra` | 全部通过，零警告 |
| 17 个 HAL 驱动 | 全部通过 |
| 链接 | 成功 |

EIDE 实际占用（`-Og`）：**Flash 21,952 B ≈ 21.4 KB（33.5% / 64 KB）**，
**RAM 2,744 B ≈ 2.7 KB（13.4% / 20 KB）**。

相比 12_25：

| | 变化 | 原因 |
| --- | --- | --- |
| Flash | +548 B | 字体 59→95 字符（+576 B），代码略减 |
| RAM | **−1,040 B** | 删掉了 1024 B 的显存 |

## 五、目录结构

```
KK_26_12_26_KLED/
├── Core/
│   ├── App/
│   │   ├── Inc/  app.h history.h key.h led.h light.h motor_ctrl.h oled.h oled_font.h uart.h
│   │   └── Src/  app.c history.c key.c led.c light.c motor_ctrl.c oled.c uart.c
│   ├── Src/               ← CubeMX 生成
│   └── Inc/
├── Drivers/
├── .eide/
└── KK_26_11_27_KLED.ioc
```

## 六、遗留问题（同上几版）

| 项 | 说明 |
| --- | --- |
| **Flash 写仍在 EXTI 中断里** | 按键 → `motor_setTarget` → `history_append` |
| **串口无 ACK** | SET_TARGET 无确认帧 |
| **I2C 逐字节事务多** | 见第三节第 1 点，可合并成一次 8 字节传输 |
| **无 OLED 失败检测** | 见第三节第 2 点 |
| **标定值未实测** | 光敏阈值 1500/2500、`MOTOR_RPM_FULL = 200` |
