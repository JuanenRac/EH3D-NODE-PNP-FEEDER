# EH3D-NODE-PNP-FEEDER: manual de usuario

[English](USER_MANUAL.md) · **Español** · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[Guía de cableado y grabación](WIRING_AND_FLASHING_spa.md)**

La lógica de un nodo para los alimentadores de cinta de una máquina pick and place: hasta 32 alimentadores en cadena (RS-485, CAN o I2C). Avanza la cinta según su paso, cuenta piezas, vigila alveolo, tensión y film, retiene un fallo ante un atasco y para si pierde el servidor.

Estado: **la parte de máquina solo ha funcionado en el simulador. El firmware lleva el panel, la red, la actualización firmada y la parte de máquina, apagada hasta que se enciende; nunca se ha ejecutado en una placa y no se ha conectado ningún motor, sensor ni bus.**

## Cableado

**El código define el bus y su trama, no los pines.** Todo el cableado siguiente es preliminar y sin confirmar.

| `bus` | Conexión | Ajustes |
|---|---|---|
| rs485 | Un par trenzado, semidúplex, transceptor con línea de dirección (DE/RE) y terminación en ambos extremos. | `rs485_baud`, `rs485_turnaround_us` |
| can | Un par trenzado terminado en ambos extremos. | `can_bitrate`, `can_id_base` |
| i2c | Reloj y datos con pull-ups, corto, en una placa o un rack. | `i2c_clock_hz`, `i2c_base_addr`, `i2c_stretch_limit_us` |

Con `auto_address` otra línea va de alimentador a alimentador (solo simulada; pin y niveles sin decidir). Fuente y motores sin elegir.

## Puesta en marcha

El firmware se puede grabar en una placa como dice la [guía de cableado y grabación](WIRING_AND_FLASHING_spa.md); nunca se ha ejecutado en ninguna. Lo que sí se ha ejecutado es la lógica con su simulador, en un ordenador con compilador C++17 y CMake 3.16 o posterior:

```text
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

1. Copie `feeder.cfg.example` a `feeder.cfg`.
2. Ponga `token` (8 a 64 caracteres). Sin él se rechaza toda orden que mueva o cambie algo.
3. Fije `bus`, `slots` y `pitch_mm`, y después `POST /api/discover`.
4. Indique a cada alimentador cuántos avances quedan con `/api/feeder/count`.

## Panel web

El firmware tiene un panel web en el puerto 80 (HTTPS en el 443), en ocho idiomas: primera puesta en marcha, usuarios, red, actualización firmada y la parte de máquina (página Sistema). No hay pantalla. Nunca se ha ejecutado en una placa.

Un administrador puede exportar todos los ajustes a un fichero desde la página Sistema, escribiendo de nuevo la contraseña (`POST /api/v1/config/export`), y cargar ese fichero en otra placa: sus valores se proponen en la página Red y en la tarjeta de la máquina, y no se guarda nada hasta pulsar **Guardar** allí. El fichero lleva contraseñas y el token.

## Interfaces

Estas peticiones las responde la lógica del nodo: en el simulador y en la parte de máquina del firmware, en el puerto 8080 (`port`), que nunca se ha ejecutado en una placa. Ningún programa servidor las usa aún. Una línea JSON por respuesta; token como `Authorization: Bearer`. CONTRACT.md lista todos los campos.

| Petición | Significado |
|---|---|
| `GET /api/status` | Nodo y todas las posiciones (sin token). |
| `GET /api/feeder?slot=N` | Un alimentador con su versión. |
| `POST /api/feeder/advance?slot=N[&count=K]` | Avanzar de 1 a 8 pasos. |
| `POST /api/feeder/retract?slot=N[&count=K]` | Hacia atrás; solo con `retract_enabled`. |
| `POST /api/feeder/identify?slot=N` | Parpadea su LED y da su versión. |
| `POST /api/feeder/count?slot=N&n=K` | Fijar los avances restantes (0 a 65534). |
| `POST /api/feeder/pitch?slot=N&mm=P` | Fijar 2, 4, 8, 12 o 16 mm estando quieto. |
| `POST /api/feeder/ack[?slot=N[&reenable=1]]` | Borrar un fallo; sin slot, el estado seguro del nodo. |
| `POST /api/feeder/stop` | Parar todos los alimentadores. |
| `POST /api/discover` | Preguntar de nuevo a todas las posiciones. |

Nodo y alimentadores hablan `eh3d.feeder/1`:

```text
0x7E | version | address | command | sequence | length | payload (0..32) | CRC-16/CCITT-FALSE
```

## Ajustes

En `feeder.cfg`; un valor erróneo se informa y queda el valor por defecto.

| Clave | Por defecto | Significado |
|---|---|---|
| `token` | — | Token de acceso. |
| `port` | `8080` | Puerto de las órdenes de la máquina (80 y 443 son del panel). |
| `slots` | `8` | 1 a 32. |
| `pitch_mm` | `4` | Paso por defecto, mm. |
| `actuator / steps_per_mm` | `stepper / 80` | `stepper` o `servo` (el servo se mueve a golpes; nunca probado en una placa). |
| `motion_mm_per_s` | `20` | Velocidad de la cinta. |
| `pocket_check / film_check` | `1 / 1` | Comprobar alveolo y film. |
| `tension_min / tension_max` | `200 / 800` | Banda de tensión, unidades del sensor. |
| `retry_mm / max_retries` | `0.5 / 2` | Pequeño movimiento de repetición si falta el alveolo. |
| `low_pockets` | `20` | Avisar con esta cuenta. |
| `retract_enabled` | `0` | Permitir retroceso. |
| `auto_address` | `0` | Direcciones según el orden de la cadena. |
| `link_lost_ms / server_lost_ms` | `3000 / 15000` | Vigilancia del alimentador sobre el nodo; del nodo sobre el servidor. |
| `advance_timeout_ms` | `5000` | Avance más largo. |
| `bus_retries / offline_after / reply_timeout_ms` | `2 / 3 / 20` | Repeticiones, fallos hasta fuera de línea, tiempo de respuesta. |
| `fault_window / fault_limit` | `6 / 3` | Fallos en la ventana que deshabilitan un alimentador. |
| `open_stop / open_stop_gap_ms` | `1 / 250` | Parada sin token y su límite. |
| `stop_input / stop_pin / stop_release_ms` | `off / -1 / 50` | Botón de parada: `off` o `nc` (un cable roto para), su pin y cuánto debe seguir cerrado el lazo. |
| `token_brake_tries` | `5` | Tokens erróneos antes de bloquear un origen. |

## Seguridad y comportamiento de parada

- Sin petición con token durante `server_lost_ms`: el nodo para todo, detiene el latido y rechaza mover hasta reconocer.
- Un alimentador que no oye nada durante `link_lost_ms` se para y retiene `FDR-L01`.
- `stop` funciona durante un avance y por defecto no necesita token.
- Un alimentador en fallo no mueve nada hasta que la causa desaparezca y se reconozca; `FDR-D01` necesita `reenable=1`.
- Botón de parada opcional (contacto NC, `stop_input = nc` y `stop_pin`, desactivado de fábrica): una pulsación o un cable roto para al instante toda la cadena y queda enclavada hasta que el lazo se cierre y se envíe `POST /api/feeder/ack`. Solo en simulador: sin probar en placa.
- **No es un sistema de seguridad**: el paro de emergencia y los enclavamientos de la máquina van primero.

## Códigos de error

Códigos de autocomprobación (en `selfcheck_codes`; el veredicto es `ok`, `warn` o `fail`):

| Código | Gravedad | Significado |
|---|---|---|
| `FDN-S01` | warn | Sin token. |
| `FDN-S02` | fail | Estado seguro. |
| `FDN-B01` | warn | Algunas posiciones no responden. |
| `FDN-B02` | fail | Ninguna responde. |
| `FDN-F01` | warn | Un alimentador en fallo, deshabilitado o seguro. |
| `FDN-E01` | info | Cinta baja o vacía. |

| Código | Significado |
|---|---|
| `FDR-J01` | Motor bloqueado (atasco). |
| `FDR-J02` | Alveolo no encontrado tras reintentos. |
| `FDR-T01` | Cinta floja. |
| `FDR-T02` | Cinta demasiado tensa. |
| `FDR-F01` | Film no retirado. |
| `FDR-L01` | Perdido el enlace con el nodo. |
| `FDR-T03` | No se puede leer el sensor de tensión. |
| `FDR-D01` | Deshabilitado por demasiados fallos. |
| `FDR-P01` | Un avance se cortó a medias: mira la cinta antes de reconocer. |

Rechazos de las peticiones:

| Código | Significado |
|---|---|
| `401 unauthorized` | Falta el token o es erróneo. |
| `429 too_many_attempts / too_many_requests` | Bloqueado por tokens erróneos, o paradas demasiado seguidas. |
| `409 safe_state` | Reconozca antes el nodo. |
| `busy / fault / empty / tension / disabled` | El estado del alimentador lo impide. |
| `stopped / timeout` | Parado, o no terminó a tiempo. |
| `503 offline / no_answer` | El alimentador no responde. |
| `retract_off` | Retroceso desactivado. |
| `bad_argument / bad_request` | Valor ilegible o fuera de rango. |

## Solución de problemas

| Síntoma | Qué revisar o hacer |
|---|---|
| Todas las posiciones fuera de línea. | Revise `bus`, velocidad, terminación y alimentación; `/api/discover`. |
| Muchos `bus_retries`. | Baje la velocidad, revise terminación y `reply_timeout_ms`. |
| El nodo pasa a estado seguro continuamente. | Pregunte con token más a menudo que `server_lost_ms` y reconozca. |
| Un alimentador sigue deshabilitado. | Corrija la causa y `ack?slot=N&reenable=1`. |
| Una velocidad o número de posiciones volvió al valor por defecto. | El bus no lo admite o la trama no cabe en `reply_timeout_ms`. |
| `auto_address` no asigna nada. | No vale en I2C; algún alimentador aún responde tras liberar, o la línea de cadena está cortada. |

## Límites

- La parte de máquina del firmware está apagada hasta que se enciende y nunca se ha ejecutado en una placa (sin I2C ni servo); la cinta, el ruido y el bus de las pruebas son simulados.
- Solo cinta: ni bandejas, tubos ni piezas sueltas.
- Un bus cada vez; la corrección de posición de toma no la alimenta ninguna cámara.
- HTTP en claro: solo red de taller.

## Sin probar en hardware

Nada. Las pruebas de banco F-01 a F-17 de HARDWARE.md dicen qué ejecutar en el primer alimentador real.
