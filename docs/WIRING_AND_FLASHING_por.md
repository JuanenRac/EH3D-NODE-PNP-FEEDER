# EH3D-NODE-PNP-FEEDER: guia de cablagem e gravação

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · [Français](WIRING_AND_FLASHING_fra.md) · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · **Português**

[Manual do utilizador](USER_MANUAL_por.md)

> **Nada do que aqui se descreve foi experimentado numa placa, num módulo ou numa máquina.** Tudo vem do código-fonte, das suas definições e dos ficheiros publicados. Confirme cada pino com o esquema da sua placa e com um multímetro, retire a ferramenta e mantenha uma mão no interruptor geral. Nada disto é um sistema de segurança.

*Tradução sem revisão de um falante nativo; a página em inglês é a referência.*

A lógica do nó dos alimentadores de fita de uma máquina pick and place.

## 1. O que é preciso

- Um computador com compilador C++17 e CMake 3.16 ou posterior. Nenhum hardware.

## 2. Placa e alimentação

**Não há firmware para este nó: ainda não há nada para gravar nem para ligar.** A placa de controlo (prevê-se um módulo ESP32-S3), os controladores, motores, sensores e fonte não estão escolhidos, e nenhuma placa foi construída.

## 3. Cablagem: entradas e saídas

O que se segue é a forma preliminar do hardware ([HARDWARE.md](HARDWARE.md)), não um esquema de cablagem:

| `bus` | Notas |
|---|---|
| rs485 | um par entrançado, semidúplex, transcetor com DE/RE, terminação nas duas pontas |
| can | um par entrançado, transcetor, terminação nas duas pontas |
| i2c | relógio e dados com resistências de pull-up, distâncias curtas |

Até 32 alimentadores. Com `auto_address` há mais uma linha de alimentador em alimentador; o pino e os níveis não estão decididos.

## 4. Paragem física

- **Não está definida nenhuma entrada de paragem física.** O pedido de paragem e o estado seguro são software, executado num simulador.
- Numa máquina real a paragem de emergência física tem de cortar motores, bomba e variadores por si mesma.

## 5. Gravação do firmware

Não se publica nenhum binário. A release 0.0.7 contém o código-fonte: transfira `eh3d-node-pnp-feeder-0.0.7-source.zip` e `eh3d-node-pnp-feeder-0.0.7-source.zip.sha256` da última release deste repositório.

Verifique a transferência no PowerShell. Os dois valores têm de ser iguais; caso contrário não use o ficheiro.

```powershell
(Get-FileHash .\eh3d-node-pnp-feeder-0.0.7-source.zip -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-feeder-0.0.7-source.zip.sha256
```

## 6. Primeiro arranque

Extraia o arquivo e, na sua pasta, compile e execute a lógica contra o simulador:

```powershell
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

## 7. Como verificar

`ctest` deve indicar que todos os testes passam. Isto verifica a lógica num computador, nada do hardware. Os testes de bancada para quando existir hardware estão em [HARDWARE.md](HARDWARE.md).

## 8. O que não se sabe

- A placa, todos os pinos, as tensões, os conectores e a alimentação.
- Os motores, sensores e controladores e, portanto, qualquer valor que deles dependa.
