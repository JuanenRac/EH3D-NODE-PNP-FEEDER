# EH3D-NODE-PNP-FEEDER: 接线与烧录指南

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · **中文** · [Português](WIRING_AND_FLASHING_por.md)

[用户手册](USER_MANUAL_zho.md)

> **这里描述的内容从未在任何电路板、模组或机器上试过。** 所有信息都来自源代码、其配置和已发布的文件。请用你的电路板原理图和万用表核对每个引脚，取下刀具，并把手放在电源总开关旁。以上任何内容都不是安全系统。

*本译文未经母语者审校，以英文页面为准。*

贴片机带式供料器节点的逻辑。

## 1. 所需物品

- 一台装有 C++17 编译器和 CMake 3.16 或更高版本的电脑。无需硬件。

## 2. 电路板与供电

**本节点的固件包含面板、网络、USB 配置 Wi-Fi、签名更新和机器部分（[FIRMWARE.md](FIRMWARE.md)）。机器部分在开启之前保持关闭，只驱动指定的引脚，从未在电路板上运行。** 电路板为建议方案（ESP32-S3-WROOM-1 N16R8，或带网线的 Waveshare ESP32-S3-ETH）；驱动器、电机、传感器和电源尚未选定。

## 3. 接线：输入与输出

以下是硬件的初步构想（[HARDWARE.md](HARDWARE.md)），并非接线图：

| `bus` | 说明 |
|---|---|
| rs485 | 一对双绞线，半双工，带 DE/RE 的收发器，两端终端电阻 |
| can | 一对双绞线，收发器，两端终端电阻 |
| i2c | 带上拉的时钟和数据线，短距离 |

最多 32 个供料器。使用 `auto_address` 时还需一根逐个串接的线，其引脚和电平尚未确定。

**引脚为建议方案，未在任何电路板上验证。** 不使用摄像头和 SD 卡时，这些引脚在两种板型上都空闲。出厂时固件不配置其中任何引脚：每个引脚都是机器部分的一项设置。

| 信号 | GPIO |
|---|---|
| RS-485 TX / RX / DE-RE | 17 / 18 / 16 |
| CAN TX / RX | 15 / 21 |
| I2C SDA / SCL | 1 / 2 |
| 编址线（`auto_address`） | 47 |
| 停止按钮（`stop_pin`） | 38 |

**供料器（`role = feeder`）的建议引脚，未在任何电路板上验证。** 机器部分驱动任何东西之前必须全部指定；步进电机必须接堵转信号线（`pin_motor_diag`）。

| 信号 | GPIO |
|---|---|
| 步进 (`pin_step`) | 5 |
| 方向 (`pin_dir`) | 6 |
| 驱动器使能 (`pin_motor_enable`) | 7 |
| 驱动器堵转信号线 (`pin_motor_diag`) | 8 |
| 到驱动器的串口线（可选） (`pin_uart_tx`) | 39 |
| 张力传感器（GPIO 1 到 10） (`pin_tension`) | 4 |
| 料带传感器 (`pin_tape`) | 40 |
| 料穴传感器 (`pin_pocket`) | 41 |
| 盖带传感器 (`pin_film`) | 42 |
| 识别 LED（可选） (`pin_led`) | — |
| 编址输入 / 输出（`auto_address`） (`pin_chain_in` / `pin_chain_out`) | — |
| 舵机信号（代替步进电机） (`pin_servo`) | = `pin_step` |

## 4. 物理急停

- **可选停止按钮，默认关闭。** `stop_input = nc` 和 `stop_pin = <GPIO>`（出厂为 `off` 和 `-1`）。在该引脚与 GND 之间接常闭（NC）触点，引脚需要上拉（3.3 V）。回路闭合时节点工作；按下按钮、断线或插头脱落时节点停止。
- 触发后立即向所有供料器发送停止，停发心跳（供料器随后保持安全状态），拒绝一切运动，并保持锁定。松开按钮不会复位：让回路保持闭合 `stop_release_ms`（50），再带令牌发送 `POST /api/feeder/ack`。
- `stop_input = nc` 但未指定引脚时，节点保持停止。**从未在电路板上试过**；固件只在机器部分开启时读取该引脚；只在模拟器中运行过。台架测试见 [HARDWARE.md](HARDWARE.md) 的 F-18。
- 在真实机器上，硬件急停必须自行切断电机、泵和驱动器。

## 5. 烧录固件

本仓库 0.0.9 起的版本提供固件镜像。**均为实验性质：从未在实际电路板上试过。**从最新版本把 `eh3d-node-pnp-feeder-<version>-s3-eth-complete.bin` 和 `eh3d-node-pnp-feeder-<version>-s3-eth-complete.bin.sha256` 下载到同一文件夹（Wi-Fi 板用 `s3-wifi`）。

在 PowerShell 中校验下载。两个值必须一致，否则不要使用该文件。

```powershell
(Get-FileHash .\eh3d-node-pnp-feeder-*-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-feeder-*-s3-eth-complete.bin.sha256
```

用 USB 数据线连接电路板，把镜像写到地址 `0x0`（`COM5` 为示例）。这会**覆盖已保存的设置和用户**。`-app.bin` 文件仅用于节点运行后在面板中更新固件。

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 (Get-Item .\eh3d-node-pnp-feeder-*-s3-eth-complete.bin).FullName
```

### 没有电路板标记的镜像，以及用数据线恢复

面板更新会拒绝所有未标明电路板的镜像（`wrong_firmware`）。各版本提供的镜像带有标记；在标记能保留在镜像中之前从源码编译的镜像没有标记，会被拒绝，请使用某个版本的镜像或编译当前源码。运行旧编译版本的节点可以照常更新。

要用数据线把任意镜像写入节点（旧镜像，或恢复无法通过网络更新的节点），请连接 USB 线，并在该源码上运行以下命令（Wi-Fi 板用 `s3-wifi`；`COM5` 为示例）。数据线方式不检查标记。尚未在实际电路板上试过。

```powershell
idf.py -p COM5 -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.board.s3-eth" flash
```

## 6. 首次启动

下载该版本的源代码（其页面上的“Source code (zip)”链接），解压后在其文件夹中编译，并对照模拟器运行逻辑：

```powershell
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

## 7. 如何检查

`ctest` 应报告全部测试通过。这只验证电脑上的逻辑，与硬件无关。有硬件后的台架测试见 [HARDWARE.md](HARDWARE.md)。

## 8. 尚不清楚的内容

- 电路板、所有引脚、电压、接插件和电源。
- 电机、传感器和驱动器，以及依赖它们的所有数值。
