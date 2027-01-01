# EH3D-NODE-PNP-FEEDER: manuale utente

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · [Français](USER_MANUAL_fra.md) · **Italiano** · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[Guida al cablaggio e alla programmazione](WIRING_AND_FLASHING_ita.md)**

La logica di un nodo per gli alimentatori a nastro di una macchina pick and place: fino a 32 alimentatori in catena (RS-485, CAN o I2C). Avanza il nastro del suo passo, conta i pezzi, sorveglia tasca, tensione e film, trattiene un guasto in caso di inceppamento e si ferma se perde il server.

Stato: **la parte macchina ha funzionato solo nel simulatore. Il firmware contiene pannello, rete, aggiornamento firmato e la parte macchina, spenta finché non la si accende; non ha mai girato su una scheda e nulla è stato collegato a motore, sensore o bus.**

## Cablaggio

**Il codice definisce il bus e la trama, non i pin.** Il cablaggio seguente è preliminare e non confermato.

| `bus` | Collegamento | Impostazioni |
|---|---|---|
| rs485 | Un doppino, half duplex, ricetrasmettitore con linea di direzione (DE/RE), terminazione ai due estremi. | `rs485_baud`, `rs485_turnaround_us` |
| can | Un doppino terminato ai due estremi. | `can_bitrate`, `can_id_base` |
| i2c | Clock e dati con pull-up, corto, su una scheda o un rack. | `i2c_clock_hz`, `i2c_base_addr`, `i2c_stretch_limit_us` |

Con `auto_address` un'altra linea va da alimentatore ad alimentatore (solo simulata; pin e livelli non decisi). Alimentazione e motori non scelti.

## Prima configurazione

Il firmware si può scrivere su una scheda come dice la [guida a cablaggio e scrittura](WIRING_AND_FLASHING_ita.md); non è mai stato eseguito su nessuna. Ciò che è stato eseguito è la logica con il suo simulatore, su un computer con compilatore C++17 e CMake 3.16 o successivo:

```text
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

1. Copiare `feeder.cfg.example` in `feeder.cfg`.
2. Impostare `token` (da 8 a 64 caratteri). Senza, ogni ordine che muove o cambia è rifiutato.
3. Impostare `bus`, `slots` e `pitch_mm`, poi `POST /api/discover`.
4. Comunicare a ogni alimentatore gli avanzamenti rimasti con `/api/feeder/count`.

## Pannello web

Il firmware ha un pannello web sulla porta 80 (HTTPS sulla 443), in otto lingue: prima configurazione, utenti, rete, aggiornamento firmato e la parte macchina (pagina Sistema). Non c'è schermo. Mai eseguito su una scheda.

Un amministratore può esportare tutte le impostazioni in un file dalla pagina Sistema, dopo aver digitato di nuovo la password (`POST /api/v1/config/export`), e caricare quel file su un'altra scheda: i valori vengono proposti nella pagina Rete e nella scheda della macchina, e non si salva nulla finché non si preme **Salva** lì. Il file contiene password e il token.

## Interfacce

A queste richieste risponde la logica del nodo: nel simulatore e nella parte macchina del firmware, sulla porta 8080 (`port`), che non è mai stata eseguita su una scheda. Nessun programma server le usa ancora. Una riga JSON per risposta; token come `Authorization: Bearer`. CONTRACT.md elenca tutti i campi.

| Richiesta | Significato |
|---|---|
| `GET /api/status` | Nodo e tutti i posti (senza token). |
| `GET /api/feeder?slot=N` | Un alimentatore con la versione. |
| `POST /api/feeder/advance?slot=N[&count=K]` | Avanzare da 1 a 8 passi. |
| `POST /api/feeder/retract?slot=N[&count=K]` | Indietro; solo con `retract_enabled`. |
| `POST /api/feeder/identify?slot=N` | Lampeggia il LED e dà la versione. |
| `POST /api/feeder/count?slot=N&n=K` | Impostare gli avanzamenti rimasti (0-65534). |
| `POST /api/feeder/pitch?slot=N&mm=P` | Impostare 2, 4, 8, 12 o 16 mm da fermo. |
| `POST /api/feeder/ack[?slot=N[&reenable=1]]` | Cancellare un guasto; senza slot, lo stato sicuro del nodo. |
| `POST /api/feeder/stop` | Fermare tutti gli alimentatori. |
| `POST /api/discover` | Richiedere di nuovo tutti i posti. |

Nodo e alimentatori parlano `eh3d.feeder/1`:

```text
0x7E | version | address | command | sequence | length | payload (0..32) | CRC-16/CCITT-FALSE
```

## Impostazioni

In `feeder.cfg`; un valore errato è segnalato e resta il predefinito.

| Chiave | Predefinito | Significato |
|---|---|---|
| `token` | — | Token di accesso. |
| `port` | `8080` | Porta degli ordini della macchina (80 e 443 sono del pannello). |
| `slots` | `8` | Da 1 a 32. |
| `pitch_mm` | `4` | Passo predefinito, mm. |
| `actuator / steps_per_mm` | `stepper / 80` | `stepper` o `servo` (un servo si muove a colpi; mai provato su una scheda). |
| `motion_mm_per_s` | `20` | Velocità del nastro. |
| `pocket_check / film_check` | `1 / 1` | Controllare tasca e film. |
| `tension_min / tension_max` | `200 / 800` | Banda di tensione, unità del sensore. |
| `retry_mm / max_retries` | `0.5 / 2` | Piccola ripetizione se manca la tasca. |
| `low_pockets` | `20` | Avvisare a questo conteggio. |
| `retract_enabled` | `0` | Consentire l'indietro. |
| `auto_address` | `0` | Indirizzi secondo l'ordine della catena. |
| `link_lost_ms / server_lost_ms` | `3000 / 15000` | Sorveglianza dell'alimentatore sul nodo; del nodo sul server. |
| `advance_timeout_ms` | `5000` | Avanzamento più lungo. |
| `bus_retries / offline_after / reply_timeout_ms` | `2 / 3 / 20` | Ripetizioni, fallimenti prima di offline, tempo di risposta. |
| `fault_window / fault_limit` | `6 / 3` | Guasti nella finestra che disabilitano. |
| `open_stop / open_stop_gap_ms` | `1 / 250` | Arresto senza token e limite. |
| `stop_input / stop_pin / stop_release_ms` | `off / -1 / 50` | Pulsante di arresto: `off` o `nc` (un filo rotto ferma), il suo pin e per quanto l'anello deve restare chiuso. |
| `token_brake_tries` | `5` | Token errati prima del blocco. |

## Sicurezza e comportamento all'arresto

- Nessuna richiesta con token per `server_lost_ms`: il nodo ferma tutto, sospende il battito e rifiuta movimenti fino al riconoscimento.
- Un alimentatore che non sente nulla per `link_lost_ms` si ferma e trattiene `FDR-L01`.
- `stop` agisce anche durante un avanzamento e di fabbrica non richiede token.
- Un alimentatore guasto non muove finché la causa non sparisce ed è riconosciuta; `FDR-D01` richiede `reenable=1`.
- Pulsante di arresto facoltativo (contatto NC, `stop_input = nc` e `stop_pin`, spento di fabbrica): una pressione o un filo rotto ferma subito tutta la catena e resta memorizzato finché l'anello non è chiuso e non si invia `POST /api/feeder/ack`. Solo simulatore: non provato su scheda.
- **Non è un sistema di sicurezza**: arresto di emergenza e interblocchi della macchina vengono prima.

## Codici di errore

Codici di autodiagnosi (in `selfcheck_codes`; il verdetto è `ok`, `warn` o `fail`):

| Codice | Gravità | Significato |
|---|---|---|
| `FDN-S01` | warn | Nessun token. |
| `FDN-S02` | fail | Stato sicuro. |
| `FDN-B01` | warn | Alcuni posti muti. |
| `FDN-B02` | fail | Nessuno risponde. |
| `FDN-F01` | warn | Un alimentatore guasto, disabilitato o sicuro. |
| `FDN-E01` | info | Nastro scarso o vuoto. |

| Codice | Significato |
|---|---|
| `FDR-J01` | Motore bloccato (inceppamento). |
| `FDR-J02` | Tasca non trovata dopo i tentativi. |
| `FDR-T01` | Nastro lento. |
| `FDR-T02` | Nastro troppo teso. |
| `FDR-F01` | Film non pelato. |
| `FDR-L01` | Perso il collegamento col nodo. |
| `FDR-T03` | Il sensore di tensione non si legge. |
| `FDR-D01` | Disabilitato per troppi guasti. |
| `FDR-P01` | Un avanzamento è stato interrotto a metà: guarda il nastro prima di confermare. |

Rifiuti delle richieste:

| Codice | Significato |
|---|---|
| `401 unauthorized` | Token mancante o errato. |
| `429 too_many_attempts / too_many_requests` | Bloccato dopo token errati, o arresti troppo ravvicinati. |
| `409 safe_state` | Riconoscere prima il nodo. |
| `busy / fault / empty / tension / disabled` | Lo stato dell'alimentatore lo vieta. |
| `stopped / timeout` | Fermato, o non finito in tempo. |
| `503 offline / no_answer` | L'alimentatore non risponde. |
| `retract_off` | Indietro disattivato. |
| `bad_argument / bad_request` | Valore illeggibile o fuori intervallo. |

## Risoluzione dei problemi

| Sintomo | Cosa controllare o fare |
|---|---|
| Tutti i posti offline. | Controllare `bus`, velocità, terminazione, alimentazione; `/api/discover`. |
| Molti `bus_retries`. | Ridurre la velocità, controllare terminazione e `reply_timeout_ms`. |
| Il nodo torna di continuo in stato sicuro. | Interrogare con token più spesso di `server_lost_ms`, poi riconoscere. |
| Un alimentatore resta disabilitato. | Risolvere la causa, poi `ack?slot=N&reenable=1`. |
| Velocità o numero di posti tornato al predefinito. | Il bus non lo regge o la trama non sta in `reply_timeout_ms`. |
| `auto_address` non assegna nulla. | Non su I2C; un alimentatore risponde ancora dopo il rilascio, o la linea di catena è interrotta. |

## Limiti

- La parte macchina del firmware è spenta finché non la si accende e non ha mai girato su una scheda (senza I2C né servo); nastro, rumore e bus delle prove sono simulati.
- Solo nastro: niente vassoi, tubi o sfusi.
- Un bus alla volta; nessuna telecamera alimenta la correzione di presa.
- HTTP in chiaro: solo rete di officina.

## Non provato su hardware

Nulla. Le prove al banco F-01 - F-17 di HARDWARE.md dicono cosa eseguire sul primo alimentatore reale.
