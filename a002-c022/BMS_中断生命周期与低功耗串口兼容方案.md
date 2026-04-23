# BMS 项目中断生命周期梳理与 Sleep 低功耗改造方案

## 1. 目标与范围
- 目标1：梳理当前项目在“上电 -> 运行 -> 休眠 -> 唤醒 -> 恢复”全生命周期涉及的中断。
- 目标2：给出可落地的 Sleep 低功耗方案，并尽量不影响串口通信。
- 范围：基于当前仓库代码（STM32F030C8 + StdPeriph）。

## 2. 事实、假设与推测
### 2.1 事实（来自代码）
- MCU 为 `STM32F030C8`（`CommomBQ769x0_16series_030C8T6_C.uvprojx`）。
- 当前已实现 IRQHandler：
  - `EXTI0_1_IRQHandler`、`EXTI2_3_IRQHandler`、`EXTI4_15_IRQHandler`、`USART1_IRQHandler`、`USART2_IRQHandler`（`Code/Drivers/stm32f0xx_it.c`）。
  - `TIM17_IRQHandler`（`Code/Source/System_Init.c`）。
  - `RTC_IRQHandler`（`Code/Source/RTC.c`）。
- 休眠流程核心是“写 Flash 标记 -> `MCU_RESET()` -> 启动早期进入 STOP -> 醒后再次 `MCU_RESET()`”：
  - `SleepDeal_Continue()` 写 `FLASH_ADDR_SLEEP_FLAG` 后复位（`Code/Source/SleepDeal.c`）。
  - `IsSleepStartUp()` 按标记执行 `Sys_StopMode()`，恢复后调用 `IORecover_*()` 再复位（`Code/Source/SleepDeal.c`）。
- 串口接收中断中会增加 `RTC_ExtComCnt`（`Code/Drivers/stm32f0xx_it.c`），用于睡眠判据。 
- `UART1_WAKEUP_ENABLE` 已开启（`Code/Source/conf.h`），并配置了 `PA10 -> EXTI_Line10`（`Code/Source/SleepDeal.c`）。

### 2.2 假设
- 你希望“进入低功耗后仍可被串口唤醒，并保持主站协议稳定，不需要人工二次操作”。
- 当前主站协议可接受增加“唤醒前导帧（preamble）”或“唤醒后重发”机制。

### 2.3 推测
- 目前串口在睡眠场景的“首帧丢失/超时”风险较高，主因不是串口本身，而是睡眠链路中两次复位与唤醒沿配置。

## 3. 生命周期中断全景

| 生命周期阶段 | IRQ | 触发源 | 作用 | 代码位置 | 可作为唤醒源 |
|---|---|---|---|---|---|
| 上电/运行 | `TIM17_IRQHandler` | TIM17 Update（约 500us 基准，软件分频） | 驱动 1ms/10ms/200ms/1s 软件时基标志 | `Code/Source/System_Init.c` | 否 |
| 运行/通信 | `USART1_IRQHandler` | USART1 RXNE | SCI1 接收、故障检查、`RTC_ExtComCnt++` | `Code/Drivers/stm32f0xx_it.c` | 间接（醒后接收） |
| 运行/通信 | `USART2_IRQHandler` | USART2 RXNE | SCI2 接收、故障检查、`RTC_ExtComCnt++` | `Code/Drivers/stm32f0xx_it.c` | 间接（醒后接收） |
| 休眠唤醒 | `EXTI0_1_IRQHandler` | Line0/1（实际重点是 Line0） | 清中断并置 `b1ON_Charger_AllSeries=1` | `Code/Drivers/stm32f0xx_it.c` | 是 |
| 休眠唤醒 | `EXTI4_15_IRQHandler` | Line6/10/12/13/14 | 清中断挂起位（多路外部唤醒） | `Code/Drivers/stm32f0xx_it.c` | 是 |
| 休眠唤醒 | `EXTI2_3_IRQHandler` | Line3 | 仅清中断位 | `Code/Drivers/stm32f0xx_it.c` | 是（若配置） |
| RTC 唤醒 | `RTC_IRQHandler` | RTC Alarm A (EXTI17) | 清 ALRA 与 EXTI17，写 `WAKE_TYPE=RTC` | `Code/Source/RTC.c` | 是 |

## 4. 关键配置与触发链

### 4.1 唤醒源配置
- Base/Normal/Deep 模式会配置部分 EXTI：
  - `Line0`（PA0）、`Line6`（PB6/PC6）、`Line13`（PC13）、`Line14`（PB14，可选）、`Line10`（PA10，UART1 wakeup，可选）。
- RTC 模式会额外配置 `RTC Alarm A + EXTI17 + RTC_IRQn`。

### 4.2 睡眠状态机
- `App_SleepDeal()` 每秒节拍下驱动状态机。
- 满足条件后进入 `SLEEP_HICCUP_CONTINUE`，由 `SleepDeal_Continue()` 决策睡眠等级（NORMAL/HICCUP/DEEP）。
- 当前设计不是“立即 STOP”，而是“写 Flash 睡眠标记后复位，再在启动早期进入 STOP”。

## 5. 当前实现中对串口不友好的点

1. 两次复位破坏链路连续性
- 睡前一次复位、唤醒后再次复位，会让串口上下文、协议时序、应答窗口断裂。

2. UART1 唤醒沿配置为 Rising，和串口起始位不匹配
- 串口 start bit 是下降沿；`PA10 EXTI` 当前配置 `Rising`，更容易在字节中后段才被触发，首字节丢失概率高。

3. EXTI 仅清标志、无串口“唤醒后接收窗口”管理
- 醒后没有明确的“RX 重新同步窗口”和“首包容错策略”。

4. 中断配置与处理存在不完全对齐
- 代码中可见 `EXTI_Line5` 可能被配置（`Init_Load`），但 `EXTI4_15_IRQHandler` 未处理 Line5。
- `EXTI_Line12` 在 ISR 中被清除，但未找到对应配置来源。

## 6. 改造目标（工程化）
- 低功耗：维持/降低当前 STOP 级别功耗。
- 通信稳定：串口唤醒后主站协议可持续，不依赖人工干预。
- 架构可维护：中断源、唤醒源、状态机职责分层。

## 7. 推荐方案（可落地）

## 7.1 方案A（推荐）：在线 STOP（不通过复位桥接）+ 串口前导唤醒

### 方案核心
- 把当前“Flash 标记 + Reset + Startup 进 STOP”的链路改为“运行态直接进 STOP，醒后原地恢复”。
- 串口采用“前导唤醒字节 + 正式帧”两段式：
  - 主站先发 preamble（如 `0x55` 连发 2~4 字节或 BREAK）。
  - 从站由 `PA10 EXTI` 唤醒并完成时钟恢复。
  - 主站延时 `t_wake`（建议 3~10ms）后发送正式 Modbus 帧。

### 模块边界建议
- `power_mgr.c/.h`（新增）：
  - `PowerMgr_RequestSleep(mode)`
  - `PowerMgr_EnterStop()`
  - `PowerMgr_WakeupRecover()`
- `uart_wakeup.c/.h`（新增或并入 Sci 模块）：
  - `UartWake_PrepareStop()`
  - `UartWake_OnExti()`
  - `UartWake_ReSyncWindowStart()`
- `sleep_policy.c/.h`（可从 `SleepDeal.c` 拆分）：
  - 只保留“是否应该睡”的策略，不做硬件动作。

### 必改项（最小集合）
1. 去掉 `SleepDeal_Continue()` 中“写 Flash 后复位”的进入方式，改为直接调用 `PowerMgr_EnterStop()`。
2. `PA10 EXTI` 触发沿改为 `Falling`（或 `Rising_Falling`，优先 Falling）。
3. `EXTI4_15_IRQHandler` 对 `Line10` 置位 `uart_wakeup_pending`，主循环完成 `clock restore + USART rearm`。
4. 醒后执行：
- 时钟恢复（若使用 HSE/PLL，完整 re-lock）。
- `USARTx` 清错误标志（ORE/FE/NE/PE）并重新使能 RXNE 中断。
- 打开“首包容错窗口”（例如 20~50ms 内允许丢弃不完整帧，等待下一帧）。
5. 主站协议加 preamble + 重发机制。

### 为什么这是推荐路径
- 功耗目标能保持（仍是 STOP）。
- 串口连续性显著改善（避免复位带来的上下文断裂）。
- 改动集中在 sleep/clock/uart 边界，长期可维护。

## 7.2 方案B（兼容现架构，改动更小）
- 保留现有“复位桥接”方案，仅修复：
  - `PA10 EXTI` 改为 Falling。
  - 主站固定“唤醒包 + 正式包”。
  - 增加唤醒后 `x ms` 内忽略首包 CRC 失败并等待重发。
- 风险：仍存在两次复位导致的时序抖动，通信体验不如方案A。

## 8. 建议的实施步骤（按优先级）
1. P0：修正 `PA10 EXTI` 触发沿 + 明确主站 preamble 规范。
2. P1：新增 `PowerMgr_EnterStop/Recover`，打通“不复位直进直出 STOP”。
3. P2：将 `SleepDeal` 的“策略”和“动作”解耦，降低耦合。
4. P3：补齐中断映射一致性（Line5/Line12）并清理无效路径。

## 9. 测试策略（必须执行）

### 9.1 功耗测试
- 场景：正常运行、Sleep 前、STOP 中、唤醒后 1s。
- 指标：电流均值、峰值、恢复时间。

### 9.2 串口可靠性测试
- 用例1：空闲唤醒后首帧读寄存器。
- 用例2：连续 1000 次“睡眠->唤醒->读写寄存器”。
- 用例3：边界波特率（如 9600/19200）下的丢包率统计。
- 指标：首帧成功率、重发次数、超时率。

### 9.3 异常测试
- 唤醒过程中注入 FE/ORE/NE 错误。
- RTC 与 UART 同时触发唤醒。
- 看门狗在睡眠切换窗口的行为。

## 10. 风险与对策
- 风险1：STM32F030 对 USART STOP Wake 功能受限。
  - 对策：采用 EXTI + preamble，不依赖 WUF 特性。
- 风险2：醒后时钟恢复耗时导致首字节丢失。
  - 对策：协议层两段式发送（wake preamble + data frame）。
- 风险3：现有状态机与业务逻辑耦合高。
  - 对策：先小步改造（P0/P1），再做解耦重构（P2）。

## 11. 结论
- 当前项目中断链路可支撑低功耗与多源唤醒，但“复位桥接睡眠”对串口连续通信不友好。
- 若目标是“降低功耗且不影响串口通信”，推荐采用方案A：
  - 在线 STOP（不通过复位）；
  - `PA10` 下降沿唤醒；
  - 主站 preamble + 正式帧。
- 这是在 STM32F030 约束下，风险最低、可维护性最高、可规模化复用的路径。
