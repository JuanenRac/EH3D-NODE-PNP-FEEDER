# EH3D-NODE-PNP-FEEDER: 用户手册

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · **中文** · [Português](USER_MANUAL_por.md)

**[接线与烧录指南](WIRING_AND_FLASHING_zho.md)**

贴片机带式供料器节点的逻辑：一条链上最多 32 个供料器（RS-485、CAN 或 I2C）。按步距送带、计数、监视料穴、张力和盖带，卡料时锁定故障，失去服务器时停止。

现状：**机器部分只在模拟器中运行过。固件包含面板、网络、签名更新和机器部分（开启之前保持关闭）；从未在电路板上运行，也从未接过电机、传感器或总线。**

## 接线

**代码定义了总线和帧，没有定义引脚。**下列接线为初步设想，未经确认。

| `bus` | 连接 | 设置 |
|---|---|---|
| rs485 | 一对双绞线，半双工，带方向线（DE/RE）的收发器，两端终端电阻。 | `rs485_baud`, `rs485_turnaround_us` |
| can | 一对双绞线，两端终端电阻。 | `can_bitrate`, `can_id_base` |
| i2c | 时钟和数据线带上拉，走线短，限同一板或机架。 | `i2c_clock_hz`, `i2c_base_addr`, `i2c_stretch_limit_us` |

开启 `auto_address` 时还有一根从供料器到供料器的串接线（仅模拟；引脚和电平未定）。电源和电机未选型。

## 首次设置

固件可按[接线与烧录指南](WIRING_AND_FLASHING_zho.md)写入电路板，但从未在任何电路板上运行过。实际运行过的是带模拟器的逻辑，需要有 C++17 编译器和 CMake 3.16 以上的电脑：

```text
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

1. 把 `feeder.cfg.example` 复制为 `feeder.cfg`。
2. 设置 `token`（8 到 64 个字符）。没有令牌时所有移动或修改指令都被拒绝。
3. 设置 `bus`、`slots`、`pitch_mm`，然后 `POST /api/discover`。
4. 用 `/api/feeder/count` 告诉每个供料器剩余送料次数。

## 网页面板

固件带有八种语言的网页面板，端口 80（HTTPS 为 443）：首次设置、用户、网络、签名更新和机器部分（系统页）。没有屏幕。从未在电路板上运行过。

管理员可以在系统页面再次输入密码后，将全部设置导出到文件（`POST /api/v1/config/export`），并在另一块板上加载该文件：其中的值会填入网络页面和机器卡片，在那里按下 **保存** 之前不会保存任何内容。该文件包含密码和令牌。

## 接口

这些请求由节点逻辑应答：在模拟器中，以及在固件的机器部分（端口 8080，即 `port`），后者从未在电路板上运行过。目前还没有服务程序使用它们。每个应答一行 JSON；令牌用 `Authorization: Bearer`。全部字段见 CONTRACT.md。

| 请求 | 含义 |
|---|---|
| `GET /api/status` | 节点与全部站位（无需令牌）。 |
| `GET /api/feeder?slot=N` | 单个供料器及版本。 |
| `POST /api/feeder/advance?slot=N[&count=K]` | 前送 1 到 8 步。 |
| `POST /api/feeder/retract?slot=N[&count=K]` | 后退；仅当 `retract_enabled`。 |
| `POST /api/feeder/identify?slot=N` | 闪烁其 LED 并报版本。 |
| `POST /api/feeder/count?slot=N&n=K` | 设置剩余次数（0 到 65534）。 |
| `POST /api/feeder/pitch?slot=N&mm=P` | 静止时设为 2、4、8、12 或 16 mm。 |
| `POST /api/feeder/ack[?slot=N[&reenable=1]]` | 清除故障；不带 slot 时解除节点安全状态。 |
| `POST /api/feeder/stop` | 停止全部供料器。 |
| `POST /api/discover` | 重新询问所有站位。 |

节点与供料器使用 `eh3d.feeder/1`：

```text
0x7E | version | address | command | sequence | length | payload (0..32) | CRC-16/CCITT-FALSE
```

## 设置

在 `feeder.cfg` 中；错误值会提示并保留默认值。

| 键 | 默认值 | 含义 |
|---|---|---|
| `token` | — | 访问令牌。 |
| `port` | `8080` | 机器指令端口（80 和 443 归面板使用）。 |
| `slots` | `8` | 1 到 32。 |
| `pitch_mm` | `4` | 默认步距（mm）。 |
| `actuator / steps_per_mm` | `stepper / 80` | `stepper` 或 `servo`（舵机按行程动作；从未在电路板上试过）。 |
| `motion_mm_per_s` | `20` | 送带速度。 |
| `pocket_check / film_check` | `1 / 1` | 检查料穴和盖带。 |
| `tension_min / tension_max` | `200 / 800` | 张力范围（传感器单位）。 |
| `retry_mm / max_retries` | `0.5 / 2` | 找不到料穴时的小幅重试。 |
| `low_pockets` | `20` | 剩余到此数量时提醒。 |
| `retract_enabled` | `0` | 允许后退。 |
| `auto_address` | `0` | 按链上顺序分配地址。 |
| `link_lost_ms / server_lost_ms` | `3000 / 15000` | 供料器监视节点；节点监视服务器。 |
| `advance_timeout_ms` | `5000` | 单次送料最长时间。 |
| `bus_retries / offline_after / reply_timeout_ms` | `2 / 3 / 20` | 重发次数、判离线的失败次数、应答时间。 |
| `fault_window / fault_limit` | `6 / 3` | 窗口内达到几次故障即停用。 |
| `open_stop / open_stop_gap_ms` | `1 / 250` | 无令牌停止及限制。 |
| `stop_input / stop_pin / stop_release_ms` | `off / -1 / 50` | 停止按钮：`off` 或 `nc`（断线即停）、引脚，以及回路需保持闭合的时间。 |
| `token_brake_tries` | `5` | 锁定前允许的错误令牌次数。 |

## 安全与停机行为

- 超过 `server_lost_ms` 没有带令牌的请求：节点停止全部、停发心跳，确认前拒绝运动。
- 超过 `link_lost_ms` 收不到任何消息的供料器停止并保持 `FDR-L01`。
- 送料过程中 `stop` 同样有效，默认无需令牌。
- 有故障的供料器在原因消除并确认前不动作；`FDR-D01` 需要 `reenable=1`。
- 可选停止按钮（常闭触点，`stop_input = nc` 和 `stop_pin`，默认关闭）：按下或断线时整条链立即停止，并保持锁定，直到回路闭合并发送 `POST /api/feeder/ack`。仅在模拟器中验证，未在电路板上试过。
- **不是安全系统**：机器自身的急停和互锁优先。

## 错误代码

自检代码（见 `selfcheck_codes`；结论为 `ok`、`warn` 或 `fail`）：

| 代码 | 级别 | 含义 |
|---|---|---|
| `FDN-S01` | warn | 无令牌。 |
| `FDN-S02` | fail | 安全状态。 |
| `FDN-B01` | warn | 部分站位无应答。 |
| `FDN-B02` | fail | 全部无应答。 |
| `FDN-F01` | warn | 某供料器故障、停用或处于安全状态。 |
| `FDN-E01` | info | 料带将尽或已空。 |

| 代码 | 含义 |
|---|---|
| `FDR-J01` | 电机堵转（卡料）。 |
| `FDR-J02` | 重试后仍找不到料穴。 |
| `FDR-T01` | 料带过松。 |
| `FDR-T02` | 料带过紧。 |
| `FDR-F01` | 盖带未剥离。 |
| `FDR-L01` | 与节点失联。 |
| `FDR-T03` | 张力传感器无法读取。 |
| `FDR-D01` | 故障过多被停用。 |
| `FDR-P01` | 进给在中途被停止：确认之前请先查看料带。 |

请求被拒的原因：

| 代码 | 含义 |
|---|---|
| `401 unauthorized` | 缺少令牌或错误。 |
| `429 too_many_attempts / too_many_requests` | 错误令牌过多被锁，或停止请求过密。 |
| `409 safe_state` | 请先确认节点。 |
| `busy / fault / empty / tension / disabled` | 供料器当前状态不允许。 |
| `stopped / timeout` | 被停止，或未按时完成。 |
| `503 offline / no_answer` | 供料器无应答。 |
| `retract_off` | 后退功能关闭。 |
| `bad_argument / bad_request` | 数值无法读取或超范围。 |

## 故障排除

| 现象 | 检查或处理 |
|---|---|
| 全部站位离线。 | 检查 `bus`、速率、终端电阻和供电；执行 `/api/discover`。 |
| `bus_retries` 很多。 | 降低速率，检查终端和 `reply_timeout_ms`。 |
| 节点反复进入安全状态。 | 带令牌查询间隔短于 `server_lost_ms`，然后确认。 |
| 供料器一直停用。 | 排除原因后 `ack?slot=N&reenable=1`。 |
| 速率或站位数回到默认值。 | 总线承载不了，或帧无法在 `reply_timeout_ms` 内完成。 |
| `auto_address` 未分配。 | I2C 不支持；释放后仍有供料器应答，或串接线断开。 |

## 限制

- 固件的机器部分在开启之前保持关闭，从未在电路板上运行（没有 I2C 和舵机）；测试中的料带、噪声和总线是模拟的。
- 仅带式供料：不含托盘、管装或散料。
- 一次只用一种总线；取料位置校正没有相机数据来源。
- 明文 HTTP：仅限车间网络。

## 未在硬件上验证

全部。HARDWARE.md 中的台架测试 F-01 至 F-17 说明首个实机供料器需要做什么。
