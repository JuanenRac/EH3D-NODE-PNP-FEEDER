# EH3D-NODE-PNP-FEEDER: user manual

**English** · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[Wiring and flashing guide](WIRING_AND_FLASHING.md)**

The logic of a node for the tape feeders of a pick-and-place machine: up to 32 feeders on a chain (RS-485, CAN or I2C). It advances the tape by its pitch, counts parts, watches pocket, tension and cover film, holds a fault on a jam and stops when it loses the server.

Status: **the machine part has run in the simulator only. The firmware carries the panel, the network, the signed update and the machine part, which is off until it is switched on; it has never run on a board and nothing has been connected to a motor, sensor or bus.**

## Wiring

**The code defines the bus and its frame, not the pins.** All wiring below is preliminary and unconfirmed.

| `bus` | Connection | Settings |
|---|---|---|
| rs485 | One twisted pair, half duplex, transceiver with direction line (DE/RE), termination at both ends. | `rs485_baud`, `rs485_turnaround_us` |
| can | One twisted pair, terminated at both ends. | `can_bitrate`, `can_id_base` |
| i2c | Clock and data with pull-ups, short, one board or rack. | `i2c_clock_hz`, `i2c_base_addr`, `i2c_stretch_limit_us` |

With `auto_address` a further line runs from feeder to feeder (simulated only; pin and levels not decided). Power supply and motors are not chosen.

## First setup

The firmware can be written to a board as the [wiring and flashing guide](WIRING_AND_FLASHING.md) says; it has never been run on one. What has been run is the logic with its simulator, on a computer with a C++17 compiler and CMake 3.16 or newer:

```text
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

1. Copy `feeder.cfg.example` to `feeder.cfg`.
2. Set `token` (8 to 64 characters). Without it every order that moves or changes something is refused.
3. Set `bus`, `slots` and `pitch_mm`, then `POST /api/discover`.
4. Tell each feeder how many advances are left with `/api/feeder/count`.

## Web panel

The firmware has a web panel on port 80 (HTTPS on 443), in eight languages: first set-up, users, network, signed update and the machine part (System page). There is no screen. Never run on a board.

An administrator can export all the settings to a file from the System page, after typing the password again (`POST /api/v1/config/export`), and load such a file on another board: its values are proposed in the Network page and the machine card, and nothing is saved until **Save** is pressed there. The file holds passwords and the token.

## Interfaces

These requests are answered by the node logic: in the simulator, and in the machine part of the firmware on port 8080 (`port`), which has never run on a board. No server program uses them yet. One line of JSON per answer; token as `Authorization: Bearer`. CONTRACT.md lists every field.

| Request | Meaning |
|---|---|
| `GET /api/status` | Node and all slots (no token needed). |
| `GET /api/feeder?slot=N` | One feeder with firmware version. |
| `POST /api/feeder/advance?slot=N[&count=K]` | Advance 1 to 8 pitches. |
| `POST /api/feeder/retract?slot=N[&count=K]` | Backwards; only with `retract_enabled`. |
| `POST /api/feeder/identify?slot=N` | Blink its LED, give its version. |
| `POST /api/feeder/count?slot=N&n=K` | Set the advances left (0 to 65534). |
| `POST /api/feeder/pitch?slot=N&mm=P` | Set 2, 4, 8, 12 or 16 mm when still. |
| `POST /api/feeder/ack[?slot=N[&reenable=1]]` | Clear a fault; without slot, the node's safe state. |
| `POST /api/feeder/stop` | Stop every feeder. |
| `POST /api/discover` | Ask every slot again. |

Node and feeders speak `eh3d.feeder/1`:

```text
0x7E | version | address | command | sequence | length | payload (0..32) | CRC-16/CCITT-FALSE
```

## Settings

In `feeder.cfg`; a wrong value is reported and the default stays.

| Key | Default | Meaning |
|---|---|---|
| `token` | — | Access token. |
| `port` | `8080` | Port of the orders of the machine (80 and 443 are the panel's). |
| `slots` | `8` | 1 to 32. |
| `pitch_mm` | `4` | Default pitch, mm. |
| `actuator / steps_per_mm` | `stepper / 80` | `stepper` or `servo` (a servo moves in strokes; never tried on a board). |
| `motion_mm_per_s` | `20` | Tape speed. |
| `pocket_check / film_check` | `1 / 1` | Check pocket and film. |
| `tension_min / tension_max` | `200 / 800` | Tension band, sensor units. |
| `retry_mm / max_retries` | `0.5 / 2` | Small repeat move when the pocket is missing. |
| `low_pockets` | `20` | Warn at this count. |
| `retract_enabled` | `0` | Allow backwards. |
| `auto_address` | `0` | Addresses from the order of the chain. |
| `link_lost_ms / server_lost_ms` | `3000 / 15000` | Feeder watch over the node; node watch over the server. |
| `advance_timeout_ms` | `5000` | Longest advance. |
| `bus_retries / offline_after / reply_timeout_ms` | `2 / 3 / 20` | Repeats, failures to offline, reply time. |
| `fault_window / fault_limit` | `6 / 3` | Faults in the window that disable a feeder. |
| `open_stop / open_stop_gap_ms` | `1 / 250` | Stop without token and its rate limit. |
| `stop_input / stop_pin / stop_release_ms` | `off / -1 / 50` | Stop button: `off` or `nc` (broken wire stops), its pin, and how long the loop must stay closed. |
| `token_brake_tries` | `5` | Wrong tokens before a source is blocked. |

## Safety and stop behaviour

- No token request for `server_lost_ms`: the node stops all, stops the heartbeat and refuses moves until acknowledged.
- A feeder that hears nothing for `link_lost_ms` stops and holds `FDR-L01`.
- `stop` works during an advance and by default needs no token.
- A faulted feeder moves nothing until the cause is gone and it is acknowledged; `FDR-D01` needs `reenable=1`.
- Optional stop button (NC contact, `stop_input = nc` and `stop_pin`, off by default): a press or a broken wire stops the whole chain at once and latches until the loop is closed and `POST /api/feeder/ack` is sent. Simulator only: not tried on a board.
- **Not a safety system**: the machine's emergency stop and interlocks come first.

## Error codes

Self-check codes (in `selfcheck_codes`; the verdict is `ok`, `warn` or `fail`):

| Code | Severity | Meaning |
|---|---|---|
| `FDN-S01` | warn | No token. |
| `FDN-S02` | fail | Safe state. |
| `FDN-B01` | warn | Some slots silent. |
| `FDN-B02` | fail | No slot answers. |
| `FDN-F01` | warn | A feeder is faulted, disabled or safe. |
| `FDN-E01` | info | Tape low or empty. |

| Code | Meaning |
|---|---|
| `FDR-J01` | Motor stalled (jam). |
| `FDR-J02` | Pocket not found after retries. |
| `FDR-T01` | Tape slack. |
| `FDR-T02` | Tape too tight. |
| `FDR-F01` | Cover film not peeled. |
| `FDR-L01` | Link to the node lost. |
| `FDR-T03` | The tension sensor cannot be read. |
| `FDR-D01` | Disabled by too many faults. |
| `FDR-P01` | A move was stopped half way: look at the tape before acknowledging. |

Refusals of the requests:

| Code | Meaning |
|---|---|
| `401 unauthorized` | Missing or wrong token. |
| `429 too_many_attempts / too_many_requests` | Blocked after wrong tokens, or stops too close together. |
| `409 safe_state` | Acknowledge the node first. |
| `busy / fault / empty / tension / disabled` | The state of the feeder forbids it. |
| `stopped / timeout` | Stopped, or not finished in time. |
| `503 offline / no_answer` | The feeder does not answer. |
| `retract_off` | Retract is off. |
| `bad_argument / bad_request` | Unreadable or out of range value. |

## Troubleshooting

| Symptom | What to check or do |
|---|---|
| All slots offline. | Check `bus`, rate, termination and power; `/api/discover`. |
| Many `bus_retries`. | Lower the rate, check termination and `reply_timeout_ms`. |
| The node keeps going safe. | Poll with the token more often than `server_lost_ms`, then acknowledge. |
| A feeder stays disabled. | Fix the cause, then `ack?slot=N&reenable=1`. |
| A rate or slot count went back to default. | The bus cannot hold it or the frame does not fit in `reply_timeout_ms`. |
| `auto_address` gives nothing. | Not on I2C; some feeder still answers after release, or the chain line is broken. |

## Limits

- The machine part of the firmware is off until switched on and has never run on a board (no I2C, no servo); tape, noise and bus of the tests are simulated.
- Tape feeders only: no trays, tubes or loose parts.
- One bus at a time; pick-position correction is not fed by any camera.
- Plain HTTP: workshop network only.

## Not tried on hardware

Nothing. Bench tests F-01 to F-17 in HARDWARE.md say what to run on the first real feeder.
