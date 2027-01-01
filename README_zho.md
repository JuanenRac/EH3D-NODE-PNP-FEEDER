<!-- =============================================================================
EH3D-NODE-PNP-FEEDER
Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
GPL-3.0-or-later - see LICENSE
============================================================================= -->

<p align="center">
  <img src="images/EH3D_BANNER.svg" alt="EH3D-NODE-PNP-FEEDER banner" width="100%">
</p>

# 🛠️ EH3D-NODE-PNP-FEEDER

<p align="center"><a href="README.md">🇺🇸 English</a> | <a href="README_spa.md">🇪🇸 Español</a> | <a href="README_fra.md">🇫🇷 Français</a> | <a href="README_ita.md">🇮🇹 Italiano</a> | <a href="README_deu.md">🇩🇪 Deutsch</a> | 🇨🇳 <b>中文</b> | <a href="README_jpn.md">🇯🇵 日本語</a> | <a href="README_por.md">🇵🇹 Português</a></p>

### EH3D 贴片机的料带供料器节点：进给、计数、卡带和张力检查，已编写并用模拟器测试

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-blue.svg" alt="GPL 3.0 or later">
  <img src="https://img.shields.io/badge/Stack-C%2B%2B17%20%2B%20Python-blue.svg" alt="C++17 and Python">
  <img src="https://img.shields.io/badge/Languages-8-00E5FF.svg" alt="Languages">
  <img src="https://img.shields.io/badge/Tests-242-2EA043.svg" alt="Tests">
  <img src="https://img.shields.io/badge/Version-0.1.0-0f6cbd.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-scaffolding-FFB020.svg" alt="Maturity">
</p>

---

**诚实性核对 - 今天真正能运行的内容：** 这是一个可在模拟中运行的节点：逻辑真实且经过测试，面板固件可以编译，但从未在电路板上运行，也没有硬件。节点的规则在计算机上对模拟器运行（242 个测试通过），但这里的内容从未烧录，也从未连接到电机、料带传感器或供料器总线。

---

> **安全（safety）与信息安全现状：** 该节点不是安全系统。它的联锁和安全状态只是机器及其控制器的急停、限位和联锁之后的第二道防线，绝不取代它们。

## 📋 速览

| | |
|---|---|
| 版本 | `0.1.0` |
| 成熟度 | 脚手架 |
| 测试 | 242 |
| 技术栈 | C++17 (host tests), Python 3.10+ |
| 真实硬件 | 尚未在硬件上运行 |

**跳转到：** [概述](#-概述) · [架构](#-架构) · [快速开始](#-快速开始) · [测试](#-测试) · [仓库结构](#-仓库结构) · [相关项目](#-相关项目)

## 🚦 项目状态

每一行是本仓库的一个部分，灯号表示它今天做到了哪一步。内容依据仓库能够展示的证据（测试、构建、运行），而不是计划。

🟢 已完成并验证 · 🟡 可用，有已知限制 · 🟠 部分完成或尚未验证 · 🔴 未完成或不可用

| 领域 | 状态 | 在这里的含义 |
|---|---|---|
| 逻辑与模拟器 | 🟡 | 节点的规则对固定种子的模拟器运行；242 个测试在计算机上通过。 |
| 网络契约 | 🟡 | 节点的用语写在 docs/CONTRACT.md 中，页面与应答不一致时测试会失败；服务器的插件尚未使用该节点。 |
| 固件 | 🟠 | 固件（网页面板、网络、USB 配置 Wi-Fi、签名更新，以及开启之前保持关闭的机器部分）可为 ESP32-S3 编译，但从未在电路板上运行。 |
| 真实硬件 | 🔴 | 电机、料带传感器或供料器总线上尚未运行任何东西。 |

## 🎯 概述

* **一个节点，一串供料器：** 按 2、4、8、12 或 16 mm 的节距推进每个供料器的料带，统计元件数量，检查料穴、张力和盖带，料带卡住时保持故障，并在失去节点或服务器时自行停止。
* **三种总线，一种帧：** 同一帧 `eh3d.feeder/1` 可经 RS-485（带收发器方向线）、CAN（按七字节分片）或 I2C（7 位地址）传输，在 `feeder.cfg` 中选择，任一总线最多挂 32 个供料器；每种总线都用会丢帧、损坏、延迟和冲突的模拟器测试过。

## 🧩 在 EH3D 中的角色

贴片程序规划作业并指出哪个供料器装着哪个元件；连接真实机器后，该节点将位于供料器槽位的背后。目前它只以逻辑和模拟器的形式存在。

## 🏛️ 架构

<p align="center">
  <img src="images/architecture.svg" alt="EH3D-NODE-PNP-FEEDER 的架构：谁在使用、包含什么、依赖什么" width="100%">
</p>

本仓库各部分如何协作：谁在使用它、它包含什么、它依赖什么。图片由 `docs/architecture.json` 绘制，并与代码核对。

## 🔒 安全与防护

该节点的安全规则；展示每条规则的测试已在 docs/REQUIREMENTS.md 中列出：

* 没有令牌的节点会拒绝一切移动或更改任何东西的请求；令牌从不显示、回写或记入日志。
* 听不到服务器时，节点自行进入安全状态，在有人确认之前不移动任何东西。这段时间有多长，节点无需询问即会告知：`GET /api/status` 中的 `server_lost_ms`，即其设置中的值。
* 每个限值都是带保守默认值的设置，错误的值绝不会放宽限值：它会被拒绝，默认值保留。

## 🔌 接口

服务器、程序和手机通过 HTTP 与节点通信，方式与套件中的其他节点相同（JSON 和 Bearer 令牌）；节点通过设置 `bus` 选定的 RS-485、CAN 或 I2C，使用帧 `eh3d.feeder/1` 与其供料器通信。页面 [docs/CONTRACT.md](docs/CONTRACT.md) 就是契约，测试使它与应答保持一致。

```text
GET  /api/status                         the node and all its feeders (always answered)
GET  /api/feeder?slot=N                  one feeder
POST /api/feeder/advance?slot=N[&count=K]   move the tape K pitches and answer when the move is over
POST /api/feeder/retract?slot=N[&count=K]   the same backwards (off unless the settings allow it)
POST /api/feeder/identify?slot=N         blink and tell the firmware version
POST /api/feeder/count?slot=N&n=K        parts left in the tape
POST /api/feeder/pitch?slot=N&mm=P       2, 4, 8, 12 or 16
POST /api/feeder/ack[?slot=N]            clear a fault that is gone (or the safe state, without a slot)
POST /api/feeder/stop                    stop every feeder
POST /api/discover                       ask every slot who is there
```

## ⚙️ 配置

所有调校的数值都在 `feeder.cfg` 中；`feeder.cfg.example` 列出全部数值及其默认值和范围。超出范围的值或无人认识的键会被报告，默认值保留。

## 🚀 快速开始

需要 C++17 编译器、CMake 3.16 或更高版本以及 Python 3.10 或更高版本；无需安装其他东西。

```bash
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
python -I tools/ci_validate.py
python -I -m unittest discover -s tools -p "test_*.py"
```

## 🧪 测试

242 个测试：固定种子的 C++ 主机测试（运行模拟器和网络用语，并将契约页面与应答对比）以及仓库的 Python 测试。CI 还会用 AddressSanitizer 和 UBSan 运行 C++ 测试。

## 🏗️ 构建与发布

版本记录在 `eh3d.project.json` 中，每个版本在 [CHANGELOG.md](CHANGELOG.md) 中都有条目。面板固件（见 [docs/FIRMWARE.md](docs/FIRMWARE.md)）用 ESP-IDF 5.5.5 编译，也可用手动启动的工作流编译；0.0.9 起的版本提供两种电路板的镜像，均为实验性质：从未在实际电路板上试过。软件采用 GPL-3.0-or-later；节点的机械部件计划采用 CC-BY-SA，电子部分采用 CERN-OHL-S（见 [docs/HARDWARE.md](docs/HARDWARE.md)）。

## 📂 仓库结构

<p align="center">
  <img src="images/repository-structure.svg" alt="EH3D-NODE-PNP-FEEDER 的仓库结构" width="100%">
</p>

<details>
<summary>目录树的文本版</summary>

```text
EH3D-NODE-PNP-FEEDER/
├── core/
│   ├── feeder_config.hpp cfg_text.hpp                                                                                                       设置文件及其安全默认值
│   ├── feeder_frame.hpp                                                                                                                     链路总线的帧及其校验
│   ├── feeder_unit.hpp                                                                                                                      单个供料器对料带的处理
│   ├── feeder_machine.hpp machine_port.hpp motor_uart.hpp feeder_twin.hpp                                                                   引脚上的逻辑
│   ├── feeder_chain.hpp                                                                                                                     链路的节点一侧：重发、发现、进给
│   ├── feeder_transport.hpp                                                                                                                 RS-485、CAN 和 I2C 上的帧：地址、分片、故障、上限
│   ├── feeder_node.hpp version.hpp                                                                                                          节点在网络上的用语
│   ├── feeder_sim.hpp                                                                                                                       电脑上的链路：料带、传感器、带故障的三种总线之一
│   └── json.hpp auth.hpp semver.hpp backoff.hpp task_health.hpp stored_load.hpp memory_budget.hpp net_text.hpp node_id.hpp civil_time.hpp   各节点共享的简单辅助代码，由工具保持一致
├── main/
│   ├── app_main.cpp web_server.cpp                                                                                                          面板固件及其网页服务器
│   ├── network.cpp improv_serial.cpp                                                                                                        网络和通过 USB 的 Wi-Fi 设置
│   └── machine_board.cpp                                                                                                                    电路板上的机器部分，默认关闭
├── panel/
│   └── index.html app.js text.js style.css                                                                                                  面板页面（八种语言）
├── tests/
│   ├── check.hpp CMakeLists.txt                                                                                                             测试框架及其构建方式
│   ├── test_frame.cpp                                                                                                                       帧、校验和噪声；设置文件
│   ├── test_unit.cpp                                                                                                                        模拟料带上的供料器：卡带、张力、盖带、料穴、总线故障
│   ├── test_bus.cpp                                                                                                                         三种总线：设置、上限、CAN 分片、I2C 地址、故障
│   ├── test_node.cpp                                                                                                                        网络用语、令牌、安全状态和契约页面
│   ├── test_machine.cpp                                                                                                                     模拟电路板上的机器部分
│   └── test_port.cpp                                                                                                                        机器端口的连接，从不等待
├── docs/
│   ├── CONTRACT.md                                                                                                                          节点在网络（和链路）上所说的内容
│   ├── REQUIREMENTS.md                                                                                                                      每条需求及证明它的测试
│   ├── SCOPE.md STATUS.md NOT_YET.md                                                                                                        用途、进展和待办事项
│   ├── HARDWARE.md                                                                                                                          初步零件、台架测试和许可
│   └── architecture.json structure.json                                                                                                     两张图的数据
├── tools/                                                                                                                                   仓库检查、其测试以及图片工具
├── images/                                                                                                                                  横幅图以及架构和仓库结构图片
├── .github/                                                                                                                                 CI 与仪表板工作流、Issue 和 PR 模板
├── CMakeLists.txt                                                                                                                           固件构建
├── partitions.csv                                                                                                                           闪存分区
├── sdkconfig.defaults                                                                                                                       编译设置
├── sdkconfig.board.s3-eth                                                                                                                   有线板
├── sdkconfig.board.s3-wifi                                                                                                                  Wi-Fi 板
├── eh3d.project.json                                                                                                                        清单：版本、角色、成熟度和构建命令
├── feeder.cfg.example                                                                                                                       全部设置及其默认值和范围
├── VERSION                                                                                                                                  仓库的版本
├── CHANGELOG.md                                                                                                                             每个版本的变更
├── AGENTS.md                                                                                                                                修改仓库者须遵守的规则
├── test.sh test.bat                                                                                                                         运行主机测试
├── SECURITY.md SUPPORT.md                                                                                                                   如何报告漏洞及在哪里提问
└── CONTRIBUTING.md CODE_OF_CONDUCT.md LICENSE                                                                                               参与贡献、行为准则和许可证
```

</details>

## 🗺️ 路线图与已知限制

**目前已知的限制**

* 固件的机器部分（`main/machine_board.cpp`）在开启并指定引脚之前保持关闭，只在模拟引脚上运行过：没有任何引脚、驱动器、电机、传感器或总线在电路板上试过；它可驱动 RS-485、CAN 或 I2C，以及步进电机或舵机，均未经试验；接线指南中的引脚只是建议。供料器的地址就是其槽位，除非开启 `auto_address`：此时链路按顺序分配 1、2、3（在模拟线路上；并无接线）。

**下一步**

* 先用节点和一个供料器对机器部分做台架测试，然后用 I2C 和舵机做同样的测试。

## 🌍 语言

README 和文本提供英语、西班牙语、法语、意大利语、德语、汉语、日语和欧洲葡萄牙语版本。

## 🔗 相关项目

* [EH3D-PHOENIX-PNP](https://github.com/JuanenRac/EH3D-PHOENIX-PNP)：规划作业并描述该节点的贴片程序
* [EH3D-SERVER](https://github.com/JuanenRac/EH3D-SERVER)：其贴片机插件将位于该节点背后的服务器
* [EH3D-COMMON](https://github.com/JuanenRac/EH3D-COMMON)：该节点从中获取简单辅助代码的固件基础
* [EH3D-NODE-PNP-HEAD](https://github.com/JuanenRac/EH3D-NODE-PNP-HEAD)：吸取和贴放元件的贴装头节点

## 📚 文档

* [套件的约定](https://github.com/JuanenRac/EH3D-DOCS/blob/main/docs/CONVENTIONS.md)
* [节点的契约](docs/CONTRACT.md)
* [需求及各自的测试](docs/REQUIREMENTS.md)
* [范围](docs/SCOPE.md)、[状态](docs/STATUS.md)和[尚未完成的事项](docs/NOT_YET.md)
* [硬件：初步零件、台架测试与许可](docs/HARDWARE.md)
* [变更日志](CHANGELOG.md)

## 🤝 参与贡献与社区

* 提交 pull request 之前运行 `python -I tools/ci_validate.py` 和基础部分的测试：必须全部通过。见 [CONTRIBUTING.md](CONTRIBUTING.md) 和[行为准则](CODE_OF_CONDUCT.md)。
* README 有八种语言：修改文字时要同步修改全部八个文件，两张图片由 `tools/make_architecture.py` 和 `tools/make_structure.py` 根据 `docs/architecture.json` 和 `docs/structure.json` 绘制。
* 请私下报告漏洞：[SECURITY.md](SECURITY.md)。问题、想法和报告：electrohobby3d@gmail.com（[SUPPORT.md](SUPPORT.md)）。

## 👤 作者

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📜 许可证

软件：GPL-3.0-or-later。见 [LICENSE](LICENSE)。硬件：机械部件计划采用 CC-BY-SA，电子部分采用 CERN-OHL-S（见 [docs/HARDWARE.md](docs/HARDWARE.md)）。
