<!-- =============================================================================
EH3D-NODE-PNP-FEEDER
Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
GPL-3.0-or-later - see LICENSE
============================================================================= -->

<p align="center">
  <img src="images/EH3D_BANNER.svg" alt="EH3D-NODE-PNP-FEEDER banner" width="100%">
</p>

# 🛠️ EH3D-NODE-PNP-FEEDER

<p align="center"><a href="README.md">🇺🇸 English</a> | <a href="README_spa.md">🇪🇸 Español</a> | <a href="README_fra.md">🇫🇷 Français</a> | 🇮🇹 <b>Italiano</b> | <a href="README_deu.md">🇩🇪 Deutsch</a> | <a href="README_zho.md">🇨🇳 中文</a> | <a href="README_jpn.md">🇯🇵 日本語</a> | <a href="README_por.md">🇵🇹 Português</a></p>

### Il nodo degli alimentatori a nastro di una macchina pick and place EH3D: avanzamento, conteggio, controllo di inceppamento e tensione, scritto e provato contro un simulatore

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-blue.svg" alt="GPL 3.0 or later">
  <img src="https://img.shields.io/badge/Stack-C%2B%2B17%20%2B%20Python-blue.svg" alt="C++17 and Python">
  <img src="https://img.shields.io/badge/Languages-8-00E5FF.svg" alt="Languages">
  <img src="https://img.shields.io/badge/Tests-239-2EA043.svg" alt="Tests">
  <img src="https://img.shields.io/badge/Version-0.1.0-0f6cbd.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-scaffolding-FFB020.svg" alt="Maturity">
</p>

---

**Verifica di onestà - cosa funziona oggi:** un nodo che funziona in simulazione: logica reale e provata, con un firmware del pannello che si compila ma non ha mai girato su una scheda, e senza hardware. Le regole del nodo girano su un computer contro un simulatore (239 test superati), ma nulla qui è stato scritto su una scheda o collegato a un motore, un sensore di nastro o un bus di alimentatori.

---

> **Stato di sicurezza funzionale e informatica:** questo nodo non è un sistema di sicurezza. I suoi interblocchi e il suo stato sicuro sono una seconda linea dietro l'arresto, i limiti e gli interblocchi della macchina e del suo controllore, e non li sostituiscono mai.

## 📋 In breve

| | |
|---|---|
| Versione | `0.1.0` |
| Maturità | Impalcatura |
| Test | 239 |
| Stack tecnologico | C++17 (host tests), Python 3.10+ |
| Su hardware reale | Non ancora eseguito su hardware |

**Vai a:** [Panoramica](#-panoramica) · [Architettura](#-architettura) · [Avvio rapido](#-avvio-rapido) · [Test](#-test) · [Struttura del repository](#-struttura-del-repository) · [Progetti correlati](#-progetti-correlati)

## 🚦 Stato del progetto

Ogni riga è una parte di questo repository e il semaforo dice a che punto è oggi. È scritta in base a ciò che il repository può mostrare (test, compilazioni, esecuzioni), non a ciò che è previsto.

🟢 Fatto e verificato · 🟡 Funziona, con limiti noti · 🟠 Fatto a metà o non ancora verificato · 🔴 Non fatto o non funzionante

| Area | Stato | Cosa significa qui |
|---|---|---|
| Logica e simulatore | 🟡 | Le regole del nodo girano contro un simulatore con seme fisso; 239 test superati su un computer. |
| Contratto di rete | 🟡 | Le parole del nodo sono scritte in docs/CONTRACT.md e un test fallisce quando pagina e risposte differiscono; il plugin del server non usa ancora questo nodo. |
| Firmware | 🟠 | Il firmware (pannello web, rete, configurazione Wi-Fi via USB, aggiornamento firmato e la parte macchina, spenta finché non la si accende) si compila per l'ESP32-S3 e non ha mai girato su una scheda. |
| Hardware reale | 🔴 | Nulla è girato su un motore, un sensore di nastro o un bus di alimentatori. |

## 🎯 Panoramica

* **Un nodo, una catena di alimentatori:** fa avanzare il nastro di ogni alimentatore di un passo di 2, 4, 8, 12 o 16 mm, conta i pezzi, controlla la tasca, la tensione e la pellicola di copertura, mantiene un guasto se il nastro si inceppa e si ferma da solo se perde il nodo o il server.
* **Tre bus, un frame:** lo stesso frame `eh3d.feeder/1` passa su RS-485 (con la linea di direzione del transceiver), CAN (in pezzi da sette byte) o I2C (con indirizzi a 7 bit), a scelta in `feeder.cfg`, con fino a 32 alimentatori su ciascuno; ogni bus è provato contro un simulatore con frame persi, danneggiati, in ritardo e in collisione.

## 🧩 Ruolo in EH3D

Il programma di pick and place pianifica i lavori e dice quale alimentatore tiene ogni pezzo; questo nodo sarà ciò che sta dietro una posizione di alimentatore quando verrà collegata una macchina reale. Oggi esiste solo come logica e simulatore.

## 🏛️ Architettura

<p align="center">
  <img src="images/architecture.svg" alt="Architettura di EH3D-NODE-PNP-FEEDER: chi lo usa, che cosa contiene e da che cosa dipende" width="100%">
</p>

Come si incastrano le parti di questo repository: chi lo usa, che cosa contiene e da che cosa dipende. L'immagine è disegnata da `docs/architecture.json` e verificata rispetto al codice.

## 🔒 Sicurezza e protezione

Le regole di sicurezza di questo nodo; il test che mostra ciascuna è nominato in docs/REQUIREMENTS.md:

* Un nodo senza token rifiuta ogni richiesta che muove o cambia qualcosa; il token non viene mai mostrato, riscritto né registrato.
* Se non sente il server, il nodo passa da solo a uno stato sicuro e non muove nulla finché una persona non conferma. Il nodo dice quanto dura questo tempo senza che glielo si chieda: `server_lost_ms` in `GET /api/status`, il valore delle sue impostazioni.
* Ogni limite è un'impostazione con un valore predefinito prudente, e un valore sbagliato non ne allenta mai uno: viene rifiutato e resta il valore predefinito.

## 🔌 Interfacce

Il server, i programmi e i telefoni parlano al nodo via HTTP come gli altri nodi della suite (JSON e un token bearer); il nodo parla ai suoi alimentatori su RS-485, CAN o I2C (lo sceglie l'impostazione `bus`) con il frame `eh3d.feeder/1`. La pagina [docs/CONTRACT.md](docs/CONTRACT.md) è il contratto e un test la tiene uguale alle risposte.

```text
GET  /api/status                         the node and all its feeders (always answered)
GET  /api/feeder?slot=N                  one feeder
POST /api/feeder/advance?slot=N[&count=K]   move the tape K pitches and answer when the move is over
POST /api/feeder/retract?slot=N[&count=K]   the same backwards (off unless the settings allow it)
POST /api/feeder/identify?slot=N         blink and tell the firmware version
POST /api/feeder/count?slot=N&n=K        parts left in the tape
POST /api/feeder/pitch?slot=N&mm=P       2, 4, 8, 12 or 16
POST /api/feeder/ack[?slot=N]            clear a fault that is gone (or the safe state, without a slot)
POST /api/feeder/stop                    stop every feeder
POST /api/discover                       ask every slot who is there
```

## ⚙️ Configurazione

Ogni valore calibrato è in `feeder.cfg`; `feeder.cfg.example` li mostra tutti con valori predefiniti e intervalli. Un valore fuori intervallo, o una chiave sconosciuta, viene segnalato e resta il valore predefinito.

## 🚀 Avvio rapido

Servono un compilatore C++17, CMake 3.16 o successivo e Python 3.10 o successivo; non c'è altro da installare.

```bash
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
python -I tools/ci_validate.py
python -I -m unittest discover -s tools -p "test_*.py"
```

## 🧪 Test

239 test: test C++ su computer con seme fisso (eseguono il simulatore e le parole della rete e confrontano la pagina del contratto con le risposte) e test Python del repository. La CI esegue i test C++ anche con AddressSanitizer e UBSan.

## 🏗️ Compilazione e rilascio

La versione vive in `eh3d.project.json` e ogni versione ha la sua voce in [CHANGELOG.md](CHANGELOG.md). Il firmware del pannello (vedi [docs/FIRMWARE.md](docs/FIRMWARE.md)) si compila con ESP-IDF 5.5.5, anche con un workflow avviato a mano; le release dalla 0.0.9 contengono le immagini di entrambe le schede, sperimentali: mai provate su una scheda. Il software è GPL-3.0-or-later; le parti meccaniche del nodo saranno rilasciate con CC-BY-SA e la sua elettronica con CERN-OHL-S (vedi [docs/HARDWARE.md](docs/HARDWARE.md)).

## 📂 Struttura del repository

<p align="center">
  <img src="images/repository-structure.svg" alt="Struttura del repository EH3D-NODE-PNP-FEEDER" width="100%">
</p>

<details>
<summary>Versione testuale dell'albero</summary>

```text
EH3D-NODE-PNP-FEEDER/
├── core/
│   ├── feeder_config.hpp cfg_text.hpp                                                                                                       il file delle impostazioni e i suoi valori sicuri
│   ├── feeder_frame.hpp                                                                                                                     il frame del bus della catena, con il suo controllo
│   ├── feeder_unit.hpp                                                                                                                      cosa fa un alimentatore con il nastro
│   ├── feeder_machine.hpp machine_port.hpp motor_uart.hpp feeder_twin.hpp                                                                   la logica sui pin
│   ├── feeder_chain.hpp                                                                                                                     il lato nodo della catena: ripetizioni, scoperta, avanzamento
│   ├── feeder_transport.hpp                                                                                                                 il frame su RS-485, CAN e I2C: indirizzi, pezzi, guasti, limiti
│   ├── feeder_node.hpp version.hpp                                                                                                          le parole del nodo sulla rete
│   ├── feeder_sim.hpp                                                                                                                       una catena sul computer: nastro, sensori, uno di tre bus con guasti
│   └── json.hpp auth.hpp semver.hpp backoff.hpp task_health.hpp stored_load.hpp memory_budget.hpp net_text.hpp node_id.hpp civil_time.hpp   aiuti semplici condivisi dai nodi, tenuti uguali da uno strumento
├── main/
│   ├── app_main.cpp web_server.cpp                                                                                                          il firmware del pannello e il suo server web
│   ├── network.cpp improv_serial.cpp                                                                                                        la rete e la configurazione Wi-Fi via USB
│   └── machine_board.cpp                                                                                                                    la parte macchina sulla scheda, spenta di fabbrica
├── panel/
│   └── index.html app.js text.js style.css                                                                                                  la pagina del pannello, in otto lingue
├── tests/
│   ├── check.hpp CMakeLists.txt                                                                                                             la struttura delle prove e come si compilano
│   ├── test_frame.cpp                                                                                                                       frame, controllo e rumore; il file delle impostazioni
│   ├── test_unit.cpp                                                                                                                        l'alimentatore su un nastro simulato: inceppamenti, tensione, pellicola, tasche, guasti del bus
│   ├── test_bus.cpp                                                                                                                         i tre bus: impostazioni, limiti, pezzi CAN, indirizzi I2C, guasti
│   ├── test_node.cpp                                                                                                                        le parole della rete, il token, lo stato sicuro e la pagina del contratto
│   ├── test_machine.cpp                                                                                                                     la parte macchina su una scheda simulata
│   └── test_port.cpp                                                                                                                        le connessioni della porta macchina, senza mai attendere
├── docs/
│   ├── CONTRACT.md                                                                                                                          cosa dice il nodo sulla rete (e sulla catena)
│   ├── REQUIREMENTS.md                                                                                                                      ogni requisito e il test che lo dimostra
│   ├── SCOPE.md STATUS.md NOT_YET.md                                                                                                        a cosa serve, a che punto è, cosa aspetta
│   ├── HARDWARE.md                                                                                                                          parti preliminari, prove al banco e licenze
│   └── architecture.json structure.json                                                                                                     i dati delle due immagini
├── tools/                                                                                                                                   il controllo del repository, i suoi test e gli strumenti delle immagini
├── images/                                                                                                                                  banner e le immagini di Architettura e Struttura del repository
├── .github/                                                                                                                                 workflow di CI e della dashboard, modelli di issue e pull request
├── CMakeLists.txt                                                                                                                           la compilazione
├── partitions.csv                                                                                                                           la mappa della flash
├── sdkconfig.defaults                                                                                                                       impostazioni
├── sdkconfig.board.s3-eth                                                                                                                   scheda con cavo
├── sdkconfig.board.s3-wifi                                                                                                                  scheda Wi-Fi
├── eh3d.project.json                                                                                                                        manifesto: versione, ruolo, maturità e comando di compilazione
├── feeder.cfg.example                                                                                                                       tutte le impostazioni con valori predefiniti e intervalli
├── VERSION                                                                                                                                  la versione del repository
├── CHANGELOG.md                                                                                                                             cosa è cambiato in ogni versione
├── AGENTS.md                                                                                                                                regole per chi modifica il repository
├── test.sh test.bat                                                                                                                         eseguire le prove sul computer
├── SECURITY.md SUPPORT.md                                                                                                                   come segnalare una vulnerabilità e dove chiedere
└── CONTRIBUTING.md CODE_OF_CONDUCT.md LICENSE                                                                                               come contribuire, codice di condotta e licenza
```

</details>

## 🗺️ Roadmap e limiti noti

**Limiti noti oggi**

* La parte macchina del firmware (`main/machine_board.cpp`) è spenta finché non la si accende e si nominano i pin, e ha girato solo con pin simulati: nessun pin, driver, motore, sensore o bus è stato provato su una scheda; comanda RS-485, CAN o I2C e un motore passo-passo o un servo, il tutto mai provato; i pin della guida di cablaggio sono una proposta. L'indirizzo di un alimentatore è la sua posizione, salvo che `auto_address` sia attivo: allora la catena dà 1, 2, 3 nel suo ordine (su una linea simulata; non esiste alcun cablaggio).

**Prossimi passi**

* Una prima prova al banco della parte macchina con il nodo e un alimentatore, poi lo stesso con I2C e con un servo.

## 🌍 Lingue

Il README e i testi esistono in inglese, spagnolo, francese, italiano, tedesco, cinese, giapponese e portoghese europeo.

## 🔗 Progetti correlati

* [EH3D-PHOENIX-PNP](https://github.com/JuanenRac/EH3D-PHOENIX-PNP): il programma di pick and place che pianifica i lavori e descrive questo nodo
* [EH3D-SERVER](https://github.com/JuanenRac/EH3D-SERVER): il server il cui plugin per le macchine pick and place starà dietro questo nodo
* [EH3D-COMMON](https://github.com/JuanenRac/EH3D-COMMON): la base di firmware da cui questo nodo prende gli aiuti semplici
* [EH3D-NODE-PNP-HEAD](https://github.com/JuanenRac/EH3D-NODE-PNP-HEAD): il nodo della testa che preleva e posiziona i pezzi

## 📚 Documentazione

* [Le convenzioni della suite](https://github.com/JuanenRac/EH3D-DOCS/blob/main/docs/CONVENTIONS.md)
* [Il contratto del nodo](docs/CONTRACT.md)
* [Requisiti e il test di ciascuno](docs/REQUIREMENTS.md)
* [Ambito](docs/SCOPE.md), [stato](docs/STATUS.md) e [cosa non è ancora fatto](docs/NOT_YET.md)
* [Hardware: parti preliminari, prove al banco e licenze](docs/HARDWARE.md)
* [Registro delle modifiche](CHANGELOG.md)

## 🤝 Contribuire e comunità

* Prima di una pull request esegui `python -I tools/ci_validate.py` e i test della base: tutto deve passare. Vedi [CONTRIBUTING.md](CONTRIBUTING.md) e il [codice di condotta](CODE_OF_CONDUCT.md).
* Il README esiste in otto lingue: una modifica al testo si fa in tutti e otto i file, e le due immagini sono disegnate da `docs/architecture.json` e `docs/structure.json` con `tools/make_architecture.py` e `tools/make_structure.py`.
* Segnala una vulnerabilità in privato: [SECURITY.md](SECURITY.md). Domande, idee e segnalazioni: electrohobby3d@gmail.com ([SUPPORT.md](SUPPORT.md)).

## 👤 AUTORE

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📜 LICENZA

Software: GPL-3.0-or-later. Vedi [LICENSE](LICENSE). Hardware: le parti meccaniche sono previste con CC-BY-SA e l'elettronica con CERN-OHL-S (vedi [docs/HARDWARE.md](docs/HARDWARE.md)).
