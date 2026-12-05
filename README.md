# 无刷电机驱动 · 第三代固件 / BLDC Driver Gen 3 — Firmware

> **AT32M412KBT7** 三相无刷电机驱动固件（**开发中 / WIP**）
>
> 配套硬件工程：[licnsug/bldc-driver-gen3](https://github.com/licnsug/bldc-driver-gen3)

---

## 相关仓库 / Related Repositories

| 仓库 / Repository | 内容 / Content |
|---|---|
| [**bldc-driver-gen3**](https://github.com/licnsug/bldc-driver-gen3) | **硬件**：原理图、PCB、3D 模型 / **Hardware**: schematic, PCB, 3D model |
| **本仓库 / This repo** | 固件：AT32M412KBT7 驱动程序（开发中）/ Firmware: AT32M412 driver code (WIP) |

---

## 项目状态

🚧 **开发进行中**，每天提交一点进展。接口和目录结构可能调整。

## 硬件平台

| 项目 | 型号 |
|---|---|
| 主控 | AT32M412KBT7（Cortex-M4F，180 MHz，LQFP-32） |
| 栅极驱动 | DRV8300DPWR-JSM |
| 功率级 | WSD70N06GDN33 × 6（60 V N-MOS） |
| 电流采样 | RSA240AXQ × 2 + 20 mΩ 分流 |
| 编码器 | KTH7823（SPI 磁编码器） |
| 通信 | CAN（SIT1051）、USB 串口（CH340E） |
| 输入 | 12–27 V |

## 目录结构

```
AT32M412KBT7_wsdj/
├── project/
│   ├── src/           # 应用代码（main.c、中断、时钟/外设配置）
│   ├── inc/           # 头文件
│   └── Hardware/      # 板级驱动
├── libraries/         # AT32 外设库（CMSIS + drivers）
├── IAP/               # 串口在应用升级（boot + App 跳转 + CRC32）
├── cmake/             # 构建脚本
├── tools/openocd/     # OpenOCD 烧录工具
├── CMakeLists.txt     # 顶层构建
└── *.ld               # 链接脚本（FLASH / APP / BOOT）
```

## 构建

依赖：**CMake ≥ 3.20**、**arm-none-eabi-gcc**、**Ninja**（或 Make）。

```bash
cmake --preset Debug
cmake --build --preset Debug
```

产物在 `build/Debug/`。

## 烧录

| 方式 | 命令 |
|---|---|
| ST-Link（SWD） | `ST-Link烧录.cmd` |
| 串口 IAP | `串口烧录App.cmd` |
| VS Code 任务 | `.vscode/tasks.json` 里已配置 |

## 已实现

- [x] 工程骨架（CMake 多配置、链接脚本、启动文件）
- [x] 时钟 / GPIO / 串口初始化（WorkBench 生成）
- [x] 串口 IAP 升级框架（boot + App 分区 + CRC 校验）
- [ ] FOC 控制（进行中）
- [ ] 编码器读取
- [ ] CAN 通信
- [ ] 电流采样校准

## 开发计划

1. 三相 PWM 输出与死区配置
2. ADC 注入通道电流采样
3. 编码器 SPI 读取与角度解算
4. FOC 电流环 / 速度环 / 位置环
5. CAN 上位机通信

## 许可证

MIT License

---

*本项目为个人学习与开源实践，硬件参考 [bldc-driver-gen3](https://github.com/licnsug/bldc-driver-gen3)。*
