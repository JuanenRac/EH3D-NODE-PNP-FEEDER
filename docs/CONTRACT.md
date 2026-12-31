# What the node says: on the network and on the chain

The server, the desktop programs and the phones talk to the node over HTTP; the node talks to its feeders over a bus (RS-485, CAN or I2C, chosen in the settings file) with the frame `eh3d.feeder/1`. The words of the first are built in `core/feeder_node.hpp`, the frame in `core/feeder_frame.hpp`, how the frame travels on each bus in `core/feeder_transport.hpp`, what a feeder does with a frame in `core/feeder_unit.hpp`, and `core/feeder_sim.hpp` is a chain on a computer that answers the very same words. A host test (`tests/test_node.cpp`) reads this page and fails when a key or a code is in the page and not in the answer, or the other way round, so the page cannot go stale.

Nothing in this page has been checked against a real feeder or a real bus: it is checked against the simulator. The numbers of the simulated tape and noise are made up.

The node reuses the way of the other nodes of the suite: one line of JSON per answer, a token as `Authorization: Bearer <token>` (never in the address, where logs and proxies would keep it), a program ignores a key it does not know. It adds nothing to the server's own protocol: the server's plugin for pick-and-place machines keeps its feeders by slot, and this node is what stands behind a slot when a real machine is connected.

## `GET /api/status`

Always answered, with or without the token. One line of JSON.

| Key | Type | Meaning |
|---|---|---|
| `node` | text | the name of the node |
| `version` | text | the version of the firmware |
| `slots` | number | the slots of the chain, from the settings |
| `online` | number | the slots that answered the last time they were asked |
| `bus_recoveries` | number | times the controller of CAN was asked to come back from a bus-off (0 on the other buses) |
| `safe` | bool | the node is in its safe state: it stopped the chain because the server was not heard, and moves nothing until a person acknowledges |
| `safe_reason` | text | `server_lost`, `stop_input`, or `none` |
| `stop_input` | text | the setting of the stop button: `off` or `nc` |
| `stop_pin` | number | its pin, -1 for none |
| `stop_open` | bool | the loop counts as open now: pressed, broken, or closed for less than `stop_release_ms` |
| `stop_latched` | bool | the physical stop was tripped and nobody has reset it |
| `server_lost_ms` | number | milliseconds without a request with the token after which the node is safe: the setting `server_lost_ms` it runs with (1000 to 600000), said with or without the token |
| `bus_exchanges` | number | frames sent on the bus since the start, the repeats included |
| `bus_retries` | number | frames sent again because no good answer came back |
| `bus_errors` | number | exchanges without a good answer |
| `bus` | text | the bus of the chain, from the settings: `rs485`, `can` or `i2c` |
| `bus_busy` | number | tries given up because the bus was held by somebody else |
| `bus_collisions` | number | times two talkers were on the bus at once |
| `uptime_s` | number | seconds since the start |
| `selfcheck` | text | `ok`, `warn` or `fail` (see below) |
| `selfcheck_codes` | text | the codes behind the verdict, separated by commas; empty when there are none |
| `feeders` | list | one entry per slot, as in the next section (without `firmware`) |

## `GET /api/feeder?slot=N`

Needs the token. One feeder.

| Key | Type | Meaning |
|---|---|---|
| `slot` | number | 1 to `slots` |
| `online` | bool | the feeder answers |
| `state` | text | `unknown` (not asked yet), `idle`, `advancing`, `retracting`, `fault`, `empty`, `disabled` or `safe` |
| `fault` | text | the code of the fault it holds, or `none` |
| `remaining` | number or null | the advances left in the tape, as a person counted them; null when it is not counted |
| `low` | bool | the count is at or below the `low_pockets` setting |
| `pitch_mm` | number | how far one advance moves the tape: 2, 4, 8, 12 or 16 |
| `tape` | bool | the sensor sees tape |
| `pocket` | bool | the sensor sees a pocket at the picking place |
| `tension_ok` | bool | the tension is inside its band |
| `film_clear` | bool | the cover film is peeled |
| `firmware` | text | the version of the feeder's firmware, read by `identify` (only in this answer) |

## The requests that move or change

They need the token (a node with no token refuses them with `401`). A word that does not fit is a `400` with `{"error":"bad_request","key":"<word>"}`. While the node is in its safe state, every request that moves or changes a feeder is a `409` with `{"error":"safe_state"}`.

* `POST /api/feeder/advance?slot=N[&count=K]` moves the tape K pitches (1 to 8, 1 by default) and answers when the move is over. The answer is `{"ok":true,"why":"ok","slot":N,"feeder":{...}}` or, with `ok` false, `why` says what stopped it: `bad_argument`, `busy`, `fault`, `empty`, `tension`, `disabled`, `safe_state`, `stopped` (a stop was given while the tape moved), `timeout` (the move did not finish within `advance_timeout_ms`, or within twice the time its distance needs plus a second when that is longer, and was stopped), `offline`, `no_answer` or `move_unknown` (the feeder stopped answering: it was told to stop, and the tape may or may not have moved; look before asking again). `offline`, `no_answer` and `move_unknown` are `503`, the rest `409`.
* `POST /api/feeder/retract?slot=N[&count=K]` the same backwards; `retract_off` unless the setting `retract_enabled` is on.
* `POST /api/feeder/identify?slot=N` the feeder blinks its LED and gives its firmware version.
* `POST /api/feeder/count?slot=N&n=K` says how many advances are left in the tape (0 to 65534).
* `POST /api/feeder/pitch?slot=N&mm=P` sets the pitch of one feeder (2, 4, 8, 12 or 16), when it is still.
* `POST /api/feeder/ack?slot=N[&reenable=1]` clears a fault whose cause is gone (`still_active` while it is there); `reenable=1` is needed for a feeder disabled by too many faults. Without a slot it clears the safe state of the node (`cleared`, or `not_held`).
* `POST /api/feeder/stop` stops every feeder at once, also while an advance is waited for. It is the one order that is taken with no token (setting `open_stop`, on by default, because a stop only makes the node safer), at most once every `open_stop_gap_ms` (250 by default; a stop that comes sooner is a `429` with `too_many_requests`); a stop with no token does not count as hearing the server, so the silence of the server goes on being watched. With `open_stop` off it needs the token like the others. A stop with the token is never limited.
* The stop to all is not answered on the chain, so the node then tells every feeder it has heard on its own. `200` `{"ok":true}` means that at least one was asked and all of them answered that they are still. Else the answer is `503` `{"ok":false,"why":"unconfirmed","unconfirmed":[slots]}` (or `"why":"no_feeder"` when none was ever heard), the node sends no greeting for `link_lost_ms` and a half second so that a feeder that missed the order stops by itself, and an advance asked in that time is `409` with `stop_unconfirmed`.
* While an advance is waited for, reads are answered and `POST /api/feeder/stop` is carried out; any other order answers `409` with `busy`. The transport has to hand the node what arrives in that time (`Bus::listen`).
* A request line without its HTTP version is a line cut short and answers `400`, and so does a field that is named and cannot be read (`slot=`, `count=`): it is never taken as left out.
* `POST /api/discover` asks every slot again who is there.

The machine part of the firmware (`FIRMWARE.md`), in the node role, answers these words on its own port (8080 by default) with its own token; it is off by default and has run only against a simulated board.

The server's own routes and codes (for example `409 pnp_feeder_short`) are not changed by this node.

## The token and the guard on it

The token is 8 to 64 characters (a shorter one is refused when the settings are read: `out_of_range`); with none the node refuses every order that moves or changes something. The token travels in a header of plain HTTP, so the node is meant for the network of the workshop, not for the Internet.

A wrong token is counted for the source it came from (the address of the request; the firmware hands it to `Node::handle`). After `token_brake_tries` wrong tokens in a row (5 by default; 0 is no brake) that source is refused for `token_brake_first_wait_ms` (1000), and the wait doubles with every further wrong token up to `token_brake_max_wait_ms` (300000). While a source is refused every request but the status (public) and the stop answers `429` with `{"error":"too_many_attempts"}`, and the token is not even looked at, so the right one does not tell a guess from the answer; a right token puts the source back. Eight sources are kept at a time.

## The self-check

The node judges itself and says it in `selfcheck` and `selfcheck_codes`. It never moves anything to do so. The verdict is `fail` when any code of severity `fail` is raised, `warn` when the worst is `warn`, `ok` otherwise (`info` codes do not change it). A code is never reused for another meaning.

| Code | Severity | Raised when |
|---|---|---|
| `FDN-S01` | warn | the node has no token: it refuses every command that moves or changes something |
| `FDN-S02` | fail | the node is in its safe state |
| `FDN-B01` | warn | some slots do not answer |
| `FDN-B02` | fail | no slot answers |
| `FDN-F01` | warn | a feeder holds a fault, is disabled or is in its safe state |
| `FDN-E01` | info | a tape is low or empty |

## The faults of a feeder

A feeder that holds a fault moves nothing until it is acknowledged, and it is acknowledged only when the cause is gone. `FDR-D01` is held by a feeder that had `fault_limit` faults in its last `fault_window` advances; only `reenable=1` clears it.

| Code | Held when |
|---|---|
| `FDR-J01` | the motor stalled against the tape (a jam) |
| `FDR-J02` | the pocket was not found after the advance and its small repeat moves |
| `FDR-T01` | the tape is slack |
| `FDR-T02` | the tape is too tight |
| `FDR-T03` | the tension sensor gives no reading that can be trusted (none since power-up, or three bad ones in a row): the tape is not moved |
| `FDR-F01` | the cover film is not peeled |
| `FDR-L01` | the feeder heard nothing from the node for `link_lost_ms`: it stopped and holds the safe state |
| `FDR-D01` | disabled by too many faults |
| `FDR-P01` | an advance or a retract was stopped after the tape had moved: the whole parts that went by are counted off, and the position of the tape is unknown until a person has looked at it and acknowledged |

## The safe state

* A feeder that has heard the node once and then nothing for `link_lost_ms` stops the tape where it is and holds `FDR-L01`. A feeder disabled by too many faults stays as it is (`FDR-D01`): only `reenable=1` clears it.
* The node sends a heartbeat to all the feeders three times in every `link_lost_ms`, only while it is itself fine.
* A node that has not heard the server (a request with the token) for `server_lost_ms` sends a stop to all, stops the heartbeat (so the feeders go to their safe state a moment later) and refuses to move anything until a person acknowledges it. The server must therefore ask something with the token at least once in that time. The node says it in `server_lost_ms` of `GET /api/status`, so a server does not have to guess it; asking for the status without the token reads it and does not count as the server being heard. It is not `link_lost_ms`, the watch of the feeders over the node. The watch also runs while an advance is waited for (a move cut by it is answered `safe_state`), and it is judged before a request counts, so the order that ends a silence that was already too long is refused.
* A cut bus makes the feeders stop on their own and the node mark the slots offline after `offline_after` exchanges without an answer.

## The physical stop button

`stop_input` is `off` (the default) or `nc`: a normally closed contact from `stop_pin` to ground, read through a pull-up, so a press, a broken wire and an unplugged connector all read as an open loop. A value of `stop_input` that cannot be read counts as `nc`, and `nc` with no pin holds the node stopped.

* An open loop trips at the first reading: the node is safe (`safe_reason` `stop_input`), a stop goes to every feeder, the heartbeat ends (a feeder that missed the stop goes to its safe state after `link_lost_ms`) and no move is accepted. An advance that is being waited for is answered `safe_state`.
* The trip is latched. `POST /api/feeder/ack` (with no `slot`) resets it, and is refused with `stop_pressed` until the loop has been closed for `stop_release_ms`. The feeders that went to their safe state are then acknowledged one by one, as after a lost server.
* The pin is read at the start, before every request, at every turn of the node and while an advance is waited for. It is not a safety system: the cut of the power of the motors must not depend on this node.
* Checked on the simulator only: no board has read this pin.

## The frame `eh3d.feeder/1`

```
0x7E | version (1) | address | command | sequence | length | payload (0 to 32 bytes) | CRC-16 (big endian)
```

The CRC is CRC-16/CCITT-FALSE (polynomial 0x1021, start 0xFFFF) over everything between the start byte and the CRC. Address 0 is the node, 1 to 32 a feeder, 0xFF all of them (never answered). The answer carries the command with the high bit set (0x80); an error is the command 0xFF with a code in the first byte of the payload. A feeder answers an order it already ran (the same sequence number, sent again because the answer was lost) with its status and does not move twice.

| Command | Code | Payload |
|---|---|---|
| PING | 0x01 | none; answered with the status |
| IDENTIFY | 0x02 | none; answered with the firmware version, 3 bytes |
| ADVANCE | 0x03 | pitches, 1 to 8 |
| RETRACT | 0x04 | pitches, 1 to 8 |
| STATUS | 0x05 | none |
| SET_COUNT | 0x06 | the advances left, 2 bytes (0xFFFF: not counted) |
| STOP | 0x07 | none |
| ACK | 0x08 | 1 byte: 1 also re-enables a disabled feeder |
| SET_PITCH | 0x09 | 2, 4, 8, 12 or 16 |
| ASSIGN | 0x0A | 1 byte, the address (1 to 32); sent only to address 0xFE (feeders without an address) and only when `auto_address` is on |
| RELEASE | 0x0B | none; to all, never answered; every feeder stops, forgets its address and waits for a new one (ignored unless `auto_address` is on) |

### Automatic addressing (`auto_address`, off by default; RS-485 and CAN, not I2C)

With the setting on, the feeders start without an address (0xFE) and the node gives 1, 2, 3... in the order of the chain. A line runs from each feeder to the next: only the first feeder without an address whose input is high answers ASSIGN, and its output goes high only after the node has used the new address once (a ping), so the next feeder cannot take the same one when an answer is lost and the order is sent again with the same sequence number. The node sends RELEASE twice, checks that no slot answers, asks again up to three times and gives nothing if some feeder still does. The search stops at the first feeder that does not answer. On CAN a frame to the feeders without an address has the identifier `can_id_base + 33` and the answer `can_id_base + 64`. I2C feeders have their address in their hardware, so the setting is refused there. The line between the feeders is simulated; the wiring is a bench test.

The servo actuator (`core/feeder_servo.hpp`) is a calculation: `servo_deg_per_mm` degrees move the tape one millimetre, the horn stays between `servo_min_deg` and `servo_max_deg`, and an advance longer than one stroke is cut in equal strokes. The machine part sends them to the pin of the servo one after another and counts the advance after the last one.

The status is 6 bytes: the state, the fault, the count (2 bytes), the flags (1 tape, 2 pocket, 4 tension ok, 8 film clear, 16 low) and the pitch.

## The bus under the chain

The frame is the same on the three buses; the setting `bus` says which one the node is wired to, and its own keys give the rate and the addresses. A chain holds up to 32 feeders on any of them. A node whose settings ask for more slots than the bus holds, or whose rate is so slow that the longest frame and its answer do not fit in `reply_timeout_ms`, puts the slots, or the rate, back to the defaults and says which key it refused.

| | RS-485 | CAN | I2C |
|---|---|---|---|
| Settings | `rs485_baud`, `rs485_turnaround_us` | `can_bitrate`, `can_id_base` | `i2c_clock_hz`, `i2c_base_addr`, `i2c_stretch_limit_us` |
| Wiring | one twisted pair, half duplex, a transceiver with a direction line (DE/RE) and a termination at both ends | one twisted pair with the two ends terminated | two lines (clock and data) with pull-ups, short and on one board or one rack |
| Address | the address inside the frame | the identifier: `can_id_base + N` to feeder N, `can_id_base + 64 + N` back, `can_id_base` to all | the 7-bit address `i2c_base_addr + N - 1`, the general call (0) to all |
| Frame on the wire | the whole frame, as it is | cut in pieces of 7 bytes, each in a CAN frame whose first byte says the piece and the count | written whole to the address, then the answer is read |
| Faults the bus can show | a frame lost or damaged, a late answer, a held line, two drivers at once | a lost piece, a frame the hardware sends again, no acknowledgement, arbitration lost | no acknowledgement of the address, a byte not acknowledged, a clock held too long |

A frame that arrives damaged is refused by its CRC on any bus, and the node sends it again `bus_retries` times; a feeder that does not answer `offline_after` times in a row is offline. Everything in this section is checked against the simulator in `core/feeder_transport.hpp`; the rates, the lengths of cable and the number of feeders a real wire holds are listed as bench tests in `HARDWARE.md`.

## The simulator

`core/feeder_sim.hpp` is a chain of feeders on a computer: a tape that moves and is read by sensors, and a bus that can lose or damage frames, with faults that can be switched on (a jam, a tape that ends, a slack or tight tape, a film that is not peeled, a pocket that is off, a feeder that does not answer, a bus that is cut). The random numbers come from a seed, so a run is the same every time. `tests/test_unit.cpp` and `tests/test_node.cpp` run it.
