# EH3D-NODE-PNP-FEEDER: manual do utilizador

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · **Português**

**[Guia de cablagem e gravação](WIRING_AND_FLASHING_por.md)**

A lógica de um nó para os alimentadores de fita de uma máquina pick and place: até 32 alimentadores em cadeia (RS-485, CAN ou I2C). Avança a fita pelo seu passo, conta peças, vigia alvéolo, tensão e película, retém uma falha num encravamento e para se perder o servidor.

Estado: **a parte da máquina só correu no simulador. O firmware tem o painel, a rede, a atualização assinada e a parte da máquina, desligada até ser ligada; nunca correu numa placa e nada foi ligado a motor, sensor ou barramento.**

## Cablagem

**O código define o bus e a trama, não os pinos.** A cablagem abaixo é preliminar e por confirmar.

| `bus` | Ligação | Definições |
|---|---|---|
| rs485 | Um par entrançado, half duplex, transcetor com linha de direção (DE/RE), terminação nas duas pontas. | `rs485_baud`, `rs485_turnaround_us` |
| can | Um par entrançado terminado nas duas pontas. | `can_bitrate`, `can_id_base` |
| i2c | Relógio e dados com pull-ups, curto, numa placa ou bastidor. | `i2c_clock_hz`, `i2c_base_addr`, `i2c_stretch_limit_us` |

Com `auto_address` há outra linha de alimentador para alimentador (só simulada; pino e níveis por decidir). Fonte e motores por escolher.

## Primeira configuração

O firmware pode ser gravado numa placa como diz o [guia de cablagem e gravação](WIRING_AND_FLASHING_por.md); nunca foi executado em nenhuma. O que se executou foi a lógica com o seu simulador, num computador com compilador C++17 e CMake 3.16 ou superior:

```text
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

1. Copie `feeder.cfg.example` para `feeder.cfg`.
2. Defina `token` (8 a 64 caracteres). Sem ele qualquer ordem que mova ou altere é recusada.
3. Defina `bus`, `slots` e `pitch_mm` e depois `POST /api/discover`.
4. Indique a cada alimentador os avanços restantes com `/api/feeder/count`.

## Painel web

O firmware tem um painel web na porta 80 (HTTPS na 443), em oito línguas: primeira configuração, utilizadores, rede, atualização assinada e a parte da máquina (página Sistema). Não há ecrã. Nunca executado numa placa.

Um administrador pode exportar todas as definições para um ficheiro na página Sistema, depois de escrever novamente a palavra-passe (`POST /api/v1/config/export`), e carregar esse ficheiro noutra placa: os valores são propostos na página Rede e no cartão da máquina, e nada é guardado até carregar em **Guardar** nesses sítios. O ficheiro contém palavras-passe e o token.

## Interfaces

Estes pedidos são respondidos pela lógica do nó: no simulador e na parte da máquina do firmware, na porta 8080 (`port`), que nunca foi executada numa placa. Nenhum programa servidor os usa ainda. Uma linha JSON por resposta; token como `Authorization: Bearer`. CONTRACT.md lista todos os campos.

| Pedido | Significado |
|---|---|
| `GET /api/status` | Nó e todos os lugares (sem token). |
| `GET /api/feeder?slot=N` | Um alimentador com a versão. |
| `POST /api/feeder/advance?slot=N[&count=K]` | Avançar 1 a 8 passos. |
| `POST /api/feeder/retract?slot=N[&count=K]` | Recuar; só com `retract_enabled`. |
| `POST /api/feeder/identify?slot=N` | Pisca o LED e dá a versão. |
| `POST /api/feeder/count?slot=N&n=K` | Definir os avanços restantes (0 a 65534). |
| `POST /api/feeder/pitch?slot=N&mm=P` | Definir 2, 4, 8, 12 ou 16 mm parado. |
| `POST /api/feeder/ack[?slot=N[&reenable=1]]` | Limpar uma falha; sem slot, o estado seguro do nó. |
| `POST /api/feeder/stop` | Parar todos os alimentadores. |
| `POST /api/discover` | Voltar a perguntar a todos os lugares. |

Nó e alimentadores falam `eh3d.feeder/1`:

```text
0x7E | version | address | command | sequence | length | payload (0..32) | CRC-16/CCITT-FALSE
```

## Definições

Em `feeder.cfg`; um valor errado é comunicado e fica a predefinição.

| Chave | Predefinição | Significado |
|---|---|---|
| `token` | — | Token de acesso. |
| `port` | `8080` | Porta das ordens da máquina (80 e 443 são do painel). |
| `slots` | `8` | 1 a 32. |
| `pitch_mm` | `4` | Passo predefinido, mm. |
| `actuator / steps_per_mm` | `stepper / 80` | `stepper` ou `servo` (um servo move-se por golpes; nunca experimentado numa placa). |
| `motion_mm_per_s` | `20` | Velocidade da fita. |
| `pocket_check / film_check` | `1 / 1` | Verificar alvéolo e película. |
| `tension_min / tension_max` | `200 / 800` | Banda de tensão, unidades do sensor. |
| `retry_mm / max_retries` | `0.5 / 2` | Pequena repetição quando falta o alvéolo. |
| `low_pockets` | `20` | Avisar nesta contagem. |
| `retract_enabled` | `0` | Permitir recuo. |
| `auto_address` | `0` | Endereços pela ordem da cadeia. |
| `link_lost_ms / server_lost_ms` | `3000 / 15000` | Vigilância do alimentador sobre o nó; do nó sobre o servidor. |
| `advance_timeout_ms` | `5000` | Avanço mais longo. |
| `bus_retries / offline_after / reply_timeout_ms` | `2 / 3 / 20` | Repetições, falhas até offline, tempo de resposta. |
| `fault_window / fault_limit` | `6 / 3` | Falhas na janela que desativam. |
| `open_stop / open_stop_gap_ms` | `1 / 250` | Paragem sem token e o limite. |
| `stop_input / stop_pin / stop_release_ms` | `off / -1 / 50` | Botão de paragem: `off` ou `nc` (um fio partido para), o seu pino e quanto tempo o circuito tem de ficar fechado. |
| `token_brake_tries` | `5` | Tokens errados antes de bloquear. |

## Segurança e comportamento de paragem

- Sem pedido com token durante `server_lost_ms`: o nó para tudo, suspende o batimento e recusa mover até reconhecer.
- Um alimentador que nada ouve durante `link_lost_ms` para e retém `FDR-L01`.
- `stop` atua durante um avanço e por predefinição não precisa de token.
- Um alimentador em falha não move até a causa desaparecer e ser reconhecida; `FDR-D01` precisa de `reenable=1`.
- Botão de paragem opcional (contacto NC, `stop_input = nc` e `stop_pin`, desligado de origem): premir ou um fio partido para de imediato toda a cadeia e fica retida até o circuito fechar e se enviar `POST /api/feeder/ack`. Apenas no simulador: não experimentado numa placa.
- **Não é um sistema de segurança**: a paragem de emergência e os encravamentos da máquina vêm primeiro.

## Códigos de erro

Códigos de autoverificação (em `selfcheck_codes`; o veredicto é `ok`, `warn` ou `fail`):

| Código | Gravidade | Significado |
|---|---|---|
| `FDN-S01` | warn | Sem token. |
| `FDN-S02` | fail | Estado seguro. |
| `FDN-B01` | warn | Alguns lugares calados. |
| `FDN-B02` | fail | Nenhum responde. |
| `FDN-F01` | warn | Um alimentador em falha, desativado ou seguro. |
| `FDN-E01` | info | Fita baixa ou vazia. |

| Código | Significado |
|---|---|
| `FDR-J01` | Motor bloqueado (encravamento). |
| `FDR-J02` | Alvéolo não encontrado após repetições. |
| `FDR-T01` | Fita frouxa. |
| `FDR-T02` | Fita demasiado tensa. |
| `FDR-F01` | Película não retirada. |
| `FDR-L01` | Perdida a ligação ao nó. |
| `FDR-T03` | Não é possível ler o sensor de tensão. |
| `FDR-D01` | Desativado por demasiadas falhas. |
| `FDR-P01` | Um avanço foi interrompido a meio: veja a fita antes de confirmar. |

Recusas dos pedidos:

| Código | Significado |
|---|---|
| `401 unauthorized` | Token em falta ou errado. |
| `429 too_many_attempts / too_many_requests` | Bloqueado após tokens errados, ou paragens muito seguidas. |
| `409 safe_state` | Reconheça primeiro o nó. |
| `busy / fault / empty / tension / disabled` | O estado do alimentador não permite. |
| `stopped / timeout` | Parado, ou não terminou a tempo. |
| `503 offline / no_answer` | O alimentador não responde. |
| `retract_off` | Recuo desligado. |
| `bad_argument / bad_request` | Valor ilegível ou fora do intervalo. |

## Resolução de problemas

| Sintoma | O que verificar ou fazer |
|---|---|
| Todos os lugares offline. | Verificar `bus`, velocidade, terminação, alimentação; `/api/discover`. |
| Muitos `bus_retries`. | Baixar a velocidade, verificar terminação e `reply_timeout_ms`. |
| O nó passa sempre a estado seguro. | Perguntar com token mais vezes do que `server_lost_ms` e reconhecer. |
| Um alimentador continua desativado. | Corrigir a causa e `ack?slot=N&reenable=1`. |
| Uma velocidade ou número de lugares voltou à predefinição. | O bus não suporta ou a trama não cabe em `reply_timeout_ms`. |
| `auto_address` não atribui nada. | Não em I2C; algum alimentador ainda responde após libertar, ou a linha de cadeia está cortada. |

## Limites

- A parte da máquina do firmware está desligada até ser ligada e nunca correu numa placa (sem I2C nem servo); a fita, o ruído e o barramento dos testes são simulados.
- Só fita: sem tabuleiros, tubos ou peças soltas.
- Um bus de cada vez; a correção de recolha não é alimentada por nenhuma câmara.
- HTTP em claro: só rede de oficina.

## Não experimentado em hardware

Nada. Os ensaios de bancada F-01 a F-17 em HARDWARE.md dizem o que executar no primeiro alimentador real.
