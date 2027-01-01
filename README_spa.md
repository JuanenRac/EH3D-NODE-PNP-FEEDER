<!-- =============================================================================
EH3D-NODE-PNP-FEEDER
Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>
GPL-3.0-or-later - see LICENSE
============================================================================= -->

<p align="center">
  <img src="images/EH3D_BANNER.svg" alt="EH3D-NODE-PNP-FEEDER banner" width="100%">
</p>

# 🛠️ EH3D-NODE-PNP-FEEDER

<p align="center"><a href="README.md">🇺🇸 English</a> | 🇪🇸 <b>Español</b> | <a href="README_fra.md">🇫🇷 Français</a> | <a href="README_ita.md">🇮🇹 Italiano</a> | <a href="README_deu.md">🇩🇪 Deutsch</a> | <a href="README_zho.md">🇨🇳 中文</a> | <a href="README_jpn.md">🇯🇵 日本語</a> | <a href="README_por.md">🇵🇹 Português</a></p>

### El nodo de los alimentadores de cinta de una máquina pick and place de EH3D: avance, cuenta, atasco y tensión, escrito y probado contra un simulador

<p align="center">
  <img src="https://img.shields.io/badge/License-GPL%203.0--or--later-blue.svg" alt="GPL 3.0 or later">
  <img src="https://img.shields.io/badge/Stack-C%2B%2B17%20%2B%20Python-blue.svg" alt="C++17 and Python">
  <img src="https://img.shields.io/badge/Languages-8-00E5FF.svg" alt="Languages">
  <img src="https://img.shields.io/badge/Tests-235-2EA043.svg" alt="Tests">
  <img src="https://img.shields.io/badge/Version-0.1.0-0f6cbd.svg" alt="Version">
  <img src="https://img.shields.io/badge/Maturity-scaffolding-FFB020.svg" alt="Maturity">
</p>

---

**Comprobación de honestidad - lo que se ejecuta hoy:** un nodo que funciona en simulación: lógica real y probada, con un firmware de panel que se compila pero nunca se ha ejecutado en una placa, y sin hardware. Las reglas del nodo se ejecutan en un ordenador contra un simulador (pasan 235 pruebas), pero nada de esto se ha flasheado ni conectado a un motor, un sensor de cinta o un bus de alimentadores.

---

> **Estado de seguridad (safety) y de seguridad informática:** este nodo no es un sistema de seguridad. Sus bloqueos y su estado seguro son una segunda línea detrás de la parada, los límites y los bloqueos de la máquina y de su controlador, y nunca los sustituyen.

## 📋 De un vistazo

| | |
|---|---|
| Versión | `0.1.0` |
| Madurez | Andamiaje |
| Pruebas | 235 |
| Pila tecnológica | C++17 (host tests), Python 3.10+ |
| En hardware real | Aún no se ha ejecutado en hardware |

**Ir a:** [Resumen](#-resumen) · [Arquitectura](#-arquitectura) · [Inicio rápido](#-inicio-rápido) · [Pruebas](#-pruebas) · [Estructura del repositorio](#-estructura-del-repositorio) · [Proyectos relacionados](#-proyectos-relacionados)

## 🚦 Estado del proyecto

Cada línea es una parte de este repositorio y la luz dice hasta dónde llega hoy. Se escribe con lo que el repositorio puede demostrar (pruebas, compilaciones, ejecuciones), no con lo previsto.

🟢 Hecho y verificado · 🟡 Funciona, con límites conocidos · 🟠 Hecho a medias o sin verificar · 🔴 Sin hacer o sin funcionar

| Área | Estado | Qué significa aquí |
|---|---|---|
| Lógica y simulador | 🟡 | Las reglas del nodo se ejecutan contra un simulador con semilla fija; pasan 235 pruebas en un ordenador. |
| Contrato de red | 🟡 | Las palabras del nodo están en docs/CONTRACT.md y una prueba falla si la página y las respuestas difieren; el plugin del servidor todavía no usa este nodo. |
| Firmware | 🟠 | El firmware (panel web, red, configuración Wi-Fi por USB, actualización firmada y la parte de máquina, apagada hasta que se enciende) compila para el ESP32-S3 y nunca se ha ejecutado en una placa. |
| Hardware real | 🔴 | Nada se ha ejecutado en un motor, un sensor de cinta o un bus de alimentadores. |

## 🎯 Resumen

* **Un nodo, una cadena de alimentadores:** avanza la cinta de cada alimentador un paso de 2, 4, 8, 12 o 16 mm, cuenta las piezas, comprueba el alvéolo, la tensión y la lámina de cubierta, mantiene un fallo si la cinta se atasca y se detiene solo si pierde el nodo o el servidor.
* **Tres buses, una trama:** la misma trama `eh3d.feeder/1` va por RS-485 (con la línea de dirección del transceptor), CAN (en trozos de siete bytes) o I2C (con direcciones de 7 bits), a elegir en `feeder.cfg`, con hasta 32 alimentadores en cualquiera; cada bus se prueba contra un simulador con tramas perdidas, dañadas, tardías y en colisión.

## 🧩 Papel en EH3D

El programa de pick and place planifica los trabajos y dice qué alimentador tiene cada pieza; este nodo será lo que esté detrás de una posición de alimentador cuando se conecte una máquina real. Hoy solo existe como lógica y simulador.

## 🏛️ Arquitectura

<p align="center">
  <img src="images/architecture.svg" alt="Arquitectura de EH3D-NODE-PNP-FEEDER: quién lo usa, qué contiene y de qué depende" width="100%">
</p>

Cómo encajan las partes de este repositorio: quién lo usa, qué contiene y de qué depende. La imagen se dibuja desde `docs/architecture.json` y se comprueba contra el código.

## 🔒 Seguridad y protección

Las reglas de seguridad y de protección de este nodo; la prueba que muestra cada una está nombrada en docs/REQUIREMENTS.md:

* Un nodo sin token rechaza toda petición que mueva o cambie algo; el token nunca se muestra, se reescribe ni se registra.
* Si no se oye al servidor, el nodo pasa solo a un estado seguro y no mueve nada hasta que una persona lo reconoce. El nodo dice cuánto es ese tiempo sin que se lo pregunten: `server_lost_ms` en `GET /api/status`, el valor de sus ajustes.
* Cada límite es un ajuste con un valor por defecto prudente, y un valor erróneo nunca afloja uno: se rechaza y queda el valor por defecto.

## 🔌 Interfaces

El servidor, los programas y los móviles hablan con el nodo por HTTP al modo de los demás nodos de la suite (JSON y un token bearer); el nodo habla con sus alimentadores por RS-485, CAN o I2C (lo elige el ajuste `bus`) con la trama `eh3d.feeder/1`. La página [docs/CONTRACT.md](docs/CONTRACT.md) es el contrato y una prueba la mantiene igual que las respuestas.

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

## ⚙️ Configuración

Cada valor afinado está en `feeder.cfg`; `feeder.cfg.example` los muestra todos con sus valores por defecto y rangos. Un valor fuera de rango, o una clave que nadie conoce, se avisa y queda el valor por defecto.

## 🚀 Inicio rápido

Necesita un compilador de C++17, CMake 3.16 o más reciente y Python 3.10 o más reciente; no hay nada más que instalar.

```bash
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
python -I tools/ci_validate.py
python -I -m unittest discover -s tools -p "test_*.py"
```

## 🧪 Pruebas

235 pruebas: pruebas de C++ en el ordenador con semilla fija (ejecutan el simulador y las palabras de la red y comparan la página del contrato con las respuestas) y pruebas de Python del repositorio. La CI también ejecuta las de C++ con AddressSanitizer y UBSan.

## 🏗️ Compilación y publicación

La versión vive en `eh3d.project.json` y cada versión tiene su entrada en [CHANGELOG.md](CHANGELOG.md). El firmware del panel (ver [docs/FIRMWARE.md](docs/FIRMWARE.md)) se compila con ESP-IDF 5.5.5, también con un flujo que se lanza a mano; las releases desde la 0.0.9 llevan las imágenes de las dos placas, experimentales: nunca probadas en una placa. El software es GPL-3.0-or-later; las piezas mecánicas del nodo se publicarán con CC-BY-SA y su electrónica con CERN-OHL-S (véase [docs/HARDWARE.md](docs/HARDWARE.md)).

## 📂 Estructura del repositorio

<p align="center">
  <img src="images/repository-structure.svg" alt="Estructura del repositorio EH3D-NODE-PNP-FEEDER" width="100%">
</p>

<details>
<summary>Versión en texto del árbol</summary>

```text
EH3D-NODE-PNP-FEEDER/
├── core/
│   ├── feeder_config.hpp cfg_text.hpp                                                                                                       el archivo de ajustes y sus valores seguros
│   ├── feeder_frame.hpp                                                                                                                     la trama del bus de la cadena, con su comprobación
│   ├── feeder_unit.hpp                                                                                                                      lo que hace un alimentador con la cinta
│   ├── feeder_machine.hpp machine_port.hpp motor_uart.hpp feeder_twin.hpp                                                                   la lógica sobre los pines
│   ├── feeder_chain.hpp                                                                                                                     el lado del nodo en la cadena: repeticiones, descubrimiento, avance
│   ├── feeder_transport.hpp                                                                                                                 la trama en RS-485, CAN e I2C: direcciones, trozos, fallos, límites
│   ├── feeder_node.hpp version.hpp                                                                                                          las palabras del nodo en la red
│   ├── feeder_sim.hpp                                                                                                                       una cadena en un ordenador: cinta, sensores, uno de tres buses con fallos
│   └── json.hpp auth.hpp semver.hpp backoff.hpp task_health.hpp stored_load.hpp memory_budget.hpp net_text.hpp node_id.hpp civil_time.hpp   ayudantes simples compartidos por los nodos, iguales gracias a una herramienta
├── main/
│   ├── app_main.cpp web_server.cpp                                                                                                          el firmware del panel y su servidor web
│   ├── network.cpp improv_serial.cpp                                                                                                        la red y la configuración Wi-Fi por USB
│   └── machine_board.cpp                                                                                                                    la parte de máquina en la placa, apagada de serie
├── panel/
│   └── index.html app.js text.js style.css                                                                                                  la página del panel, en ocho idiomas
├── tests/
│   ├── check.hpp CMakeLists.txt                                                                                                             el armazón de las pruebas y cómo se compilan
│   ├── test_frame.cpp                                                                                                                       tramas, comprobación y ruido; el archivo de ajustes
│   ├── test_unit.cpp                                                                                                                        el alimentador sobre una cinta simulada: atascos, tensión, lámina, alvéolos, fallos del bus
│   ├── test_bus.cpp                                                                                                                         los tres buses: ajustes, límites, trozos CAN, direcciones I2C, fallos
│   ├── test_node.cpp                                                                                                                        las palabras de la red, el token, el estado seguro y la página del contrato
│   ├── test_machine.cpp                                                                                                                     la parte de máquina en una placa simulada
│   └── test_port.cpp                                                                                                                        las conexiones del puerto de máquina, sin esperar nunca
├── docs/
│   ├── CONTRACT.md                                                                                                                          lo que dice el nodo en la red (y en la cadena)
│   ├── REQUIREMENTS.md                                                                                                                      cada requisito y la prueba que lo demuestra
│   ├── SCOPE.md STATUS.md NOT_YET.md                                                                                                        para qué sirve, hasta dónde llega, qué espera
│   ├── HARDWARE.md                                                                                                                          piezas preliminares, pruebas en banco y licencias
│   └── architecture.json structure.json                                                                                                     los datos de las dos imágenes
├── tools/                                                                                                                                   la comprobación del repositorio, sus pruebas y las herramientas de las imágenes
├── images/                                                                                                                                  banner y las imágenes de Arquitectura y Estructura del repositorio
├── .github/                                                                                                                                 flujos de CI y del panel, plantillas de issues y pull requests
├── CMakeLists.txt                                                                                                                           la compilación del firmware
├── partitions.csv                                                                                                                           el reparto de la flash
├── sdkconfig.defaults                                                                                                                       ajustes de compilación
├── sdkconfig.board.s3-eth                                                                                                                   placa con cable
├── sdkconfig.board.s3-wifi                                                                                                                  placa Wi-Fi
├── eh3d.project.json                                                                                                                        manifiesto: versión, rol, madurez y comando de compilación
├── feeder.cfg.example                                                                                                                       todos los ajustes con sus valores por defecto y rangos
├── VERSION                                                                                                                                  la versión del repositorio
├── CHANGELOG.md                                                                                                                             qué cambió en cada versión
├── AGENTS.md                                                                                                                                reglas para quien cambie el repositorio
├── test.sh test.bat                                                                                                                         ejecutar las pruebas del ordenador
├── SECURITY.md SUPPORT.md                                                                                                                   cómo informar de una vulnerabilidad y dónde preguntar
└── CONTRIBUTING.md CODE_OF_CONDUCT.md LICENSE                                                                                               cómo contribuir, el código de conducta y la licencia
```

</details>

## 🗺️ Hoja de ruta y límites conocidos

**Límites conocidos hoy**

* La parte de máquina del firmware (`main/machine_board.cpp`) está apagada hasta que se enciende y se nombran pines, y solo ha funcionado contra pines simulados: ningún pin, controlador, motor, sensor o bus se ha probado en una placa; maneja RS-485, CAN o I2C y un motor paso a paso o un servo, todo sin probar; los pines de la guía de cableado son una propuesta. La dirección de un alimentador es su posición, salvo que `auto_address` esté activo: entonces la cadena da 1, 2, 3 en su orden (en una línea simulada; no existe cableado).

**Siguiente**

* Una primera prueba en banco de la parte de máquina con el nodo y un alimentador; después, lo mismo con I2C y con un servo.

## 🌍 Idiomas

El README y los textos existen en inglés, español, francés, italiano, alemán, chino, japonés y portugués de Portugal.

## 🔗 Proyectos relacionados

* [EH3D-PHOENIX-PNP](https://github.com/JuanenRac/EH3D-PHOENIX-PNP): el programa de pick and place que planifica los trabajos y describe este nodo
* [EH3D-SERVER](https://github.com/JuanenRac/EH3D-SERVER): el servidor cuyo plugin de máquinas pick and place estará detrás de este nodo
* [EH3D-COMMON](https://github.com/JuanenRac/EH3D-COMMON): la base de firmware de la que este nodo toma sus ayudantes simples
* [EH3D-NODE-PNP-HEAD](https://github.com/JuanenRac/EH3D-NODE-PNP-HEAD): el nodo del cabezal que recoge y coloca las piezas

## 📚 Documentación

* [Las convenciones de la suite](https://github.com/JuanenRac/EH3D-DOCS/blob/main/docs/CONVENTIONS.md)
* [El contrato del nodo](docs/CONTRACT.md)
* [Requisitos y la prueba de cada uno](docs/REQUIREMENTS.md)
* [Alcance](docs/SCOPE.md), [estado](docs/STATUS.md) y [lo que aún no se ha hecho](docs/NOT_YET.md)
* [Hardware: piezas preliminares, pruebas en banco y licencias](docs/HARDWARE.md)
* [Registro de cambios](CHANGELOG.md)

## 🤝 Contribuir y comunidad

* Antes de una pull request ejecuta `python -I tools/ci_validate.py` y las pruebas de la base: todo debe pasar. Consulta [CONTRIBUTING.md](CONTRIBUTING.md) y el [código de conducta](CODE_OF_CONDUCT.md).
* El README existe en ocho idiomas: un cambio en el texto se hace en los ocho archivos, y las dos imágenes se dibujan a partir de `docs/architecture.json` y `docs/structure.json` con `tools/make_architecture.py` y `tools/make_structure.py`.
* Informa de una vulnerabilidad en privado: [SECURITY.md](SECURITY.md). Preguntas, ideas e informes: electrohobby3d@gmail.com ([SUPPORT.md](SUPPORT.md)).

## 👤 AUTOR

**JuanenRac (Electro Hobby 3D)** · electrohobby3d@gmail.com

## 📜 LICENCIA

Software: GPL-3.0-or-later. Véase [LICENSE](LICENSE). Hardware: las piezas mecánicas irán con CC-BY-SA y la electrónica con CERN-OHL-S (véase [docs/HARDWARE.md](docs/HARDWARE.md)).
