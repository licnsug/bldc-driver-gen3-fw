# AT32M412KBT7 串口 IAP

## Flash 分区

| 区域 | 地址 | 大小 |
|---|---|---:|
| Boot 代码 | `0x08000000-0x08003BFF` | 15 KB |
| 升级记录 | `0x08003C00-0x08003FFF` | 1 KB |
| App | `0x08004000-0x0801FFFF` | 112 KB |

Boot 只能通过 ST-Link 更新。正常固件更新只写 App 和升级记录，不会覆盖 Boot。

## 第一次安装

1. 连接 ST-Link。
2. 双击工程根目录的 `ST-Link烧录.cmd`。
3. 确认 OpenOCD 输出 `Bootloader flash completed successfully`。

此时 App 区为空，芯片会停留在串口下载模式。

## 日常串口升级

1. 连接板载 USB 串口并关闭占用该 COM 口的串口助手。
2. 双击工程根目录的 `串口烧录App.cmd`。
3. 工具自动编译 App、识别串口、发送 `@iap`、写入、校验并复位。
4. 升级完成后串口输出：

```text
[APP] AT32M412KBT7_wsdj running
```

串口参数：`115200 8N1`，硬件连接为 USART2 `PA2=TX`、`PA3=RX`。

## 命令行

```powershell
python IAP\iap.py info
python IAP\iap.py flash build\AT32M412KBT7_wsdj.bin --version 2
python IAP\iap.py verify build\AT32M412KBT7_wsdj.bin
python IAP\iap.py cancel
```

没有安装串口依赖时执行：

```powershell
python -m pip install pyserial
```

也可以双击 `安装串口依赖.cmd`。

## 协议

```text
A5 5A | CMD | SEQ(2,LE) | LEN(2,LE) | PAYLOAD | CRC16(2,LE)
```

CRC16 为 CCITT-FALSE。整包使用 CRC32/ISO-HDLC，与 Python `zlib.crc32` 一致。

命令包括 `ENTER / ERASE / DATA / VERIFY / GO / CANCEL / ACK / NAK`。

## 恢复

- 升级中断：重新运行 `串口烧录App.cmd`。
- App 无法运行：复位后 Boot 保留 500 ms 抢占窗口；工具会自动发送 ENTER 帧。
- Boot 区损坏：使用 ST-Link 重新执行 `ST-Link烧录.cmd`。
- 此版本为单 App 槽，不提供 A/B 自动回退。
