# EH3D-NODE-PNP-FEEDER: Anleitung zum Verdrahten und Flashen

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · **Deutsch** · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[Benutzerhandbuch](USER_MANUAL_deu.md)

> **Nichts, was hier beschrieben ist, wurde an einer Platine, einem Modul oder einer Maschine erprobt.** Alles stammt aus dem Quellcode, seinen Einstellungen und den veröffentlichten Dateien. Jeden Pin mit dem Schaltplan der Platine und einem Messgerät prüfen, das Werkzeug entfernen und eine Hand am Netzschalter halten. Nichts davon ist ein Sicherheitssystem.

*Ohne Prüfung durch Muttersprachler übersetzt; maßgeblich ist die englische Seite.*

Die Logik des Knotens für die Bandzuführungen eines Bestückautomaten.

## 1. Was benötigt wird

- Ein Rechner mit C++17-Compiler und CMake 3.16 oder neuer. Keine Hardware.

## 2. Platine und Versorgung

**Für diesen Knoten gibt es keine Firmware: noch nichts zu flashen und nichts zu verdrahten.** Steuerplatine (vorgesehen ist ein ESP32-S3-Modul), Treiber, Motoren, Sensoren und Netzteil sind nicht gewählt, und es wurde keine Platine gebaut.

## 3. Verdrahtung: Ein- und Ausgänge

Das Folgende ist die vorläufige Form der Hardware ([HARDWARE.md](HARDWARE.md)), kein Verdrahtungsplan:

| `bus` | Hinweise |
|---|---|
| rs485 | ein verdrilltes Paar, Halbduplex, Transceiver mit DE/RE, Abschluss an beiden Enden |
| can | ein verdrilltes Paar, Transceiver, Abschluss an beiden Enden |
| i2c | Takt und Daten mit Pull-ups, kurze Strecken |

Bis zu 32 Zuführungen. Mit `auto_address` läuft eine weitere Leitung von Zuführung zu Zuführung; Pin und Pegel sind nicht festgelegt.

## 4. Physischer Stopp

- **Es ist kein physischer Stoppeingang definiert.** Stoppbefehl und sicherer Zustand sind Software in einem Simulator.
- An einer echten Maschine muss der Hardware-Not-Halt Motoren, Pumpe und Antriebe selbst abschalten.

## 5. Flashen

Es wird kein Binärimage veröffentlicht. Release 0.0.7 enthält den Quellcode: `eh3d-node-pnp-feeder-0.0.7-source.zip` und `eh3d-node-pnp-feeder-0.0.7-source.zip.sha256` aus dem neuesten Release dieses Repositorys laden.

Den Download in PowerShell prüfen. Beide Werte müssen gleich sein, sonst die Datei nicht verwenden.

```powershell
(Get-FileHash .\eh3d-node-pnp-feeder-0.0.7-source.zip -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-feeder-0.0.7-source.zip.sha256
```

## 6. Erster Start

Das Archiv entpacken und in seinem Ordner die Logik gegen den Simulator bauen und ausführen:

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
