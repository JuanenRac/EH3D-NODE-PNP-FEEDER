# The panel firmware

This firmware carries the administration panel and the network of the node. **It drives no pump, valve, motor or sensor and does not run the machine rules of `core/`**, not even against the simulator: the machine part is not written. It builds for the ESP32-S3 with ESP-IDF 5.5.5 (profiles `s3-eth` and `s3-wifi`) and **has never run on a board**.

## What it has

* **Web panel** on port 80 (and HTTPS on 443 with a certificate the node makes for itself), in eight languages: first set-up with the code of the USB console, users (administrator and viewer), network (cable or Wi-Fi, fixed or DHCP address, own access point, search of networks), restart, factory reset and log. The panel answers private networks only, unless `admin_sources` says more.
* **Wi-Fi set-up over USB** with Improv (ESP Web Tools): it takes a network only while the node has no user yet.
* **Recovery:** with no user the node opens the access point `EH3D-SETUP-...` (password: the set-up code); without an address for 90 s it opens it again; holding BOOT for 8 s in the first 30 s after power-up erases settings and users.
* **Signed firmware update** (administrators, System page): the image and its `.sig` of the EH3D release key (`ssh-keygen -Y sign -n eh3d-release`) are sent; the node installs it only when the signature covers it, it is the firmware of this node for this board and its version is newer. An image built for the other board profile is refused by the board mark it carries; an image with no mark (built before the mark was kept in the image) is refused too, and can only be put on a node by cable (see [WIRING_AND_FLASHING.md](WIRING_AND_FLASHING.md)). There is no setting that accepts an unsigned image. A new image that does not confirm itself is rolled back by the boot loader. The public key is in `core/release_sig.hpp`; the private key is not in any repository.
* **Not there:** update from the releases on GitHub (the node does not look for them; an image is uploaded by hand), change of slot from the panel, and the words of `CONTRACT.md` (the machine routes).

## Boards and build

ESP32-S3 with 16 MB of flash, profiles `s3-eth` (W5500, PoE) and `s3-wifi` (`sdkconfig.board.<board>`). Build with ESP-IDF 5.5.5:

```
idf.py -D "SDKCONFIG_DEFAULTS=sdkconfig.defaults;sdkconfig.board.s3-eth" build
```

`firmware-build.yml` (started by hand) builds both profiles and fails when an image does not name its own board or carry the version of `eh3d.project.json`. It keeps one artifact with `eh3d-node-pnp-feeder-<version>-<board>-app.bin` and `-complete.bin`, `SHA256SUMS` and `build-manifest.json`, with a build-provenance attestation. It uses no signing key: the images come out unsigned and are signed outside GitHub before they are released. With `dry_run` off it also prepares a draft release of the unsigned files.

## Flashing and first use

Write the `-complete.bin` image of your board at address `0x0` with `esptool` (see [WIRING_AND_FLASHING.md](WIRING_AND_FLASHING.md)), open the USB console, join the set-up access point, open `http://192.168.4.1/` and give the code of the console; or give the Wi-Fi network from a page with ESP Web Tools before there is a user.

## Files of the shared base

These are copies of `EH3D-COMMON/firmware_base`, changed there and not here: `core/{admin_sources,board_mark,board_s3,config_common,improv,netplan,node_guard,node_settings,web_policy}.hpp`, the `main/` files `api_shared`, `board_ethernet`, `clock_sync`, `entropy`, `log_buffer`, `network`, `node_guard`, `node_store`, `psram_mem`, `task_health`, `tls_cert` (sources and headers), `main/improv_serial.hpp` and `tools/pack_panel.py`. The files of this node are `core/board.hpp`, `core/node_config.hpp`, `main/app_main.cpp`, `core/{ed25519_verify,release_sig,upload_sig,ota_slot}.hpp`, `main/slot_flash.hpp`, `main/web_server.*`, `main/improv_serial.cpp` and `panel/`.

## To check on a board

The set-up over the access point and over USB, a signed update and a refused one, the way back after a bad image, the cable and the Wi-Fi, HTTPS, the BOOT button, a long run and the free memory.

The proposed pins of the machine part are in [WIRING_AND_FLASHING.md](WIRING_AND_FLASHING.md): proposed, not verified on any board, and not configured by this firmware.
