# IAP 升级链路加固记录

日期：2026-04-23

## 背景

当前在线升级链路存在 3 个直接风险：

1. 上位机最后一包按真实余数 `m` 字节发送，但 IAP 侧固定按 `1024` 字节写入，尾包会把未定义数据一并写入 Flash。
2. IAP 收到升级完成命令后，会直接把升级标志切回 APP 并复位，没有在切换前确认 APP 启动向量是否有效。
3. SCI2 收包完成分支误操作 `USART1->CR1`，会影响双串口场景下的升级稳定性。

另外，主 APP 已经把 `0x0800F000` 和 `0x0800F400` 用作参数/唤醒保留页，IAP 继续向上写入会覆盖业务数据页。

## 本次修改

本次修改集中在 `IAP_030`：

- [IAP_030/IAP_030/Include/main.h](E:/codex/hs/bms/IAP_030/IAP_030/Include/main.h)
- [IAP_030/IAP_030/Source/main.c](E:/codex/hs/bms/IAP_030/IAP_030/Source/main.c)
- [IAP_030/IAP_030/Source/Sci.c](E:/codex/hs/bms/IAP_030/IAP_030/Source/Sci.c)

具体调整如下：

1. 写入长度改为按 `u16WrRegNum` 的真实字节数执行，尾包不再固定写 `1024` 字节。
2. 新增单包写入校验：
   - 长度必须在 `1..1024` 字节之间
   - 写入起始地址必须页对齐
   - 写入范围必须落在 `0x08001C00 ~ 0x0800EFFF`
3. APP 有效区上限收紧到 `0x0800F000`，避免升级流覆盖参数页、唤醒页。
4. 新增 `IAP_IsAppImageValid()`：
   - MSP 必须落在 `0x20000000 ~ 0x20002000`
   - Reset Handler 必须是 Thumb 地址
   - Reset Handler 必须落在 APP Flash 区间内
5. 启动时只有在“升级标志为 APP 且镜像有效”时才跳转 APP，否则停留在 IAP。
6. 收到 `0xFFFF` 升级完成命令后，先校验 APP 镜像，再切换升级标志。
7. Flash 擦写接口改为返回状态，擦写失败时返回负响应，不再默默继续。
8. 修复 SCI2 接收完成时误写 `USART1->CR1` 的问题，改为操作 `USART2->CR1`。

## 兼容性说明

本次没有修改上位机协议格式：

- 升级命令仍然是 `0xFFFD / 0xFFFE / 0xFFFF`
- 功能码仍然是 `0x10`
- ACK 流程没有变化

因此，正常上位机升级流程不需要改代码。本次只是把 IAP 的实际写入行为修正为与现有协议定义一致。

## 验证结果

已使用本机 Keil MDK 对 IAP 工程进行编译验证：

- 工程：[IAP_030/IAP_030/Users/IAP_030.uvprojx](E:/codex/hs/bms/IAP_030/IAP_030/Users/IAP_030.uvprojx)
- 目标：`Target 1`
- 编译结果：`0 Error(s), 0 Warning(s)`
- 产物：
  - [IAP_030.axf](E:/codex/hs/bms/IAP_030/IAP_030/Users/Objects/IAP_030.axf)
  - [IAP_030.hex](E:/codex/hs/bms/IAP_030/IAP_030/Users/Objects/IAP_030.hex)
  - [IAP_030.bin](E:/codex/hs/bms/IAP_030/IAP_030/Users/Objects/IAP_030.bin)
- 尺寸：`Code=4896 RO-data=224 RW-data=76 ZI-data=3452`

## 后续建议

这次加固已经把最危险的升级写入风险收住，但还建议继续做 3 件事：

1. 给升级流补“镜像总长度 + CRC/Hash”校验，避免只靠向量表判断镜像有效。
2. 把 APP 工程的链接上限和保留页定义彻底统一，避免链接脚本允许代码继续长到保留页。
3. 把协议常量、Flash 分区和保留页定义抽成三端共用基线，避免 APP、IAP、上位机再次漂移。
