# EH3D-NODE-PNP-FEEDER: guida al cablaggio e alla programmazione

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · **Italiano** · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[Manuale utente](USER_MANUAL_ita.md)

> **Nulla di quanto descritto qui è stato provato su una scheda, un modulo o una macchina.** Tutto viene dal codice sorgente, dalle sue impostazioni e dai file pubblicati. Verificare ogni pin con lo schema della scheda e con un multimetro, togliere l'utensile e tenere una mano sull'interruttore generale. Niente di questo è un sistema di sicurezza.

*Traduzione non rivista da un madrelingua; fa fede la pagina inglese.*

La logica del nodo per gli alimentatori a nastro di una pick and place.

## 1. Cosa serve

- Un computer con compilatore C++17 e CMake 3.16 o successivo. Nessun hardware.

## 2. Scheda e alimentazione

**Non esiste firmware per questo nodo: non c'è ancora nulla da programmare né da cablare.** La scheda di controllo (si prevede un modulo ESP32-S3), i driver, motori, sensori e alimentatore non sono scelti, e nessuna scheda è stata costruita.

## 3. Cablaggio: ingressi e uscite

Quanto segue è la forma preliminare dell'hardware ([HARDWARE.md](HARDWARE.md)), non uno schema di cablaggio:

| `bus` | Note |
|---|---|
| rs485 | un doppino, half duplex, ricetrasmettitore con DE/RE, terminazione ai due capi |
| can | un doppino, ricetrasmettitore, terminazione ai due capi |
| i2c | clock e dati con pull-up, brevi distanze |

Fino a 32 alimentatori. Con `auto_address` un'altra linea va da un alimentatore al successivo; pin e livelli non sono decisi.

## 4. Arresto fisico

- **Pulsante di arresto facoltativo, spento di fabbrica.** `stop_input = nc` e `stop_pin = <GPIO>` (di fabbrica `off` e `-1`). Collegare un contatto normalmente chiuso (NC) tra quel pin e GND; il pin richiede un pull-up (3,3 V). Anello chiuso: il nodo lavora. Pulsante premuto, filo rotto o connettore staccato: il nodo si ferma.
- Allo scatto parte subito un arresto a tutti gli alimentatori, il battito si ferma (gli alimentatori restano nel loro stato sicuro), ogni movimento è rifiutato e l'arresto resta memorizzato. Rilasciare il pulsante non riconosce nulla: tenere chiuso l'anello per `stop_release_ms` (50) e inviare `POST /api/feeder/ack` con il token.
- Con `stop_input = nc` e senza pin il nodo resta fermo. **Mai provato su una scheda, e non c'è ancora firmware, quindi oggi nessun pin viene letto**; lo ha eseguito solo il simulatore. La prova al banco è F-18 di [HARDWARE.md](HARDWARE.md).
- In una macchina reale l'arresto di emergenza hardware deve interrompere da solo motori, pompa e azionamenti.

## 5. Programmazione del firmware

Non si pubblica alcun binario. La release 0.0.7 contiene il codice sorgente: scaricare `eh3d-node-pnp-feeder-0.0.7-source.zip` e `eh3d-node-pnp-feeder-0.0.7-source.zip.sha256` dall'ultima release di questo repository.

Verificare il download in PowerShell. I due valori devono essere uguali; altrimenti non usare il file.

```powershell
(Get-FileHash .\eh3d-node-pnp-feeder-0.0.7-source.zip -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-feeder-0.0.7-source.zip.sha256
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
