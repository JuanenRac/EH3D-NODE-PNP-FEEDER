# EH3D-NODE-PNP-FEEDER: manuel d'utilisation

[English](USER_MANUAL.md) · [Español](USER_MANUAL_spa.md) · [Deutsch](USER_MANUAL_deu.md) · **Français** · [Italiano](USER_MANUAL_ita.md) · [日本語](USER_MANUAL_jpn.md) · [中文](USER_MANUAL_zho.md) · [Português](USER_MANUAL_por.md)

**[Guide de câblage et de flashage](WIRING_AND_FLASHING_fra.md)**

La logique d'un nœud pour les alimentateurs à bande d'une machine de placement : jusqu'à 32 alimentateurs en chaîne (RS-485, CAN ou I2C). Il avance la bande de son pas, compte les pièces, surveille alvéole, tension et film, retient un défaut au bourrage et s'arrête s'il perd le serveur.

État : **la partie machine n'a fonctionné qu'en simulateur. Le firmware contient le panneau, le réseau, la mise à jour signée et la partie machine, éteinte tant qu'elle n'est pas activée ; il n'a jamais tourné sur une carte et rien n'a été relié à un moteur, un capteur ou un bus.**

## Câblage

**Le code définit le bus et sa trame, pas les broches.** Le câblage ci-dessous est provisoire et non confirmé.

| `bus` | Liaison | Réglages |
|---|---|---|
| rs485 | Une paire torsadée, semi-duplex, émetteur-récepteur avec ligne de direction (DE/RE), terminaison aux deux bouts. | `rs485_baud`, `rs485_turnaround_us` |
| can | Une paire torsadée terminée aux deux bouts. | `can_bitrate`, `can_id_base` |
| i2c | Horloge et données avec pull-ups, court, sur une carte ou un rack. | `i2c_clock_hz`, `i2c_base_addr`, `i2c_stretch_limit_us` |

Avec `auto_address`, une autre ligne va d'alimentateur en alimentateur (simulée seulement ; broche et niveaux non décidés). Alimentation et moteurs non choisis.

## Première mise en service

Le firmware peut être écrit sur une carte comme le dit le [guide de câblage et de flashage](WIRING_AND_FLASHING_fra.md) ; il n'a jamais été exécuté sur aucune. Ce qui a été exécuté est la logique avec son simulateur, sur un ordinateur avec compilateur C++17 et CMake 3.16 ou plus :

```text
cmake -S tests -B build/host
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

1. Copier `feeder.cfg.example` en `feeder.cfg`.
2. Définir `token` (8 à 64 caractères). Sans lui tout ordre qui déplace ou modifie est refusé.
3. Fixer `bus`, `slots` et `pitch_mm`, puis `POST /api/discover`.
4. Indiquer à chaque alimentateur les avances restantes avec `/api/feeder/count`.

## Panneau web

Le firmware a un panneau web sur le port 80 (HTTPS sur le 443), en huit langues : première mise en service, utilisateurs, réseau, mise à jour signée et partie machine (page Système). Il n'y a pas d'écran. Jamais exécuté sur une carte.

Un administrateur peut exporter tous les réglages dans un fichier depuis la page Système, après avoir retapé le mot de passe (`POST /api/v1/config/export`), et charger ce fichier sur une autre carte : ses valeurs sont proposées dans la page Réseau et la carte de la machine, et rien n'est enregistré avant d'appuyer sur **Enregistrer** à ces endroits. Le fichier contient des mots de passe et le jeton.

## Interfaces

La logique du nœud répond à ces requêtes : dans le simulateur et dans la partie machine du firmware, sur le port 8080 (`port`), qui n'a jamais été exécutée sur une carte. Aucun programme serveur ne les utilise encore. Une ligne JSON par réponse ; jeton en `Authorization: Bearer`. CONTRACT.md liste tous les champs.

| Requête | Signification |
|---|---|
| `GET /api/status` | Nœud et toutes les places (sans jeton). |
| `GET /api/feeder?slot=N` | Un alimentateur avec sa version. |
| `POST /api/feeder/advance?slot=N[&count=K]` | Avancer de 1 à 8 pas. |
| `POST /api/feeder/retract?slot=N[&count=K]` | Reculer ; seulement avec `retract_enabled`. |
| `POST /api/feeder/identify?slot=N` | Fait clignoter sa LED et donne sa version. |
| `POST /api/feeder/count?slot=N&n=K` | Fixer les avances restantes (0 à 65534). |
| `POST /api/feeder/pitch?slot=N&mm=P` | Fixer 2, 4, 8, 12 ou 16 mm à l'arrêt. |
| `POST /api/feeder/ack[?slot=N[&reenable=1]]` | Effacer un défaut ; sans slot, l'état sûr du nœud. |
| `POST /api/feeder/stop` | Arrêter tous les alimentateurs. |
| `POST /api/discover` | Réinterroger toutes les places. |

Nœud et alimentateurs parlent `eh3d.feeder/1` :

```text
0x7E | version | address | command | sequence | length | payload (0..32) | CRC-16/CCITT-FALSE
```

## Réglages

Dans `feeder.cfg` ; une valeur fausse est signalée et le défaut reste.

| Clé | Défaut | Signification |
|---|---|---|
| `token` | — | Jeton d'accès. |
| `port` | `8080` | Port des ordres de la machine (80 et 443 sont au panneau). |
| `slots` | `8` | 1 à 32. |
| `pitch_mm` | `4` | Pas par défaut, mm. |
| `actuator / steps_per_mm` | `stepper / 80` | `stepper` ou `servo` (un servo se déplace par coups ; jamais essayé sur une carte). |
| `motion_mm_per_s` | `20` | Vitesse de bande. |
| `pocket_check / film_check` | `1 / 1` | Contrôler alvéole et film. |
| `tension_min / tension_max` | `200 / 800` | Plage de tension, unités du capteur. |
| `retry_mm / max_retries` | `0.5 / 2` | Petite reprise si l'alvéole manque. |
| `low_pockets` | `20` | Alerter à ce compte. |
| `retract_enabled` | `0` | Autoriser le recul. |
| `auto_address` | `0` | Adresses selon l'ordre de la chaîne. |
| `link_lost_ms / server_lost_ms` | `3000 / 15000` | Veille de l'alimentateur sur le nœud ; du nœud sur le serveur. |
| `advance_timeout_ms` | `5000` | Avance la plus longue. |
| `bus_retries / offline_after / reply_timeout_ms` | `2 / 3 / 20` | Répétitions, échecs avant hors ligne, délai de réponse. |
| `fault_window / fault_limit` | `6 / 3` | Défauts dans la fenêtre qui désactivent. |
| `open_stop / open_stop_gap_ms` | `1 / 250` | Arrêt sans jeton et sa cadence. |
| `stop_input / stop_pin / stop_release_ms` | `off / -1 / 50` | Bouton d'arrêt : `off` ou `nc` (un fil coupé arrête), sa broche et la durée de boucle fermée exigée. |
| `token_brake_tries` | `5` | Mauvais jetons avant blocage. |

## Sécurité et comportement à l'arrêt

- Aucune requête avec jeton pendant `server_lost_ms` : le nœud arrête tout, cesse le battement et refuse de bouger jusqu'à acquittement.
- Un alimentateur qui n'entend rien pendant `link_lost_ms` s'arrête et retient `FDR-L01`.
- `stop` agit pendant une avance et ne demande pas de jeton par défaut.
- Un alimentateur en défaut ne bouge pas tant que la cause n'est pas levée et acquittée ; `FDR-D01` exige `reenable=1`.
- Bouton d'arrêt facultatif (contact NC, `stop_input = nc` et `stop_pin`, désactivé par défaut) : un appui ou un fil coupé arrête aussitôt toute la chaîne, verrouillé jusqu'à ce que la boucle soit fermée et `POST /api/feeder/ack` envoyé. Simulateur seulement : non essayé sur une carte.
- **Pas un système de sécurité** : l'arrêt d'urgence et les interverrouillages de la machine priment.

## Codes d'erreur

Codes d'auto-contrôle (dans `selfcheck_codes` ; le verdict est `ok`, `warn` ou `fail`) :

| Code | Gravité | Signification |
|---|---|---|
| `FDN-S01` | warn | Pas de jeton. |
| `FDN-S02` | fail | État sûr. |
| `FDN-B01` | warn | Des places muettes. |
| `FDN-B02` | fail | Aucune ne répond. |
| `FDN-F01` | warn | Un alimentateur en défaut, désactivé ou sûr. |
| `FDN-E01` | info | Bande basse ou vide. |

| Code | Signification |
|---|---|
| `FDR-J01` | Moteur bloqué (bourrage). |
| `FDR-J02` | Alvéole introuvable après reprises. |
| `FDR-T01` | Bande lâche. |
| `FDR-T02` | Bande trop tendue. |
| `FDR-F01` | Film non pelé. |
| `FDR-L01` | Liaison au nœud perdue. |
| `FDR-T03` | Le capteur de tension est illisible. |
| `FDR-D01` | Désactivé après trop de défauts. |
| `FDR-P01` | Une avance a été coupée à mi-course : regardez la bande avant d'acquitter. |

Refus des requêtes :

| Code | Signification |
|---|---|
| `401 unauthorized` | Jeton absent ou faux. |
| `429 too_many_attempts / too_many_requests` | Bloqué après mauvais jetons, ou arrêts trop rapprochés. |
| `409 safe_state` | Acquitter d'abord le nœud. |
| `busy / fault / empty / tension / disabled` | L'état de l'alimentateur l'interdit. |
| `stopped / timeout` | Arrêté, ou pas fini à temps. |
| `503 offline / no_answer` | L'alimentateur ne répond pas. |
| `retract_off` | Recul désactivé. |
| `bad_argument / bad_request` | Valeur illisible ou hors plage. |

## Dépannage

| Symptôme | Que vérifier ou faire |
|---|---|
| Toutes les places hors ligne. | Vérifier `bus`, débit, terminaison, alimentation ; `/api/discover`. |
| Beaucoup de `bus_retries`. | Baisser le débit, vérifier terminaison et `reply_timeout_ms`. |
| Le nœud repasse en état sûr. | Interroger avec jeton plus souvent que `server_lost_ms`, puis acquitter. |
| Un alimentateur reste désactivé. | Corriger la cause puis `ack?slot=N&reenable=1`. |
| Un débit ou un nombre de places est revenu au défaut. | Le bus ne le supporte pas ou la trame ne tient pas dans `reply_timeout_ms`. |
| `auto_address` n'attribue rien. | Pas en I2C ; un alimentateur répond encore après libération, ou la ligne de chaîne est coupée. |

## Limites

- La partie machine du firmware est éteinte tant qu'elle n'est pas activée et n'a jamais tourné sur une carte (sans I2C ni servo) ; la bande, le bruit et le bus des tests sont simulés.
- Bande seulement : ni plateaux, ni tubes, ni vrac.
- Un bus à la fois ; la correction de prise n'est nourrie par aucune caméra.
- HTTP en clair : réseau d'atelier seulement.

## Pas essayé sur du matériel

Rien. Les essais d'établi F-01 à F-17 de HARDWARE.md disent quoi faire sur le premier alimentateur réel.
