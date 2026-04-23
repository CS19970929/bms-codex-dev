# BMS 协议与 IAP 升级约定

## 1. 文档目的

这份文档把当前仓库中分散在 APP、IAP 和上位机里的关键约定收敛到一起，重点覆盖：

- Flash 分区与关键保留页
- 串口 / RS485 协议基础约定
- 常用寄存器区划分
- 在线升级命令字与时序
- 当前实现中的风险点

它不是“所有寄存器的完整手册”，而是当前联调、维护和重构最需要统一的一层定义。

## 2. 代码来源

本文主要从以下文件提取：

- APP：
  - [`a002-c022/Code/Include/Flash.h`](a002-c022/Code/Include/Flash.h)
  - [`a002-c022/Code/Include/main.h`](a002-c022/Code/Include/main.h)
  - [`a002-c022/Code/Include/Sci_Upper.h`](a002-c022/Code/Include/Sci_Upper.h)
  - [`a002-c022/Code/Source/Sci_Upper.c`](a002-c022/Code/Source/Sci_Upper.c)
- IAP：
  - [`IAP_030/IAP_030/Include/main.h`](IAP_030/IAP_030/Include/main.h)
  - [`IAP_030/IAP_030/Include/SCI.h`](IAP_030/IAP_030/Include/SCI.h)
  - [`IAP_030/IAP_030/Source/main.c`](IAP_030/IAP_030/Source/main.c)
  - [`IAP_030/IAP_030/Source/Sci.c`](IAP_030/IAP_030/Source/Sci.c)
- 上位机：
  - [`CommomUpper_32Series/CommomUpper_32Series/Form1.cs`](CommomUpper_32Series/CommomUpper_32Series/Form1.cs)
  - [`CommomUpper_32Series/CommomUpper_32Series/SerialPort.cs`](CommomUpper_32Series/CommomUpper_32Series/SerialPort.cs)

## 3. Flash 分区约定

## 3.1 固件分区

当前 APP 和 IAP 使用的是同一套 STM32F030C8 Flash 划分：

| 区域 | 地址 | 大小 | 说明 |
| --- | --- | --- | --- |
| IAP 起始 | `0x08000000` | 约 7KB | Bootloader 区 |
| APP 起始 | `0x08001C00` | 约 55KB | 主程序区 |
| 参数版本页 | `0x0800F000` | 1KB | APP 使用 |
| 唤醒方式页 | `0x0800F400` | 1KB | APP 使用 |
| 升级标志页 | `0x0800F800` | 1KB | APP / IAP 共用 |
| 休眠标志页 | `0x0800FC00` | 1KB | APP / IAP 共用 |

### 关键常量

| 常量 | 值 | 含义 |
| --- | --- | --- |
| `FLASH_TO_IAP_VALUE` | `0x00AB` | 下次复位停留在 IAP |
| `FLASH_TO_APP_VALUE` | `0xFFFF` | 下次复位跳转 APP |
| `APPLICATION_ADDRESS` | `0x08001C00` | APP 向量表起始地址 |

### 来源

- APP：[`a002-c022/Code/Include/Flash.h`](a002-c022/Code/Include/Flash.h)
- APP：[`a002-c022/Code/Include/main.h`](a002-c022/Code/Include/main.h)
- IAP：[`IAP_030/IAP_030/Include/main.h`](IAP_030/IAP_030/Include/main.h)

## 3.2 启动决策

IAP 启动流程当前是：

1. 读取 `FLASH_ADDR_UPDATE_FLAG`
2. 如果值等于 `FLASH_TO_APP_VALUE`，且 APP 启动向量有效，则跳转到 APP
3. 如果升级标志为 APP 但镜像无效，则停留在 IAP
4. 其他情况停留在 IAP，等待升级数据

APP 侧在启动时又会把应用向量表按 `APPLICATION_ADDRESS` 做重映射。

## 4. 串口 / RS485 基础约定

## 4.1 设备地址与功能码

当前三端共识如下：

| 项 | 值 | 说明 |
| --- | --- | --- |
| 从站地址 | `0x01` | 默认设备地址 |
| 广播地址 | `0x00` | 广播 |
| 读寄存器 | `0x03` | `RS485_CMD_READ_REGS` |
| 写单寄存器 | `0x06` | `RS485_CMD_WRITE_REG` |
| 写多寄存器 | `0x10` | `RS485_CMD_WRITE_REGS` |

IAP 和 APP 都使用 Modbus/RS485 风格帧结构，校验为 CRC16。

## 4.2 IAP 中定义的错误码

IAP 当前定义了如下负响应错误码：

| 错误码 | 含义 |
| --- | --- |
| `0x01` | 地址不合法 |
| `0x02` | CRC 错误 |
| `0x03` | 参数不合法 |
| `0x04` | 当前状态下命令无效 |
| `0x05` | 只读拒写 |
| `0x06` | 只写拒读 |
| `0x07` | 无权限 |
| `0x08` | 未知错误 |

来源：[`IAP_030/IAP_030/Include/SCI.h`](IAP_030/IAP_030/Include/SCI.h)

## 5. 寄存器区划分

## 5.1 可读写区

APP 当前在 [`a002-c022/Code/Include/Sci_Upper.h`](a002-c022/Code/Include/Sci_Upper.h) 中定义了主要可读写块：

| 地址区 | 说明 |
| --- | --- |
| `0x1000` 起 | 复位、清记录、一次性动作类命令 |
| `0x1100` 起 | 开关机、系统功能启停 |
| `0x2000` 起 | 校准参数 |
| `0x2100` 起 | 保护参数 |
| `0x2200` 起 | 系统 / 其他参数 |
| `0x2300` 起 | 扩展参数 / CAN / 设备地址 |
| `0x2340` | 设备地址 |
| `0x2400` | AFE 参数区，上位机有对应解析入口 |

说明：

- `0x2340` 在上位机中明确被当作设备地址寄存器使用。
- `0x2400` 在上位机中作为 AFE 参数读取入口存在。

## 5.2 只读区

| 地址区 | 说明 |
| --- | --- |
| `0xC000` | LCD / 一次性只读区 |
| `0xC001` | RTC / 只读信息 |
| `0xC002` | SN / 版本读取 |
| `0xC008` | 事件记录读取 |
| `0xD000` | 运行信息块 1 |
| `0xD100` | 运行信息块 2 |
| `0xD200` | 保留只读块 |

### 上位机当前轮询分段

上位机 `timer1_Tick` 当前把运行数据拆成如下轮询：

| 起始地址 | 字数 |
| --- | --- |
| `0xD000` | 38 |
| `0xD026` | 25 |
| `0xD100` | 21 |
| `0xD115` | 12 |
| `0xD200` | 1 |

这与 APP 中“`0xD000` / `0xD100` / `0xD200` 大区”的设计配合使用，本质上是为了把大块只读区拆开分时读取。

## 5.3 SN / 版本写入区

APP 还定义了以下写入地址：

| 地址 | 说明 |
| --- | --- |
| `0xFFF0` | 序列号 |
| `0xFFF1` | 硬件版本 |
| `0xFFF2` | 软件版本 |

## 6. 在线升级命令

升级使用三条核心命令：

| 地址 | 名称 | 说明 |
| --- | --- | --- |
| `0xFFFD` | `FLASH_CONNECT` | 连接检测 / 请求进入升级 |
| `0xFFFE` | `FLASH_UPGRATE` | 固件数据块写入 |
| `0xFFFF` | `FLASH_COMPLETE` | 升级结束 |

来源：

- APP：[`a002-c022/Code/Include/Sci_Upper.h`](a002-c022/Code/Include/Sci_Upper.h)
- IAP：[`IAP_030/IAP_030/Include/SCI.h`](IAP_030/IAP_030/Include/SCI.h)
- 上位机：[`CommomUpper_32Series/CommomUpper_32Series/Form1.cs`](CommomUpper_32Series/CommomUpper_32Series/Form1.cs)

## 7. 升级时序

## 7.1 现有实现时序

```mermaid
sequenceDiagram
    participant U as 上位机
    participant A as APP(a002-c022)
    participant I as IAP(IAP_030)

    U->>A: 0x10 写 0xFFFD，寄存器数=1
    A->>A: 写 FLASH_ADDR_UPDATE_FLAG = 0x00AB
    A->>A: 置位升级复位流程
    A-->>I: 软件复位后进入 IAP

    loop 每个固件块
        U->>I: 0x10 写 0xFFFE + 数据块
        I->>I: 擦除 APP 对应页
        I->>I: 写入 APP 区
        I-->>U: 返回应答
    end

    U->>I: 0x10 写 0xFFFF，寄存器数=1
    I->>I: 写 FLASH_ADDR_UPDATE_FLAG = 0xFFFF
    I->>I: 置位升级完成
    I-->>A: 软件复位并跳转 APP
```

## 7.2 三端行为拆解

### APP 侧

APP 当前对 `0xFFFD` 的处理逻辑是：

1. 校验写寄存器数量是否为 1
2. 把升级标志页写成 `FLASH_TO_IAP_VALUE`
3. 置位 `u8FlashUpdateE2PROM`
4. 后续由 `App_FlashUpdateDet()` 触发复位

### IAP 侧

IAP 当前对升级命令的处理逻辑是：

- `0xFFFD`：连接检测，不写数据
- `0xFFFE`：
  - 按 `u8FlashReceiveCnt` 擦除 APP 对应页
  - 从帧缓冲 `u16Buffer[7]` 起取升级数据
  - 实际写入长度按 `u16WrRegNum` 的真实字节数执行
  - 写入范围受限于 APP 区和保留页边界，不能覆盖 `0x0800F000` 之后的保留页
  - 成功后页计数递增
- `0xFFFF`：
  - 先校验 APP 启动向量是否有效
  - 校验通过后再把升级标志改回 `FLASH_TO_APP_VALUE`
  - 置位升级完成标志，稍后复位

### 上位机侧

上位机当前升级流程是：

1. `FlashUpgrateConnect()` 发送 `0xFFFD`
2. `FlashUpgrate()` 发送 `0xFFFE`
   - 中间块默认 1024 字节
   - 最后一块可能按剩余长度发送
3. `FlashUpgrateComplete()` 发送 `0xFFFF`

## 8. 当前实现中的关键风险

## 8.1 三端约定虽然一致，但没有共享源

现在这些常量在三端各自定义：

- APP 一份
- IAP 一份
- 上位机一份

任何一边改地址或命令字，都有同步遗漏风险。

## 8.2 尾块变长问题已修复，后续仍建议补镜像级校验

截至 2026-04-23，这个问题已经在 IAP 侧修复：

- 上位机最后一包支持发送剩余长度
- IAP 现在按 `u16WrRegNum` 的真实字节数写入尾块

当前剩余风险主要变成：

- 尚未引入整包镜像长度校验
- 尚未引入整包 CRC / Hash 校验
- 仍然主要依赖启动向量判断镜像是否可跳转

## 8.3 IAP 没有镜像级校验

当前仅有分帧 CRC，没有：

- 整包长度校验
- 镜像 CRC32
- 版本信息校验
- 向量表合法性完整校验

这会让“帧没错但镜像整体有问题”的情况缺少保护。

## 8.4 APP / IAP 共用标志页，但状态语义仍偏粗

当前升级只靠 `0x00AB / 0xFFFF` 两种值切换，缺少更细的状态，例如：

- 升级中
- 升级完成待确认
- 升级失败
- 回滚请求

## 9. 推荐维护规则

为了避免后续继续漂移，建议把这份文档当作协议基线，并执行以下规则：

1. 修改寄存器、升级命令或分区时，必须同时修改 APP、IAP、上位机和本文档。
2. 新增协议常量时，优先放入独立“协议定义表”，不要继续散落在业务文件里。
3. 升级相关改动必须同时检查：
   - 上位机尾块发送逻辑
   - IAP 写入长度逻辑
   - APP 进入 IAP 的标志切换逻辑
4. 任何变更分区地址的修改，都必须同步检查：
   - `APPLICATION_ADDRESS`
   - IAP 跳转逻辑
   - APP 向量表重映射逻辑
   - Flash 保留页是否冲突

## 10. 后续建议

如果继续往下做，优先级建议如下：

1. 先把升级协议和分区常量抽成统一头文件 / 统一文档源。
2. 再修 IAP 尾块写入和镜像完整性校验。
3. 最后再做更大规模的协议层重构。
