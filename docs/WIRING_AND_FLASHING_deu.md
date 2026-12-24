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

- **Optionaler Stopptaster, ab Werk aus.** `stop_input = nc` und `stop_pin = <GPIO>` (ab Werk `off` und `-1`). Einen Öffner (NC) zwischen diesen Pin und GND schalten; der Pin braucht einen Pull-up (3,3 V). Kreis geschlossen: der Knoten arbeitet. Taster gedrückt, Kabelbruch oder Stecker gezogen: der Knoten stoppt.
- Beim Auslösen geht sofort ein Stopp an alle Zuführer, der Herzschlag endet (die Zuführer halten dann ihren sicheren Zustand), jede Bewegung wird verweigert und der Stopp bleibt verriegelt. Das Loslassen quittiert nichts: den Kreis `stop_release_ms` (50) lang geschlossen lassen und `POST /api/feeder/ack` mit Token senden.
- Mit `stop_input = nc` ohne Pin bleibt der Knoten gestoppt. **Nie auf einer Platine erprobt, und es gibt noch keine Firmware, heute wird also kein Pin gelesen**; nur der Simulator hat es ausgeführt. Der Prüfstandstest ist F-18 in [HARDWARE.md](HARDWARE.md).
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
