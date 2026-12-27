# Third-Party Notices & Attributions — TDeck-APRS

Original **TDeck-APRS** source code is licensed under the **GNU General Public License v3.0 or later (`GPL-3.0-or-later`)** — see [`LICENSE`](LICENSE).

## Firmware Libraries (`.pio/libdeps/`)

| Library | License | Notes |
| :--- | :--- | :--- |
| **`RadioLib`** | `MIT` | `SX1262` LoRa transceiver driver. |
| **`TFT_eSPI`** | `MIT` *(check installed `LICENSE`)* | TFT display & PSRAM sprite rendering. |
| **`PNGdec`** | `Apache-2.0` | `256×256` PNG-to-`RGB565` tile decoding (compatible with `GPL-3.0-or-later`). |
| **`TinyGPSPlus`** | `LGPL-2.1` *(verified during `v0.2.0-beta.3` audit)* | NMEA parsing (compatible with `GPL-3.0-or-later`). |
| **Arduino-ESP32 / ESP-IDF** | `LGPL-2.1` / `Apache-2.0` | ESP32-S3 platform runtime (compatible with `GPL-3.0-or-later`). |

> *Compatibility note:* `GPL-3.0-or-later` is compatible with `MIT`, `BSD`, `LGPL-2.1`, and `Apache-2.0`.

## Reference Projects & Inspiration

* **`LoRa_APRS_Tracker` / `LoRa_APRS_iGate` (Ricardo Guzmán, `CE2RXU`)** (`GPL-3.0`): conceptual reference and LoRa APRS interoperability lessons (`SF12` CAD, course/speed, flight guard, Mic-E, messaging, and iGate compatibility; his APRS bot remains active as `CA2RXU-15`). Using **`GPL-3.0-or-later`** ensures full compliance.

## Map Data & Tile Providers

Downloaded map tiles are **not** covered by `GPL-3.0-or-later`:

* **OpenStreetMap:** `© OpenStreetMap contributors` (subject to `tile.openstreetmap.org` usage policy).
* **OpenTopoMap:** `© OpenStreetMap contributors, SRTM | © OpenTopoMap`.
* **Thunderforest:** `Maps © Thunderforest, Data © OpenStreetMap contributors` (personal API key required).

## Web Tooling (`tools/sd_preparer.html`)

External libraries loaded by `tools/sd_preparer.html` (e.g. `esptool-js`, `Leaflet`) retain their respective upstream licenses (`Apache-2.0` / `MIT` / `BSD-2-Clause`).
