# Third-party inputs and notices

TOTET project licensing is pending an owner decision. The repository carries the source and configuration for reproducible builds.

| Input | Published source and terms |
|---|---|
| ESP-IDF 5.5.0 | [ESP-IDF v5.5](https://github.com/espressif/esp-idf/tree/v5.5). Apache-2.0 with component-specific notices. |
| Arduino-ESP32 2.0.17 | [Arduino-ESP32 2.0.17 source](https://github.com/espressif/arduino-esp32/tree/2.0.17). LGPL-2.1-or-later per PlatformIO package metadata. The SLAVE source and pinned PlatformIO target are included for rebuilding or relinking. |
| ESP-DL, JPEG, UVC, mDNS and quirc | Source revisions and component versions are pinned in the project manifests and lockfile. Release notices include the upstream license texts available for those components. |
| ESPDet-Pico Face 224 | The MASTER inference build embeds the detector from the [ESP-DL human-face model directory](https://github.com/espressif/esp-dl/tree/28b6fa8723f207d9c4e25ad2b4944e25fa905049/models/human_face_detect), under the [model component's MIT notice](https://raw.githubusercontent.com/espressif/esp-dl/28b6fa8723f207d9c4e25ad2b4944e25fa905049/models/human_face_detect/LICENSE). |
| Remaining model files and TinyML samples | [Catalog](AI_MODEL_CATALOG.md) records the upstream origin, revision and checksums. Build and model tools retrieve files from those sources. |
| Windows Camera Bridge | Uses installed Python, pywin32 and FFmpeg DirectShow. The EXE bundles TOTET code, model metadata and the launcher. |

Release artifact checksums are in the release's SHA256SUMS.txt. Dataset assets and original network captures stay in the development environment.
