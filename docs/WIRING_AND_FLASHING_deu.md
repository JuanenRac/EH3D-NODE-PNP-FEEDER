# EH3D-NODE-PNP-FEEDER: Anleitung zum Verdrahten und Flashen

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · **Deutsch** · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[Benutzerhandbuch](USER_MANUAL_deu.md)

> **Nichts, was hier beschrieben ist, wurde an einer Platine, einem Modul oder einer Maschine erprobt.** Alles stammt aus dem Quellcode, seinen Einstellungen und den veröffentlichten Dateien. Jeden Pin mit dem Schaltplan der Platine und einem Messgerät prüfen, das Werkzeug entfernen und eine Hand am Netzschalter halten. Nichts davon ist ein Sicherheitssystem.

*Ohne Prüfung durch Muttersprachler übersetzt; maßgeblich ist die englische Seite.*

Die Logik des Knotens für die Bandzuführungen eines Bestückautomaten.

## 1. Was benötigt wird

- Ein Rechner mit C++17-Compiler und CMake 3.16 oder neuer. Keine Hardware.

## 2. Platine und Versorgung

**Die Firmware dieses Knotens enthält Panel, Netzwerk, WLAN-Einrichtung über USB, signierte Aktualisierung und den Maschinenteil ([FIRMWARE.md](FIRMWARE.md)). Der Maschinenteil ist aus, bis er eingeschaltet wird, steuert nur benannte Pins an und lief nie auf einer Platine.** Die Platine ist vorgeschlagen (ESP32-S3-WROOM-1 N16R8 oder Waveshare ESP32-S3-ETH mit Kabel); Treiber, Motoren, Sensoren und Netzteil sind nicht gewählt.

## 3. Verdrahtung: Ein- und Ausgänge

Das Folgende ist die vorläufige Form der Hardware ([HARDWARE.md](HARDWARE.md)), kein Verdrahtungsplan:

| `bus` | Hinweise |
|---|---|
| rs485 | ein verdrilltes Paar, Halbduplex, Transceiver mit DE/RE, Abschluss an beiden Enden |
| can | ein verdrilltes Paar, Transceiver, Abschluss an beiden Enden |
| i2c | Takt und Daten mit Pull-ups, kurze Strecken |

Bis zu 32 Zuführungen. Mit `auto_address` läuft eine weitere Leitung von Zuführung zu Zuführung; Pin und Pegel sind nicht festgelegt.

**Vorgeschlagene Pins, auf keiner Platine geprüft.** Sie sind in beiden Platinenprofilen frei, wenn weder Kamera noch SD-Karte genutzt wird. Ab Werk konfiguriert die Firmware keinen davon: jeder ist eine Einstellung des Maschinenteils.

| Signal | GPIO |
|---|---|
| RS-485 TX / RX / DE-RE | 17 / 18 / 16 |
| CAN TX / RX | 15 / 21 |
| I2C SDA / SCL | 1 / 2 |
| Adressleitung (`auto_address`) | 47 |
| Stopptaster (`stop_pin`) | 38 |

**Vorgeschlagene Pins eines Zuführers (`role = feeder`), auf keiner Platine geprüft.** Alle müssen benannt sein, bevor der Maschinenteil etwas ansteuert; mit Schrittmotor ist die Blockierleitung (`pin_motor_diag`) Pflicht.

| Signal | GPIO |
|---|---|
| Schritt (`pin_step`) | 5 |
| Richtung (`pin_dir`) | 6 |
| Freigabe des Treibers (`pin_motor_enable`) | 7 |
| Blockierleitung des Treibers (`pin_motor_diag`) | 8 |
| Serielle Leitung zum Treiber (optional) (`pin_uart_tx`) | 39 |
| Spannungssensor (GPIO 1 bis 10) (`pin_tension`) | 4 |
| Bandsensor (`pin_tape`) | 40 |
| Taschensensor (`pin_pocket`) | 41 |
| Sensor der Deckfolie (`pin_film`) | 42 |
| Kennungs-LED (optional) (`pin_led`) | — |
| Adressierung Eingang / Ausgang (`auto_address`) (`pin_chain_in` / `pin_chain_out`) | — |
| Servosignal (anstelle des Schrittmotors) (`pin_servo`) | = `pin_step` |

## 4. Physischer Stopp

- **Optionaler Stopptaster, ab Werk aus.** `stop_input = nc` und `stop_pin = <GPIO>` (ab Werk `off` und `-1`). Einen Öffner (NC) zwischen diesen Pin und GND schalten; der Pin braucht einen Pull-up (3,3 V). Kreis geschlossen: der Knoten arbeitet. Taster gedrückt, Kabelbruch oder Stecker gezogen: der Knoten stoppt.
- Beim Auslösen geht sofort ein Stopp an alle Zuführer, der Herzschlag endet (die Zuführer halten dann ihren sicheren Zustand), jede Bewegung wird verweigert und der Stopp bleibt verriegelt. Das Loslassen quittiert nichts: den Kreis `stop_release_ms` (50) lang geschlossen lassen und `POST /api/feeder/ack` mit Token senden.
- Mit `stop_input = nc` ohne Pin bleibt der Knoten gestoppt. **Nie auf einer Platine erprobt**; die Firmware liest den Pin nur bei eingeschaltetem Maschinenteil; nur der Simulator hat es ausgeführt. Der Prüfstandstest ist F-18 in [HARDWARE.md](HARDWARE.md).
- An einer echten Maschine muss der Hardware-Not-Halt Motoren, Pumpe und Antriebe selbst abschalten.

## 5. Flashen

Die Releases dieses Repositorys ab 0.0.9 enthalten Firmware-Abbilder. **Sie sind experimentell: nie an einer Platine erprobt.** Lade `eh3d-node-pnp-feeder-<version>-s3-eth-complete.bin` und `eh3d-node-pnp-feeder-<version>-s3-eth-complete.bin.sha256` aus dem neuesten Release in einen Ordner (`s3-wifi` für die WLAN-Platine).

Den Download in PowerShell prüfen. Beide Werte müssen gleich sein, sonst die Datei nicht verwenden.

```powershell
(Get-FileHash .\eh3d-node-pnp-feeder-*-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-feeder-*-s3-eth-complete.bin.sha256
```

Schließe die Platine mit einem USB-Datenkabel an und schreibe das Abbild an die Adresse `0x0` (`COM5` ist ein Beispiel). Dabei werden **die gespeicherten Einstellungen und Benutzer überschrieben**. Die Datei `-app.bin` ist nur für die Firmware-Aktualisierung im Panel gedacht, wenn der Knoten läuft.

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 (Get-Item .\eh3d-node-pnp-feeder-*-s3-eth-complete.bin).FullName
```

### Abbilder ohne Platinenmarke und Wiederherstellung per Kabel

Die Aktualisierung über das Panel weist jedes Abbild zurück, das seine Platine nicht nennt (`wrong_firmware`). Die Abbilder der Releases tragen die Marke; ein aus dem Quellcode gebautes Abbild von früher, in dem die Marke fehlte, wird abgelehnt: Nimm das Abbild eines Releases oder baue den aktuellen Quellcode. Ein Knoten mit älterem Stand wird wie gewohnt aktualisiert.

Um per Kabel ein beliebiges Abbild aufzuspielen (ein altes, oder um einen Knoten wiederherzustellen, der sich nicht über das Netz aktualisieren lässt), schließe das USB-Kabel an und führe dies im betreffenden Quellcode aus (`s3-wifi` für die WLAN-Platine; `COM5` ist ein Beispiel). Das Kabel prüft die Marke nicht. Nicht an einer Platine erprobt.

```powershell
idf.py -p COM5 -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.board.s3-eth" flash
```

## 6. Erster Start

Den Quellcode des Releases herunterladen (Link „Source code (zip)“ auf seiner Seite), entpacken und in seinem Ordner die Logik gegen den Simulator bauen und ausführen:

```powershell
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

## 7. Prüfen

`ctest` muss melden, dass alle Tests bestanden sind. Das prüft die Logik am Rechner, nichts an der Hardware. Die Tests am Prüfstand, sobald Hardware existiert, stehen in [HARDWARE.md](HARDWARE.md).

## 8. Was nicht bekannt ist

- Platine, alle Pins, Spannungen, Stecker und Versorgung.
- Motoren, Sensoren und Treiber und damit jeder davon abhängige Wert.
