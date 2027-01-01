# EH3D-NODE-PNP-FEEDER: ユーザーマニュアル

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · **日本語** · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[配線と書き込みのガイド](WIRING_AND_FLASHING_jpn.md)**

ピックアンドプレース機のテープフィーダー用ノードのロジックです。1 本のチェーンに最大 32 台（RS-485、CAN、I2C）。ピッチ分テープを送り、部品を数え、ポケット・張力・カバーテープを監視し、詰まりで故障を保持し、サーバーを失うと停止します。

状況: **マシン部分はシミュレーターでのみ動かしました。ファームウェアはパネル、ネットワーク、署名付き更新、有効にするまで停止しているマシン部分を備えます。基板で動かしたことはなく、モーター、センサー、バスに接続したこともありません。**

## 配線

**コードはバスとフレームを定義していますが、ピンは定義していません。** 以下の配線は暫定で未確認です。

| `bus` | 接続 | 設定 |
|---|---|---|
| rs485 | ツイストペア 1 対、半二重、方向線（DE/RE）付きトランシーバ、両端を終端。 | `rs485_baud`, `rs485_turnaround_us` |
| can | 両端終端のツイストペア 1 対。 | `can_bitrate`, `can_id_base` |
| i2c | プルアップ付きのクロックとデータ。短距離で同一基板かラック内。 | `i2c_clock_hz`, `i2c_base_addr`, `i2c_stretch_limit_us` |

`auto_address` ではフィーダー間を順につなぐ線がもう 1 本あります（模擬のみ。ピンとレベル未定）。電源とモーターは未選定。

## 初期設定

ファームウェアは[配線と書き込みのガイド](WIRING_AND_FLASHING_jpn.md)の手順で基板に書き込めますが、実機で動かしたことは一度もありません。実行できているのはシミュレーター付きのロジックで、C++17 コンパイラと CMake 3.16 以降がある PC が必要です:

```text
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

1. `feeder.cfg.example` を `feeder.cfg` にコピーします。
2. `token`（8〜64 文字）を設定します。なければ移動や変更の指令はすべて拒否されます。
3. `bus`、`slots`、`pitch_mm` を設定し、`POST /api/discover`。
4. `/api/feeder/count` で各フィーダーに残り送り回数を伝えます。

## Web パネル

ファームウェアにはポート 80(HTTPS は 443)の Web パネルが 8 言語であります: 初期設定、ユーザー、ネットワーク、署名付き更新、マシン部分(システムページ)。画面はありません。実機で動かしたことはありません。

管理者はシステムページでパスワードをもう一度入力して、すべての設定をファイルに書き出せます（`POST /api/v1/config/export`）。そのファイルを別の基板で読み込むと、値はネットワークページとマシンのカードに入力され、そこで **保存** を押すまで何も保存されません。ファイルにはパスワードとトークンが含まれます。

## インターフェース

これらのリクエストにはノードのロジックが応答します: シミュレーターと、ポート 8080(`port`)を使うファームウェアのマシン部分です。後者は実機で動かしたことがありません。まだ利用するサーバープログラムはありません。応答は 1 行の JSON、トークンは `Authorization: Bearer`。全項目は CONTRACT.md。

| リクエスト | 意味 |
|---|---|
| `GET /api/status` | ノードと全スロット（トークン不要）。 |
| `GET /api/feeder?slot=N` | フィーダー 1 台とバージョン。 |
| `POST /api/feeder/advance?slot=N[&count=K]` | 1〜8 ステップ前進。 |
| `POST /api/feeder/retract?slot=N[&count=K]` | 後退。`retract_enabled` の場合のみ。 |
| `POST /api/feeder/identify?slot=N` | LED を点滅させバージョンを返す。 |
| `POST /api/feeder/count?slot=N&n=K` | 残り送り回数を設定（0〜65534）。 |
| `POST /api/feeder/pitch?slot=N&mm=P` | 停止中に 2、4、8、12、16 mm を設定。 |
| `POST /api/feeder/ack[?slot=N[&reenable=1]]` | 故障を解除。slot なしはノードの安全状態を解除。 |
| `POST /api/feeder/stop` | 全フィーダーを停止。 |
| `POST /api/discover` | 全スロットを再照会。 |

ノードとフィーダーは `eh3d.feeder/1` で通信します:

```text
0x7E | version | address | command | sequence | length | payload (0..32) | CRC-16/CCITT-FALSE
```

## 設定

`feeder.cfg` に記述。誤った値は報告され、初期値が使われます。

| キー | 初期値 | 意味 |
|---|---|---|
| `token` | — | アクセストークン。 |
| `port` | `8080` | マシンへの命令のポート(80 と 443 はパネル用)。 |
| `slots` | `8` | 1〜32。 |
| `pitch_mm` | `4` | 初期ピッチ（mm）。 |
| `actuator / steps_per_mm` | `stepper / 80` | `stepper` か `servo`（サーボはストロークで動く。実機では未確認）。 |
| `motion_mm_per_s` | `20` | テープ速度。 |
| `pocket_check / film_check` | `1 / 1` | ポケットとカバーテープを確認。 |
| `tension_min / tension_max` | `200 / 800` | 張力の範囲（センサー単位）。 |
| `retry_mm / max_retries` | `0.5 / 2` | ポケットがない場合の小さな再送り。 |
| `low_pockets` | `20` | この残数で通知。 |
| `retract_enabled` | `0` | 後退を許可。 |
| `auto_address` | `0` | チェーンの順でアドレスを割り当て。 |
| `link_lost_ms / server_lost_ms` | `3000 / 15000` | フィーダーによるノード監視、ノードによるサーバー監視。 |
| `advance_timeout_ms` | `5000` | 1 回の送りの最長時間。 |
| `bus_retries / offline_after / reply_timeout_ms` | `2 / 3 / 20` | 再送回数、オフラインまでの失敗数、応答時間。 |
| `fault_window / fault_limit` | `6 / 3` | この期間内の故障数で無効化。 |
| `open_stop / open_stop_gap_ms` | `1 / 250` | トークンなし停止と制限。 |
| `stop_input / stop_pin / stop_release_ms` | `off / -1 / 50` | 停止ボタン：`off` または `nc`（断線で停止）、ピン、回路が閉じている必要がある時間。 |
| `token_brake_tries` | `5` | ロックするまでの誤トークン数。 |

## 安全と停止時の動作

- トークン付きリクエストが `server_lost_ms` 来ないと、ノードは全停止してハートビートを止め、確認まで移動を拒否します。
- `link_lost_ms` の間何も受信しないフィーダーは停止し `FDR-L01` を保持します。
- `stop` は送り中も有効で、初期状態ではトークン不要です。
- 故障したフィーダーは原因が消えて確認するまで動きません。`FDR-D01` には `reenable=1` が必要です。
- 任意の停止ボタン（NC 接点、`stop_input = nc` と `stop_pin`、初期状態は無効）：押下や断線でチェーン全体が直ちに停止し、回路を閉じて `POST /api/feeder/ack` を送るまで保持されます。シミュレーターのみで、基板では未試験です。
- **安全システムではありません。** 機械の非常停止とインターロックが優先です。

## エラーコード

自己診断コード（`selfcheck_codes` に出力。判定は `ok`、`warn`、`fail`）:

| コード | 重大度 | 意味 |
|---|---|---|
| `FDN-S01` | warn | トークンなし。 |
| `FDN-S02` | fail | 安全状態。 |
| `FDN-B01` | warn | 応答しないスロットがある。 |
| `FDN-B02` | fail | どれも応答しない。 |
| `FDN-F01` | warn | 故障・無効・安全状態のフィーダーあり。 |
| `FDN-E01` | info | テープ残量少または空。 |

| コード | 意味 |
|---|---|
| `FDR-J01` | モーター停止（詰まり）。 |
| `FDR-J02` | 再試行してもポケットが見つからない。 |
| `FDR-T01` | テープが緩い。 |
| `FDR-T02` | テープが張りすぎ。 |
| `FDR-F01` | カバーテープが剥がれていない。 |
| `FDR-L01` | ノードとの接続喪失。 |
| `FDR-T03` | 張力センサーが読めません。 |
| `FDR-D01` | 故障が多く無効化。 |
| `FDR-P01` | 送りが途中で止まりました。確認操作の前にテープを見てください。 |

リクエストが拒否される理由:

| コード | 意味 |
|---|---|
| `401 unauthorized` | トークンがないか違う。 |
| `429 too_many_attempts / too_many_requests` | 誤トークンでロック中、または停止要求が多すぎる。 |
| `409 safe_state` | 先にノードを確認してください。 |
| `busy / fault / empty / tension / disabled` | フィーダーの状態では不可。 |
| `stopped / timeout` | 停止されたか時間内に完了せず。 |
| `503 offline / no_answer` | フィーダーが応答しない。 |
| `retract_off` | 後退は無効。 |
| `bad_argument / bad_request` | 値が読めないか範囲外。 |

## トラブルシューティング

| 症状 | 確認・対処 |
|---|---|
| 全スロットがオフライン。 | `bus`、速度、終端、電源を確認して `/api/discover`。 |
| `bus_retries` が多い。 | 速度を下げ、終端と `reply_timeout_ms` を確認します。 |
| ノードが何度も安全状態になる。 | `server_lost_ms` より短い間隔でトークン付き問い合わせをし、確認します。 |
| フィーダーが無効のまま。 | 原因を直して `ack?slot=N&reenable=1`。 |
| 速度やスロット数が初期値に戻った。 | バスが対応できないか、フレームが `reply_timeout_ms` に収まりません。 |
| `auto_address` が何も割り当てない。 | I2C では不可。解放後も応答するフィーダーがあるか、チェーン線が切れています。 |

## 制限事項

- ファームウェアのマシン部分は有効にするまで停止しており、基板で動かしたことはありません（I2C とサーボはありません）。テストのテープ、ノイズ、バスは模擬です。
- テープのみ。トレイ、スティック、バラ部品は対象外。
- バスは同時に 1 種類。吸着位置の補正を与えるカメラはありません。
- 平文 HTTP: 工房内ネットワーク限定。

## 実機で未確認

すべてです。HARDWARE.md の作業台テスト F-01〜F-17 が最初の実機フィーダーで行うことを示します。
