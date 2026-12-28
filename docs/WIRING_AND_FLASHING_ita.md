# EH3D-NODE-PNP-FEEDER: guida al cablaggio e alla programmazione

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · **Italiano** · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[Manuale utente](USER_MANUAL_ita.md)

> **Nulla di quanto descritto qui è stato provato su una scheda, un modulo o una macchina.** Tutto viene dal codice sorgente, dalle sue impostazioni e dai file pubblicati. Verificare ogni pin con lo schema della scheda e con un multimetro, togliere l'utensile e tenere una mano sull'interruttore generale. Niente di questo è un sistema di sicurezza.

*Traduzione non rivista da un madrelingua; fa fede la pagina inglese.*

La logica del nodo per gli alimentatori a nastro di una pick and place.

## 1. Cosa serve

- Un computer con compilatore C++17 e CMake 3.16 o successivo. Nessun hardware.

## 2. Scheda e alimentazione

**Il firmware di questo nodo contiene solo pannello, rete, configurazione Wi-Fi via USB e aggiornamento firmato ([FIRMWARE.md](FIRMWARE.md)): non aziona alcuna uscita, non legge alcun sensore e non ha mai girato su una scheda.** La scheda è proposta (ESP32-S3-WROOM-1 N16R8, o Waveshare ESP32-S3-ETH con cavo); driver, motori, sensori e alimentatore non sono scelti.

## 3. Cablaggio: ingressi e uscite

Quanto segue è la forma preliminare dell'hardware ([HARDWARE.md](HARDWARE.md)), non uno schema di cablaggio:

| `bus` | Note |
|---|---|
| rs485 | un doppino, half duplex, ricetrasmettitore con DE/RE, terminazione ai due capi |
| can | un doppino, ricetrasmettitore, terminazione ai due capi |
| i2c | clock e dati con pull-up, brevi distanze |

Fino a 32 alimentatori. Con `auto_address` un'altra linea va da un alimentatore al successivo; pin e livelli non sono decisi.

**Pin proposti, non verificati su nessuna scheda.** Sono liberi in entrambi i profili di scheda se non si usano fotocamera né scheda SD. Il firmware non ne configura nessuno.

| Segnale | GPIO |
|---|---|
| RS-485 TX / RX / DE-RE | 17 / 18 / 16 |
| CAN TX / RX | 15 / 21 |
| I2C SDA / SCL | 1 / 2 |
| Linea di indirizzamento (`auto_address`) | 47 |
| Pulsante di arresto (`stop_pin`) | 38 |

## 4. Arresto fisico

- **Pulsante di arresto facoltativo, spento di fabbrica.** `stop_input = nc` e `stop_pin = <GPIO>` (di fabbrica `off` e `-1`). Collegare un contatto normalmente chiuso (NC) tra quel pin e GND; il pin richiede un pull-up (3,3 V). Anello chiuso: il nodo lavora. Pulsante premuto, filo rotto o connettore staccato: il nodo si ferma.
- Allo scatto parte subito un arresto a tutti gli alimentatori, il battito si ferma (gli alimentatori restano nel loro stato sicuro), ogni movimento è rifiutato e l'arresto resta memorizzato. Rilasciare il pulsante non riconosce nulla: tenere chiuso l'anello per `stop_release_ms` (50) e inviare `POST /api/feeder/ack` con il token.
- Con `stop_input = nc` e senza pin il nodo resta fermo. **Mai provato su una scheda, e il firmware non legge ancora alcun pin**; lo ha eseguito solo il simulatore. La prova al banco è F-18 di [HARDWARE.md](HARDWARE.md).
- In una macchina reale l'arresto di emergenza hardware deve interrompere da solo motori, pompa e azionamenti.

## 5. Programmazione del firmware

Non si pubblica alcun binario. Ogni release contiene il codice sorgente: scaricare `eh3d-node-pnp-feeder-<version>-source.zip` e `eh3d-node-pnp-feeder-<version>-source.zip.sha256` dall'ultima release di questo repository.

Verificare il download in PowerShell. I due valori devono essere uguali; altrimenti non usare il file.

```powershell
(Get-FileHash .\eh3d-node-pnp-feeder-*-source.zip -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-feeder-*-source.zip.sha256
```

### Immagini senza marca della scheda e recupero via cavo

L'aggiornamento dal pannello rifiuta ogni immagine che non indica la scheda (`wrong_firmware`). Nessuna versione ha pubblicato un'immagine di questo nodo; un'immagine compilata dal sorgente prima che la marca vi restasse non ce l'ha e viene rifiutata: compila il sorgente attuale. Un nodo con una compilazione precedente si aggiorna come sempre.

Per mettere via cavo qualsiasi immagine su un nodo (una vecchia, o per recuperare un nodo che non si può aggiornare via rete), collega il cavo USB ed esegui questo su quel sorgente (`s3-wifi` per la scheda Wi-Fi; `COM5` è un esempio). Il cavo non controlla la marca. Non provato su una scheda.

```powershell
idf.py -p COM5 -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.board.s3-eth" flash
```

## 6. Primo avvio

Estrarre l'archivio e, nella sua cartella, compilare ed eseguire la logica con il simulatore:

```powershell
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

## 7. Come verificare

`ctest` deve riportare che tutti i test passano. Questo verifica la logica su un computer, nulla dell'hardware. Le prove al banco da fare quando ci sarà l'hardware sono in [HARDWARE.md](HARDWARE.md).

## 8. Cosa non si sa

- La scheda, tutti i pin, le tensioni, i connettori e l'alimentazione.
- I motori, sensori e driver, e quindi ogni valore che ne dipende.
