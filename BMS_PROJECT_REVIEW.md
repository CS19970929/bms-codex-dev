# BMS 项目梳理与优化建议

## 1. 项目范围

当前仓库包含 3 个互相关联的子项目：

| 子项目 | 角色 | 平台 / 技术栈 | 主要入口 |
| --- | --- | --- | --- |
| `a002-c022` | BMS MCU 主程序 | STM32F030C8、Keil MDK、STM32 StdPeriph | [`a002-c022/Code/Source/main.c`](a002-c022/Code/Source/main.c) |
| `CommomUpper_32Series` | BMS 上位机 | C# WinForms、.NET Framework 4.8、Visual Studio | [`CommomUpper_32Series/CommomUpper_32Series/Program.cs`](CommomUpper_32Series/CommomUpper_32Series/Program.cs) |
| `IAP_030` | BMS IAP / Bootloader | STM32F030C8、Keil MDK、STM32 StdPeriph | [`IAP_030/IAP_030/Source/main.c`](IAP_030/IAP_030/Source/main.c) |

三者关系不是并列孤立项目，而是一套完整 BMS 系统的三个侧面：

- `a002-c022` 负责电池管理主功能。
- `CommomUpper_32Series` 负责运行监控、参数配置、日志读取、产线/售后维护和在线升级。
- `IAP_030` 负责接收上位机下发的新固件并把控制权切换回 APP。

## 2. 系统架构

```mermaid
flowchart LR
    U["CommomUpper_32Series\nWinForms 上位机"] -->|RS485 / UART\n寄存器读写| A["a002-c022\nBMS APP"]
    U -->|0xFFFD / 0xFFFE / 0xFFFF\n在线升级指令| I["IAP_030\nBootloader"]
    A -->|采样 / 保护 / SOC / 日志| P["电池包 / 继电器 / AFE / 温感"]
    A -->|写升级标志 + 复位| I
    I -->|校验 APP 区入口后跳转| A
    A -->|参数、日志、版本信息| E["EEPROM / Flash 保留页"]
```

### 2.1 正常运行链路

1. 上电后先进入 IAP 地址空间。
2. `IAP_030` 读取升级标志页：
   - 若标志为 `FLASH_TO_APP_VALUE`，则直接跳转到 APP。
   - 若标志不是该值，则停留在 IAP，等待升级。
3. APP 启动后完成外设初始化、参数装载、AFE 唤醒，再进入主循环。
4. 上位机通过串口按寄存器区读写参数、读取运行数据和故障记录。

### 2.2 在线升级链路

1. 上位机选择 `bin` 文件。
2. 上位机向 APP 写 `0xFFFD`，请求进入升级。
3. APP 在 [`a002-c022/Code/Source/Sci_Upper.c`](a002-c022/Code/Source/Sci_Upper.c) 中设置升级标志并复位。
4. 复位后进入 IAP。
5. 上位机按 1024 字节块向 `0xFFFE` 写入 APP 镜像。
6. 上位机写 `0xFFFF` 表示升级完成。
7. IAP 把升级标志改回 APP 状态后复位，再跳转回 APP。

### 2.3 休眠与唤醒链路

APP 内部还包含较重的休眠状态机：

- 休眠策略在 [`a002-c022/Code/Source/SleepDeal.c`](a002-c022/Code/Source/SleepDeal.c)
- RTC/外部中断/串口唤醒相关逻辑分散在：
  - [`a002-c022/Code/Source/RTC.c`](a002-c022/Code/Source/RTC.c)
  - [`a002-c022/Code/Drivers/stm32f0xx_it.c`](a002-c022/Code/Drivers/stm32f0xx_it.c)
  - [`a002-c022/Code/Source/System_Init.c`](a002-c022/Code/Source/System_Init.c)

当前实现已经不只是“简单休眠”，而是和串口通信、RTC 唤醒、跨复位状态保存耦合在一起。

## 3. 子项目梳理

## 3.1 `a002-c022`：BMS MCU 主程序

### 角色

这是整个系统的核心控制程序，负责：

- AFE 采样与数据换算
- 保护判断与故障记录
- SOC 估算
- 均衡、充放电控制、继电器 / MOS 控制
- EEPROM 参数持久化
- 休眠 / 唤醒
- 与上位机、外部客户端通信
- 升级切换控制

### 主要模块

- 启动与调度：
  - [`a002-c022/Code/Source/main.c`](a002-c022/Code/Source/main.c)
  - [`a002-c022/Code/Source/System_Init.c`](a002-c022/Code/Source/System_Init.c)
- 采样与数据处理：
  - [`a002-c022/Code/Source/I2C_AFE1.c`](a002-c022/Code/Source/I2C_AFE1.c)
  - [`a002-c022/Code/Source/DataDeal.c`](a002-c022/Code/Source/DataDeal.c)
- 保护与监控：
  - [`a002-c022/Code/Source/Fault.c`](a002-c022/Code/Source/Fault.c)
  - [`a002-c022/Code/Source/System_Monitor.c`](a002-c022/Code/Source/System_Monitor.c)
- 通信：
  - [`a002-c022/Code/Source/Sci_Upper.c`](a002-c022/Code/Source/Sci_Upper.c)
  - [`a002-c022/Code/Source/Uart_Client.c`](a002-c022/Code/Source/Uart_Client.c)
- 存储：
  - [`a002-c022/Code/Source/EEPROM.c`](a002-c022/Code/Source/EEPROM.c)
  - [`a002-c022/Code/Source/Flash.c`](a002-c022/Code/Source/Flash.c)
- 功能子模块：
  - [`a002-c022/Code/Source/SOC.c`](a002-c022/Code/Source/SOC.c)
  - [`a002-c022/Code/Source/Cell_balance.c`](a002-c022/Code/Source/Cell_balance.c)
  - [`a002-c022/Code/Source/LogRecord.c`](a002-c022/Code/Source/LogRecord.c)
  - [`a002-c022/Code/Source/ProductionID.c`](a002-c022/Code/Source/ProductionID.c)

### 现状判断

- 架构上属于“中断做输入、主循环做分发”的传统单片机工程。
- 业务覆盖很全，但历史包袱重，宏开关和模块间耦合明显。
- 当前最现实的风险不是功能不够，而是维护成本、RAM 余量和协议一致性。

## 3.2 `CommomUpper_32Series`：BMS 上位机

### 角色

这是一个单体 WinForms 工具，承担：

- 运行监控
- 参数读写
- 校准
- 故障 / 事件日志读取
- 多机管理
- 蓝牙 / WiFi 模块配置
- 批量导入导出
- 在线升级

### 主要模块

- 主程序入口：
  - [`CommomUpper_32Series/CommomUpper_32Series/Program.cs`](CommomUpper_32Series/CommomUpper_32Series/Program.cs)
- 主界面与大部分业务逻辑：
  - [`CommomUpper_32Series/CommomUpper_32Series/Form1.cs`](CommomUpper_32Series/CommomUpper_32Series/Form1.cs)
  - [`CommomUpper_32Series/CommomUpper_32Series/Form1.Designer.cs`](CommomUpper_32Series/CommomUpper_32Series/Form1.Designer.cs)
- 协议处理：
  - [`CommomUpper_32Series/CommomUpper_32Series/SerialPort.cs`](CommomUpper_32Series/CommomUpper_32Series/SerialPort.cs)
- 校验与辅助：
  - [`CommomUpper_32Series/CommomUpper_32Series/Verify.cs`](CommomUpper_32Series/CommomUpper_32Series/Verify.cs)
  - [`CommomUpper_32Series/CommomUpper_32Series/BatchProcess.cs`](CommomUpper_32Series/CommomUpper_32Series/BatchProcess.cs)
  - [`CommomUpper_32Series/CommomUpper_32Series/BlueTooth_Wifi.cs`](CommomUpper_32Series/CommomUpper_32Series/BlueTooth_Wifi.cs)

### 现状判断

- 它不是简单“调参界面”，而是已经承担了产线、售后、升级、配置等多种职责。
- 典型问题是单体过大，`Form1.cs` 和 `SerialPort.cs` 都已经达到 God File 级别。
- 工具功能完整，但架构上已不适合继续用复制粘贴的方式扩展。

## 3.3 `IAP_030`：Bootloader / IAP

### 角色

这是 APP 升级入口，职责很聚焦：

- 读取升级标志
- 决定停留在 IAP 还是跳转到 APP
- 接收上位机下发的升级数据块
- 擦写 APP 区
- 完成升级后切回 APP

### 主要模块

- 启动与跳转：
  - [`IAP_030/IAP_030/Source/main.c`](IAP_030/IAP_030/Source/main.c)
- 升级协议：
  - [`IAP_030/IAP_030/Source/Sci.c`](IAP_030/IAP_030/Source/Sci.c)
  - [`IAP_030/IAP_030/Include/SCI.h`](IAP_030/IAP_030/Include/SCI.h)
- 分区定义：
  - [`IAP_030/IAP_030/Include/main.h`](IAP_030/IAP_030/Include/main.h)

### 现状判断

- 工程规模不大，功能边界清楚。
- 当前最主要问题不在“能不能升级”，而在“升级成功的完整性保障不足”。
- 它已经具备现场使用能力，但还没有达到强健 Bootloader 的标准。

## 4. 构建方式与环境

| 子项目 | 构建工具 | 产物 | 备注 |
| --- | --- | --- | --- |
| `a002-c022` | Keil MDK / ARMCC5 | `axf/bin/hex` | 依赖本地 Keil 环境 |
| `IAP_030` | Keil MDK / ARMCC5 | `axf/bin/hex` | `AfterMake` 调用 `fromelf.exe` |
| `CommomUpper_32Series` | Visual Studio / MSBuild | `exe` | .NET Framework 4.8 |

当前仓库状态说明：

- 固件工程主要依赖本地 IDE 环境，没有自动化构建脚本。
- 上位机依赖 .NET Framework 4.8 和 Office Interop。
- 已用根级 [`.gitignore`](.gitignore) 排除了 `bin/obj/Objects/Listings/DebugConfig/*.map/JLinkLog` 等产物。

## 5. 当前问题汇总

## 5.1 系统级问题

### 1. 协议常量分散，三端一致性缺少约束

升级指令、寄存器映射、分区地址分别散落在：

- APP：[`a002-c022/Code/Source/Sci_Upper.c`](a002-c022/Code/Source/Sci_Upper.c)
- IAP：[`IAP_030/IAP_030/Source/Sci.c`](IAP_030/IAP_030/Source/Sci.c)
- 上位机：[`CommomUpper_32Series/CommomUpper_32Series/SerialPort.cs`](CommomUpper_32Series/CommomUpper_32Series/SerialPort.cs)

当前主要靠“人工同步”，没有统一协议源文件或文档约束。

### 2. 自动化构建与测试缺失

- 没有 CI
- 没有可复现的一键构建入口
- 没有关键链路测试
- 关键行为只能靠现场联调回归

### 3. 历史包袱重

表现包括：

- 命名不统一，例如 `Commom`、`Upgrate`
- 旧文件、旧分支痕迹、`todo.c`、`old *.h`
- 注释和编码存在乱码
- 工程结构长期在原地堆叠

## 5.2 `a002-c022` 的核心风险

### 1. RAM 余量偏紧

主程序当前 RAM 空间较紧，继续增加全局变量、协议缓冲或日志能力都有溢出风险。

### 2. 主循环职责过重

主循环同时承担：

- 通信
- 采样
- 保护
- 存储
- 日志
- 休眠
- 升级检测

这会让任何一个模块的延时都影响整体实时性。

### 3. Flash / EEPROM 操作策略偏脆

- 一些写接口仍然是“先擦整页，再写少量数据”的思路。
- 参数、升级标志、睡眠标志混合依赖 Flash 保留页和 EEPROM，维护难度较高。

## 5.3 `CommomUpper_32Series` 的核心风险

### 1. 单体 WinForms 过大

- `Form1.cs` 超大
- `SerialPort.cs` 超大
- UI、协议、状态机、业务规则强耦合

### 2. 线程模型不安全

项目直接关闭了 `CheckForIllegalCrossThreadCalls`，等于绕过了线程问题，而不是解决它。

### 3. 升级与参数逻辑缺少可测试边界

在线升级、寄存器读写、日志解析、批量导入导出都在 UI 事件和大文件里耦合，后续改动容易引入回归。

## 5.4 `IAP_030` 的核心风险

### 1. 镜像完整性校验不足

当前只有分帧 CRC，没有镜像级：

- 总长度校验
- CRC32 / 校验和
- 入口合法性校验
- 升级中断恢复策略

### 2. 写入边界保护不足

升级块处理仍有硬编码 1024 字节写入路径，尾块和越界保护不够稳。

### 3. APP / IAP 协议存在漂移风险

虽然两边当前常量基本一致，但没有机制保证以后继续一致。

## 6. 优化建议

## 6.1 P0：优先处理，直接降低系统风险

### 1. 建立统一协议文档和公共定义表

建议至少整理出一份统一表，覆盖：

- 寄存器分区
- 升级命令字
- Flash 分区
- 版本 / SN 地址
- 错误码

即使短期内不抽成真正共享代码，也要先有单一真相文档。

### 2. 强化 IAP 完整性校验

IAP 至少补齐：

- APP 区地址上界检查
- 实际包长写入
- 总长度校验
- 镜像 CRC32
- 栈顶和 Reset Vector 合法性检查

### 3. 做一次 MCU 主程序 RAM / 全局对象体检

建议单独输出：

- 大数组清单
- 可裁剪缓冲区清单
- 高风险全局变量清单
- 栈 / 堆风险说明

### 4. 明确构建环境和版本

建议补一份最小构建说明：

- Keil 版本
- ARMCC 版本
- VS / .NET 版本
- 输出产物路径
- 烧录方式

## 6.2 P1：提升可维护性

### 1. 拆分上位机协议层

优先从上位机拆出：

- `FrameCodec`
- `RegisterMap`
- `BmsClient`
- `IapUpgradeSession`

让 `Form1` 只保留 UI 编排。

### 2. 重构 APP 通信层

建议把：

- 串口收发
- 帧状态机
- 寄存器路由
- 参数读写

从 `Sci_Upper.c` 里切出更清晰的边界。

### 3. 把休眠策略和硬件动作拆开

`SleepDeal.c` 当前同时承担：

- 什么时候睡
- 睡成什么模式
- 怎么配置唤醒
- 睡前做什么动作
- 醒后做什么恢复

建议拆成“策略层”和“电源控制层”。

## 6.3 P2：中长期改善

### 1. 建立最小自动化验证

可先从最值钱的测试开始：

- CRC / 帧编解码
- 寄存器映射
- IAP 分包
- 参数边界校验
- 关键升级时序验证

### 2. 替换 Office Interop

上位机的批量导入导出建议逐步切换到纯托管库或 CSV 方案，降低部署要求。

### 3. 清理历史遗留命名和乱码

建议分批处理：

- 新文档统一 UTF-8
- 逐步修正文档和注释乱码
- 新增代码不再引入旧命名模式

## 7. 推荐后续动作

如果按投入产出比排序，建议下一步这样做：

1. 先补协议 / 分区 / 升级时序总文档。
2. 再补 IAP 安全性加固。
3. 同时做 `a002-c022` 的 RAM 盘点和 `CommomUpper_32Series` 的协议层拆分设计。
4. 最后再做更大范围的代码重构和自动化构建。

## 8. 总体结论

这个仓库不是“三个散项目”，而是一套完整 BMS 系统：

- `a002-c022` 功能完整，但偏重、耦合高。
- `CommomUpper_32Series` 功能非常全，但已经明显超出单体 WinForms 的舒适维护范围。
- `IAP_030` 边界清楚，但距离稳健 Bootloader 还有完整性和边界保护上的差距。

从工程现实看，当前最值得做的不是全面推翻，而是先补“统一定义、升级安全、构建说明、关键链路测试”，在此基础上再逐步拆模块。
