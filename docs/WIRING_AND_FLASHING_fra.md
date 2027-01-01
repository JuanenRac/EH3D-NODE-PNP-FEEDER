# EH3D-NODE-PNP-FEEDER: guide de câblage et de flashage

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · **Français** · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[Manuel d'utilisation](USER_MANUAL_fra.md)

> **Rien de ce qui est décrit ici n'a été essayé sur une carte, un module ou une machine.** Tout vient du code source, de ses réglages et des fichiers publiés. Vérifiez chaque broche avec le schéma de votre carte et un multimètre, retirez l'outil et gardez une main sur l'interrupteur général. Rien de cela n'est un système de sécurité.

*Traduction non relue par un locuteur natif ; la page anglaise fait référence.*

La logique du nœud des distributeurs de bande d'une machine de placement.

## 1. Ce qu'il faut

- Un ordinateur avec un compilateur C++17 et CMake 3.16 ou plus récent. Aucun matériel.

## 2. Carte et alimentation

**Le firmware de ce nœud contient le panneau, le réseau, la configuration Wi-Fi par USB, la mise à jour signée et la partie machine ([FIRMWARE.md](FIRMWARE.md)). La partie machine est éteinte tant qu'elle n'est pas activée, ne pilote que les broches nommées et n'a jamais tourné sur une carte.** La carte est proposée (ESP32-S3-WROOM-1 N16R8, ou Waveshare ESP32-S3-ETH avec câble) ; les pilotes, moteurs, capteurs et l'alimentation ne sont pas choisis.

## 3. Câblage : entrées et sorties

Ce qui suit est la forme préliminaire du matériel ([HARDWARE.md](HARDWARE.md)), pas un schéma de câblage :

| `bus` | Remarques |
|---|---|
| rs485 | une paire torsadée, semi-duplex, émetteur-récepteur avec DE/RE, terminaison aux deux bouts |
| can | une paire torsadée, émetteur-récepteur, terminaison aux deux bouts |
| i2c | horloge et données avec résistances de rappel, courtes distances |

Jusqu'à 32 distributeurs. Avec `auto_address`, une ligne de plus va d'un distributeur au suivant ; sa broche et ses niveaux ne sont pas décidés.

**Broches proposées, vérifiées sur aucune carte.** Elles sont libres dans les deux profils de carte si ni caméra ni carte SD ne sont utilisées. D'origine, le firmware n'en configure aucune : chacune est un réglage de la partie machine.

| Signal | GPIO |
|---|---|
| RS-485 TX / RX / DE-RE | 17 / 18 / 16 |
| CAN TX / RX | 15 / 21 |
| I2C SDA / SCL | 1 / 2 |
| Ligne d'adressage (`auto_address`) | 47 |
| Bouton d'arrêt (`stop_pin`) | 38 |

**Broches proposées pour un alimentateur (`role = feeder`), vérifiées sur aucune carte.** Elles doivent toutes être nommées avant que la partie machine ne commande quoi que ce soit ; avec un moteur pas à pas, la ligne de blocage (`pin_motor_diag`) est obligatoire.

| Signal | GPIO |
|---|---|
| Pas (`pin_step`) | 5 |
| Sens (`pin_dir`) | 6 |
| Validation du pilote (`pin_motor_enable`) | 7 |
| Ligne de blocage du pilote (`pin_motor_diag`) | 8 |
| Ligne série vers le pilote (facultative) (`pin_uart_tx`) | 39 |
| Capteur de tension (GPIO 1 à 10) (`pin_tension`) | 4 |
| Capteur de bande (`pin_tape`) | 40 |
| Capteur d'alvéole (`pin_pocket`) | 41 |
| Capteur du film (`pin_film`) | 42 |
| LED d'identification (facultative) (`pin_led`) | — |
| Adressage entrée / sortie (`auto_address`) (`pin_chain_in` / `pin_chain_out`) | — |
| Signal du servo (à la place du moteur pas à pas) (`pin_servo`) | = `pin_step` |

## 4. Arrêt physique

- **Bouton d'arrêt facultatif, désactivé par défaut.** `stop_input = nc` et `stop_pin = <GPIO>` (`off` et `-1` d'origine). Câblez un contact normalement fermé (NC) entre cette broche et GND ; la broche demande un pull-up (3,3 V). Boucle fermée : le nœud travaille. Bouton enfoncé, fil coupé ou connecteur débranché : le nœud s'arrête.
- Au déclenchement, un arrêt part aussitôt vers tous les alimentateurs, le battement cesse (ils gardent alors leur état sûr), tout mouvement est refusé et l'arrêt reste verrouillé. Relâcher le bouton n'acquitte rien : laissez la boucle fermée pendant `stop_release_ms` (50) puis envoyez `POST /api/feeder/ack` avec le jeton.
- Avec `stop_input = nc` et sans broche, le nœud reste arrêté. **Jamais essayé sur une carte** ; le firmware ne lit la broche que la partie machine activée ; seul le simulateur l'a exécuté. L'essai sur banc est F-18 de [HARDWARE.md](HARDWARE.md).
- Sur une machine réelle, l'arrêt d'urgence matériel doit couper moteurs, pompe et variateurs par lui-même.

## 5. Flashage

Les releases de ce dépôt à partir de la 0.0.9 contiennent des images du firmware. **Elles sont expérimentales : jamais essayées sur une carte.** Téléchargez `eh3d-node-pnp-feeder-<version>-s3-eth-complete.bin` et `eh3d-node-pnp-feeder-<version>-s3-eth-complete.bin.sha256` depuis la dernière release dans un même dossier (`s3-wifi` pour la carte Wi-Fi).

Vérifiez le téléchargement dans PowerShell. Les deux valeurs doivent être égales ; sinon, n'utilisez pas le fichier.

```powershell
(Get-FileHash .\eh3d-node-pnp-feeder-*-s3-eth-complete.bin -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-feeder-*-s3-eth-complete.bin.sha256
```

Branchez la carte avec un câble USB de données et écrivez l'image à l'adresse `0x0` (`COM5` est un exemple). Cela **écrase les réglages et les utilisateurs enregistrés**. Le fichier `-app.bin` ne sert qu'à la mise à jour du firmware depuis le panneau, une fois le nœud en marche.

```powershell
py -m pip install esptool
py -m esptool --chip esp32s3 -p COM5 write_flash 0x0 (Get-Item .\eh3d-node-pnp-feeder-*-s3-eth-complete.bin).FullName
```

### Images sans marque de carte et récupération par câble

La mise à jour depuis le panneau refuse toute image qui n'indique pas sa carte (`wrong_firmware`). Les images des releases portent la marque ; une image compilée à partir des sources avant que la marque y soit conservée n'en a pas et est refusée : utilisez l'image d'une release ou compilez les sources actuelles. Un nœud avec une compilation plus ancienne se met à jour comme d'habitude.

Pour mettre n'importe quelle image sur un nœud par câble (une ancienne, ou pour récupérer un nœud qui ne peut pas être mis à jour par le réseau), branchez le câble USB et lancez ceci sur ces sources (`s3-wifi` pour la carte Wi-Fi ; `COM5` est un exemple). Le câble ne vérifie pas la marque. Non essayé sur une carte.

```powershell
idf.py -p COM5 -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.board.s3-eth" flash
```

## 6. Premier démarrage

Téléchargez le code source de la release (lien « Source code (zip) » de sa page), décompressez-le et, dans son dossier, compilez et exécutez la logique contre le simulateur :

```powershell
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

## 7. Comment vérifier

`ctest` doit indiquer que tous les tests réussissent. Cela vérifie la logique sur un ordinateur, rien du matériel. Les essais au banc à faire quand le matériel existera sont dans [HARDWARE.md](HARDWARE.md).

## 8. Ce qui n'est pas connu

- La carte, toutes les broches, les tensions, les connecteurs et l'alimentation.
- Les moteurs, capteurs et pilotes, et donc toute valeur qui en dépend.
