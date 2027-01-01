# EH3D-NODE-PNP-FEEDER: Benutzerhandbuch

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · **Deutsch** · [Français](USER_MANUAL_fra.md) · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[Anleitung zum Verdrahten und Flashen](WIRING_AND_FLASHING_deu.md)**

Die Logik eines Knotens für die Gurtzuführer einer Bestückungsmaschine: bis zu 32 Zuführer an einer Kette (RS-485, CAN oder I2C). Er transportiert den Gurt um seinen Schritt, zählt Teile, überwacht Tasche, Spannung und Deckfolie, hält bei Stau einen Fehler und stoppt ohne Server.

Stand: **der Maschinenteil lief nur im Simulator. Die Firmware enthält Panel, Netzwerk, signierte Aktualisierung und den Maschinenteil, der bis zum Einschalten aus ist; sie lief nie auf einer Platine, und nichts war an Motor, Sensor oder Bus angeschlossen.**

## Verdrahtung

**Der Code legt Bus und Rahmen fest, nicht die Pins.** Die Verdrahtung unten ist vorläufig und unbestätigt.

| `bus` | Anschluss | Einstellungen |
|---|---|---|
| rs485 | Ein verdrilltes Paar, halbduplex, Transceiver mit Richtungsleitung (DE/RE), Abschluss an beiden Enden. | `rs485_baud`, `rs485_turnaround_us` |
| can | Ein verdrilltes Paar, beidseitig abgeschlossen. | `can_bitrate`, `can_id_base` |
| i2c | Takt und Daten mit Pull-ups, kurz, auf einer Platine oder einem Rack. | `i2c_clock_hz`, `i2c_base_addr`, `i2c_stretch_limit_us` |

Mit `auto_address` führt eine weitere Leitung von Zuführer zu Zuführer (nur simuliert; Pin und Pegel offen). Netzteil und Motoren sind nicht gewählt.

## Erste Einrichtung

Die Firmware lässt sich nach der [Anleitung zu Verdrahtung und Flashen](WIRING_AND_FLASHING_deu.md) auf eine Platine schreiben; sie ist noch nie auf einer gelaufen. Gelaufen ist die Logik mit ihrem Simulator, auf einem Rechner mit C++17-Compiler und CMake ab 3.16:

```text
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

1. `feeder.cfg.example` nach `feeder.cfg` kopieren.
2. `token` setzen (8 bis 64 Zeichen). Ohne Token wird jeder bewegende oder ändernde Befehl abgelehnt.
3. `bus`, `slots` und `pitch_mm` setzen, dann `POST /api/discover`.
4. Jedem Zuführer mit `/api/feeder/count` die verbleibenden Schritte mitteilen.

## Web-Oberfläche

Die Firmware hat eine Web-Oberfläche auf Port 80 (HTTPS auf 443) in acht Sprachen: Ersteinrichtung, Benutzer, Netzwerk, signiertes Update und der Maschinenteil (Seite System). Einen Bildschirm gibt es nicht. Nie auf einer Platine gelaufen.

Ein Administrator kann auf der Seite System alle Einstellungen in eine Datei exportieren, nachdem er das Passwort erneut eingegeben hat (`POST /api/v1/config/export`), und die Datei auf einer anderen Platine laden: Die Werte werden auf der Seite Netzwerk und in der Maschinenkarte vorgeschlagen, und gespeichert wird erst mit **Speichern** dort. Die Datei enthält Passwörter und das Token.

## Schnittstellen

Diese Anfragen beantwortet die Knotenlogik: im Simulator und im Maschinenteil der Firmware auf Port 8080 (`port`), der nie auf einer Platine gelaufen ist. Noch nutzt sie kein Serverprogramm. Eine JSON-Zeile je Antwort; Token als `Authorization: Bearer`. CONTRACT.md führt alle Felder auf.

| Anfrage | Bedeutung |
|---|---|
| `GET /api/status` | Knoten und alle Plätze (ohne Token). |
| `GET /api/feeder?slot=N` | Ein Zuführer mit Firmwareversion. |
| `POST /api/feeder/advance?slot=N[&count=K]` | 1 bis 8 Schritte vor. |
| `POST /api/feeder/retract?slot=N[&count=K]` | Rückwärts; nur mit `retract_enabled`. |
| `POST /api/feeder/identify?slot=N` | LED blinken, Version melden. |
| `POST /api/feeder/count?slot=N&n=K` | Restschritte setzen (0 bis 65534). |
| `POST /api/feeder/pitch?slot=N&mm=P` | Im Stillstand 2, 4, 8, 12 oder 16 mm setzen. |
| `POST /api/feeder/ack[?slot=N[&reenable=1]]` | Fehler löschen; ohne slot den sicheren Zustand des Knotens. |
| `POST /api/feeder/stop` | Alle Zuführer stoppen. |
| `POST /api/discover` | Alle Plätze neu abfragen. |

Knoten und Zuführer sprechen `eh3d.feeder/1`:

```text
0x7E | version | address | command | sequence | length | payload (0..32) | CRC-16/CCITT-FALSE
```

## Einstellungen

In `feeder.cfg`; ein falscher Wert wird gemeldet, die Vorgabe bleibt.

| Schlüssel | Vorgabe | Bedeutung |
|---|---|---|
| `token` | — | Zugriffstoken. |
| `port` | `8080` | Port der Maschinenbefehle (80 und 443 gehören der Oberfläche). |
| `slots` | `8` | 1 bis 32. |
| `pitch_mm` | `4` | Vorgabeschritt, mm. |
| `actuator / steps_per_mm` | `stepper / 80` | `stepper` oder `servo` (ein Servo fährt in Hüben; nie auf einer Platine erprobt). |
| `motion_mm_per_s` | `20` | Gurtgeschwindigkeit. |
| `pocket_check / film_check` | `1 / 1` | Tasche und Folie prüfen. |
| `tension_min / tension_max` | `200 / 800` | Spannungsband, Sensoreinheiten. |
| `retry_mm / max_retries` | `0.5 / 2` | Kleiner Nachschub, wenn die Tasche fehlt. |
| `low_pockets` | `20` | Bei diesem Stand warnen. |
| `retract_enabled` | `0` | Rückwärts erlauben. |
| `auto_address` | `0` | Adressen nach Reihenfolge der Kette. |
| `link_lost_ms / server_lost_ms` | `3000 / 15000` | Überwachung des Knotens durch den Zuführer; des Servers durch den Knoten. |
| `advance_timeout_ms` | `5000` | Längster Vorschub. |
| `bus_retries / offline_after / reply_timeout_ms` | `2 / 3 / 20` | Wiederholungen, Fehlversuche bis offline, Antwortzeit. |
| `fault_window / fault_limit` | `6 / 3` | Fehler im Fenster, die einen Zuführer sperren. |
| `open_stop / open_stop_gap_ms` | `1 / 250` | Stopp ohne Token und Ratengrenze. |
| `stop_input / stop_pin / stop_release_ms` | `off / -1 / 50` | Stopptaster: `off` oder `nc` (Kabelbruch stoppt), sein Pin und wie lange der Kreis geschlossen bleiben muss. |
| `token_brake_tries` | `5` | Falsche Tokens bis zur Sperre. |

## Sicherheit und Stoppverhalten

- Keine Token-Anfrage für `server_lost_ms`: der Knoten stoppt alle, beendet den Herzschlag und verweigert Bewegungen bis zur Quittierung.
- Ein Zuführer ohne Nachricht für `link_lost_ms` stoppt und hält `FDR-L01`.
- `stop` wirkt auch während eines Vorschubs und braucht ab Werk kein Token.
- Ein fehlerhafter Zuführer bewegt nichts, bis die Ursache weg und quittiert ist; `FDR-D01` braucht `reenable=1`.
- Optionaler Stopptaster (Öffner, `stop_input = nc` und `stop_pin`, ab Werk aus): Drücken oder Kabelbruch stoppt sofort die ganze Kette, verriegelt, bis der Kreis geschlossen ist und `POST /api/feeder/ack` gesendet wird. Nur im Simulator: nicht auf einer Platine erprobt.
- **Kein Sicherheitssystem**: Not-Halt und Verriegelungen der Maschine gehen vor.

## Fehlercodes

Codes der Selbstprüfung (in `selfcheck_codes`; das Urteil ist `ok`, `warn` oder `fail`):

| Code | Schwere | Bedeutung |
|---|---|---|
| `FDN-S01` | warn | Kein Token. |
| `FDN-S02` | fail | Sicherer Zustand. |
| `FDN-B01` | warn | Einige Plätze stumm. |
| `FDN-B02` | fail | Kein Platz antwortet. |
| `FDN-F01` | warn | Ein Zuführer fehlerhaft, gesperrt oder sicher. |
| `FDN-E01` | info | Gurt knapp oder leer. |

| Code | Bedeutung |
|---|---|
| `FDR-J01` | Motor blockiert (Stau). |
| `FDR-J02` | Tasche trotz Wiederholung nicht gefunden. |
| `FDR-T01` | Gurt schlaff. |
| `FDR-T02` | Gurt zu straff. |
| `FDR-F01` | Deckfolie nicht abgezogen. |
| `FDR-L01` | Verbindung zum Knoten verloren. |
| `FDR-T03` | Der Spannungssensor ist nicht lesbar. |
| `FDR-D01` | Wegen zu vieler Fehler gesperrt. |
| `FDR-P01` | Ein Vorschub wurde auf halbem Weg abgebrochen: vor dem Quittieren das Band ansehen. |

Ablehnungen der Anfragen:

| Code | Bedeutung |
|---|---|
| `401 unauthorized` | Token fehlt oder ist falsch. |
| `429 too_many_attempts / too_many_requests` | Nach falschen Tokens gesperrt oder Stopps zu dicht. |
| `409 safe_state` | Zuerst den Knoten quittieren. |
| `busy / fault / empty / tension / disabled` | Der Zustand des Zuführers verbietet es. |
| `stopped / timeout` | Gestoppt oder nicht rechtzeitig fertig. |
| `503 offline / no_answer` | Der Zuführer antwortet nicht. |
| `retract_off` | Rückzug ist aus. |
| `bad_argument / bad_request` | Wert unlesbar oder außerhalb des Bereichs. |

## Fehlersuche

| Symptom | Was prüfen oder tun |
|---|---|
| Alle Plätze offline. | `bus`, Rate, Abschluss, Versorgung prüfen; `/api/discover`. |
| Viele `bus_retries`. | Rate senken, Abschluss und `reply_timeout_ms` prüfen. |
| Knoten geht immer wieder in den sicheren Zustand. | Häufiger als `server_lost_ms` mit Token abfragen, dann quittieren. |
| Zuführer bleibt gesperrt. | Ursache beheben, dann `ack?slot=N&reenable=1`. |
| Rate oder Platzzahl fiel auf die Vorgabe. | Der Bus fasst es nicht oder der Rahmen passt nicht in `reply_timeout_ms`. |
| `auto_address` vergibt nichts. | Nicht bei I2C; ein Zuführer antwortet nach der Freigabe noch, oder die Kettenleitung ist unterbrochen. |

## Grenzen

- Der Maschinenteil der Firmware ist bis zum Einschalten aus und lief nie auf einer Platine (ohne I2C und Servo); Gurt, Rauschen und Bus der Tests sind simuliert.
- Nur Gurtzuführer: keine Trays, Stangen oder lose Teile.
- Ein Bus zugleich; die Korrektur der Aufnahmeposition wird von keiner Kamera gespeist.
- Unverschlüsseltes HTTP: nur Werkstattnetz.

## Nicht an Hardware erprobt

Nichts. Die Werkbanktests F-01 bis F-17 in HARDWARE.md nennen, was am ersten echten Zuführer zu prüfen ist.
