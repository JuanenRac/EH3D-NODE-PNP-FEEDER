# EH3D-NODE-PNP-FEEDER: guide de câblage et de flashage

[English](WIRING_AND_FLASHING.md) · [Español](WIRING_AND_FLASHING_spa.md) · [Deutsch](WIRING_AND_FLASHING_deu.md) · **Français** · [Italiano](WIRING_AND_FLASHING_ita.md) · [日本語](WIRING_AND_FLASHING_jpn.md) · [中文](WIRING_AND_FLASHING_zho.md) · [Português](WIRING_AND_FLASHING_por.md)

[Manuel d'utilisation](USER_MANUAL_fra.md)

> **Rien de ce qui est décrit ici n'a été essayé sur une carte, un module ou une machine.** Tout vient du code source, de ses réglages et des fichiers publiés. Vérifiez chaque broche avec le schéma de votre carte et un multimètre, retirez l'outil et gardez une main sur l'interrupteur général. Rien de cela n'est un système de sécurité.

*Traduction non relue par un locuteur natif ; la page anglaise fait référence.*

La logique du nœud des distributeurs de bande d'une machine de placement.

## 1. Ce qu'il faut

- Un ordinateur avec un compilateur C++17 et CMake 3.16 ou plus récent. Aucun matériel.

## 2. Carte et alimentation

**Il n'existe aucun firmware pour ce nœud : rien à flasher ni à câbler pour l'instant.** La carte de commande (un module ESP32-S3 est prévu), les pilotes, moteurs, capteurs et l'alimentation ne sont pas choisis, et aucune carte n'a été construite.

## 3. Câblage : entrées et sorties

Ce qui suit est la forme préliminaire du matériel ([HARDWARE.md](HARDWARE.md)), pas un schéma de câblage :

| `bus` | Remarques |
|---|---|
| rs485 | une paire torsadée, semi-duplex, émetteur-récepteur avec DE/RE, terminaison aux deux bouts |
| can | une paire torsadée, émetteur-récepteur, terminaison aux deux bouts |
| i2c | horloge et données avec résistances de rappel, courtes distances |

Jusqu'à 32 distributeurs. Avec `auto_address`, une ligne de plus va d'un distributeur au suivant ; sa broche et ses niveaux ne sont pas décidés.

## 4. Arrêt physique

- **Bouton d'arrêt facultatif, désactivé par défaut.** `stop_input = nc` et `stop_pin = <GPIO>` (`off` et `-1` d'origine). Câblez un contact normalement fermé (NC) entre cette broche et GND ; la broche demande un pull-up (3,3 V). Boucle fermée : le nœud travaille. Bouton enfoncé, fil coupé ou connecteur débranché : le nœud s'arrête.
- Au déclenchement, un arrêt part aussitôt vers tous les alimentateurs, le battement cesse (ils gardent alors leur état sûr), tout mouvement est refusé et l'arrêt reste verrouillé. Relâcher le bouton n'acquitte rien : laissez la boucle fermée pendant `stop_release_ms` (50) puis envoyez `POST /api/feeder/ack` avec le jeton.
- Avec `stop_input = nc` et sans broche, le nœud reste arrêté. **Jamais essayé sur une carte, et il n'y a pas encore de firmware : aucune broche n'est lue aujourd'hui** ; seul le simulateur l'a exécuté. L'essai sur banc est F-18 de [HARDWARE.md](HARDWARE.md).
- Sur une machine réelle, l'arrêt d'urgence matériel doit couper moteurs, pompe et variateurs par lui-même.

## 5. Flashage

Aucun binaire n'est publié. La release 0.0.7 contient le code source : téléchargez `eh3d-node-pnp-feeder-0.0.7-source.zip` et `eh3d-node-pnp-feeder-0.0.7-source.zip.sha256` depuis la dernière release de ce dépôt.

Vérifiez le téléchargement dans PowerShell. Les deux valeurs doivent être égales ; sinon, n'utilisez pas le fichier.

```powershell
(Get-FileHash .\eh3d-node-pnp-feeder-0.0.7-source.zip -Algorithm SHA256).Hash.ToLower()
Get-Content .\eh3d-node-pnp-feeder-0.0.7-source.zip.sha256
```

## 6. Premier démarrage

Décompressez l'archive et, dans son dossier, compilez et exécutez la logique contre le simulateur :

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
