# EH3D-NODE-PNP-FEEDER: 配線と書き込みのガイド

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · **日本語** · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[ユーザーマニュアル](USER_MANUAL_jpn.md)

> **ここに書かれていることは、基板、モジュール、機械のいずれでも試していません。** すべてソースコード、その設定、公開ファイルに基づきます。各ピンは基板の回路図とテスターで確認し、工具を外し、主電源スイッチに手を添えてください。これらは安全装置ではありません。

*ネイティブによる確認を受けていない翻訳です。正本は英語版です。*

ピックアンドプレース機のテープフィーダー用ノードのロジックです。

## 1. 必要なもの

- C++17 コンパイラーと CMake 3.16 以降が入ったコンピューター。ハードウェアは不要です。

## 2. 基板と電源

**このノードのファームウェアはパネル、ネットワーク、USB経由のWi-Fi設定、署名付き更新、マシン部分を備えます（[FIRMWARE.md](FIRMWARE.md)）。マシン部分は有効にするまで停止し、指定したピンだけを駆動します。基板で動かしたことはありません。** 基板は案です（ESP32-S3-WROOM-1 N16R8、有線なら Waveshare ESP32-S3-ETH）。ドライバー、モーター、センサー、電源は未選定です。

## 3. 配線: 入力と出力

以下はハードウェアの暫定的な形（[HARDWARE.md](HARDWARE.md)）で、配線図ではありません:

| `bus` | 備考 |
|---|---|
| rs485 | ツイストペア 1 組、半二重、DE/RE 付きトランシーバー、両端終端 |
| can | ツイストペア 1 組、トランシーバー、両端終端 |
| i2c | プルアップ付きのクロックとデータ、短距離 |

フィーダーは最大 32 台。`auto_address` ではフィーダー間をつなぐ線がもう 1 本必要で、そのピンとレベルは未定です。

**ピン割り当ては案で、どの基板でも未確認です。** カメラと SD カードを使わなければ、両方の基板プロファイルで空いています。初期状態のファームウェアはどのピンも設定しません。各ピンはマシン部分の設定項目です。

| 信号 | GPIO |
|---|---|
| RS-485 TX / RX / DE-RE | 17 / 18 / 16 |
| CAN TX / RX | 15 / 21 |
| I2C SDA / SCL | 1 / 2 |
| アドレス割り当て線（`auto_address`） | 47 |
| 停止ボタン（`stop_pin`） | 38 |

**フィーダー(`role = feeder`)の推奨ピン。どの基板でも未確認です。** マシン部分が何かを駆動する前にすべて指定する必要があります。ステッピングモーターでは脱調検出線(`pin_motor_diag`)が必須です。

| 信号 | GPIO |
|---|---|
| ステップ (`pin_step`) | 5 |
| 方向 (`pin_dir`) | 6 |
| ドライバー有効化 (`pin_motor_enable`) | 7 |
| ドライバーの脱調検出線 (`pin_motor_diag`) | 8 |
| ドライバーへのシリアル線(任意) (`pin_uart_tx`) | 39 |
| 張力センサー(GPIO 1～10) (`pin_tension`) | 4 |
| テープセンサー (`pin_tape`) | 40 |
| ポケットセンサー (`pin_pocket`) | 41 |
| カバーフィルムセンサー (`pin_film`) | 42 |
| 識別 LED(任意) (`pin_led`) | — |
| アドレス割り当て 入力 / 出力(`auto_address`) (`pin_chain_in` / `pin_chain_out`) | — |
| サーボ信号(ステッピングモーターの代わり) (`pin_servo`) | = `pin_step` |

## 4. 物理停止

- **任意の停止ボタン。初期状態は無効です。** `stop_input = nc` と `stop_pin = <GPIO>`（初期値は `off` と `-1`）。そのピンと GND の間に常閉（NC）接点を接続し、ピンにはプルアップ（3.3 V）が必要です。回路が閉じていれば動作し、ボタン押下、断線、コネクタ抜けで停止します。
- 作動すると直ちに全フィーダーへ停止を送り、ハートビートを止め（フィーダーは安全状態を保持します）、すべての移動を拒否し、停止は保持されます。 ボタンを離しても解除されません。回路を `stop_release_ms`（50）の間閉じ、トークン付きで `POST /api/feeder/ack` を送ってください。
- `stop_input = nc` でピン未指定の場合、ノードは停止したままです。**基板では一度も試していません**。ファームウェアはマシン部分が有効な場合にのみピンを読みます。実行したのはシミュレーターだけです。実機試験は [HARDWARE.md](HARDWARE.md) の F-18 です。
- 実機ではハードウェアの非常停止がそれ自体でモーター、ポンプ、駆動部を遮断する必要があります。

## 5. ファームウェアの書き込み

このリポジトリの 0.0.9 以降のリリースにはファームウェアのイメージが入っています。**実験版です。実機では一度も試していません。**最新リリースから `eh3d-node-pnp-feeder-<version>-s3-eth-complete.bin` と `eh3d-node-pnp-feeder-<version>-s3-eth-complete.bin.sha256` を同じフォルダーにダウンロードします（Wi-Fi 基板は `s3-wifi`）。

PowerShell でダウンロードを確認します。2 つの値が一致しない場合、そのファイルは使わないでください。

```powershell
(Get-FileHash .\eh3d-node-pnp-feeder-*-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-feeder-*-s3-eth-complete.bin.sha256
```

データ通信対応の USB ケーブルで基板を接続し、イメージをアドレス `0x0` に書き込みます（`COM5` は例です）。**保存された設定とユーザーは上書きされます。**`-app.bin` は、ノードが動作してからパネルでファームウェアを更新するためのものです。

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 (Get-Item .\eh3d-node-pnp-feeder-*-s3-eth-complete.bin).FullName
```

### 基板マークのないイメージと、ケーブルでの復旧

パネルからの更新は、基板名のないイメージをすべて拒否します（`wrong_firmware`）。リリースのイメージにはマークがあります。マークがイメージに残るようになる前にソースからビルドしたイメージにはマークがなく、拒否されます。リリースのイメージを使うか、現在のソースをビルドしてください。以前のビルドで動いているノードは、通常どおり更新できます。

ケーブルで任意のイメージを書き込むとき（古いもの、またはネットワーク経由で更新できないノードの復旧）は、USB ケーブルを接続し、そのソースで次を実行します（Wi-Fi 基板は `s3-wifi`。`COM5` は例です）。ケーブルではマークを確認しません。実機では未検証です。

```powershell
idf.py -p COM5 -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.board.s3-eth" flash
```

## 6. 初回起動

リリースのソースコード（そのページの「Source code (zip)」リンク）をダウンロードして展開し、そのフォルダーでロジックをビルドしてシミュレーターで実行します:

```powershell
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

## 7. 確認方法

`ctest` がすべてのテストの成功を報告すること。これはコンピューター上のロジックの確認で、ハードウェアについては何も示しません。ハードウェアができた後のベンチ試験は [HARDWARE.md](HARDWARE.md) にあります。

## 8. 分かっていないこと

- 基板、すべてのピン、電圧、コネクター、電源。
- モーター、センサー、ドライバー、したがってそれらに依存するすべての値。
