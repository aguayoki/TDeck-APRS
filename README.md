# TDeck-APRS — Hybrid LoRa UHF + APRS-IS Firmware

**English** | [Español](README.es.md)

Modular **Zero-Config** APRS firmware for **LilyGO T-Deck Plus** (ESP32-S3, SX1262 LoRa UHF `70 cm` / `433 MHz`, GPS, touchscreen, trackball, and QWERTY keyboard), paired with an all-in-one **4-view Web Studio** for setup onboarding, device configuration, offline SD map management (`/maps/layers.json`), and USB-C flashing.

* **Latest published pre-release:** `v0.2.0-beta.4` *(previous: `v0.2.0-beta.3`, `v0.2.0-beta.2`, `v0.2.0-beta.1`, `v0.1.0-beta.6`)*
* **Branch `main` (`0.2.0-dev`):** preparing **`v0.2.0-beta.4`** *(EN default `i18n`, configurable beacon fields & dynamic comment budget, responsive Settings text editor with trackball/touch cursor, clean No-SD UX, `?` bot presets for `CA2RXU-15`/`CA3EAP-12`, `CA3AHT-7` field-log fixes, redesigned 4-view Web Studio, and bilingual docs; `v0.3.0` will branch separately)*
* **Web Studio (Wizard + Config + SD Maps + USB Flash):** <https://aguayoki.github.io/TDeck-APRS/>
* **Releases & Binaries:** <https://github.com/aguayoki/TDeck-APRS/releases>
* **Tracking:** [`Issues`](https://github.com/aguayoki/TDeck-APRS/issues) · [`Milestones`](https://github.com/aguayoki/TDeck-APRS/milestones) · [`CHANGELOG.md`](CHANGELOG.md)
* **License:** [`GPL-3.0-or-later`](LICENSE) · Third-party notices: [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md)

---

## Quick Start (No Compiling)

1. You need a **LilyGO T-Deck Plus** (`433 MHz` UHF), a **data USB-C cable**, and **Chrome, Brave, or Edge** *(FAT32 MicroSD optional)*.
2. Open [**https://aguayoki.github.io/TDeck-APRS/**](https://aguayoki.github.io/TDeck-APRS/) (defaults to **EN**, switchable via **EN | es**). Follow **`1. Setup Wizard`** *(5 guided steps)*, or go straight to **`4. USB Flash`**, keep **`0x0 (Full Merged Image)`**, and flash the latest release.
3. Optionally link your FAT32 MicroSD folder and customize settings under **`2. Configuration`** *(7 sections with `?` tooltips and live beacon preview)*: ITU **`70 cm` region** / LoRa frequency (`433.775 MHz` default or custom `420–450 MHz`), ham TX power (`10–22 dBm`), callsign, beacon fields & comment, optional base location *(clearable Maidenhead Grid or map double-click)*, Wi-Fi profiles, and Thunderforest API key *(recommended)*.
4. Save directly to SD with **`Save Config to SD`** / **`Config + 5km Map Pack`** *(writes `/config/tdeck.json`, `/maps/layers.json`, and initial `RGB565` tiles)*, or click **`Download tdeck.json`** to copy later. Manage layers and audit tiles under **`3. SD Maps`**.
5. Insert the MicroSD into the T-Deck and power on *(without SD, configure everything on the device via **Menu → Settings**; **Language / Idioma** is row `0`)*.

> Detailed flashing, bootloader recovery, and troubleshooting guide: **[`docs/en/INSTALL.md`](docs/en/INSTALL.md)**.

---

## Documentation

| Guide | Contents |
| :--- | :--- |
| **[`docs/en/INSTALL.md`](docs/en/INSTALL.md)** | Requirements, USB-C flashing with MD5, 4-view Web Studio onboarding, `default_16MB.csv`, and recovery |
| **[`docs/en/TRANSPORTS.md`](docs/en/TRANSPORTS.md)** | 4 modes (`RF ON`, `HYB RF`, `HYB`, `IS`), top bar, beacon fields & comment budget, `70 cm` regions, ambiguity, and SOS |
| **[`docs/en/MAPS.md`](docs/en/MAPS.md)** | 7 PNG/RGB565 layers, `/maps/layers.json`, OSM `403` filter, 4-view Web Studio, CLI `fetch_tiles.py`, and pin colors |
| **[`docs/en/CONTROLS.md`](docs/en/CONTROLS.md)** | Quick reference for QWERTY keyboard, **`G`** shortcut, `+ NEW` `?` bot presets, responsive Settings editor, trackball, and touch zones |
| **[`docs/en/ARCHITECTURE.md`](docs/en/ARCHITECTURE.md)** | Internals: SX1262/CAD, WX/Mic-E parsers, GNSS+RTC, 5-col TSV, `Strings.h` i18n, No-SD handling, anti-drift & battery filtering |
| **[`docs/en/ROADMAP.md`](docs/en/ROADMAP.md)** | Macro roadmap (`v0.2.0` → `v0.3.0` → `v0.4.0` → `v0.5.0+`) |
| **[`CONTRIBUTING.md`](CONTRIBUTING.md)** | Field-test reporting (`field-report-en.yml` / `field-report.yml`), branching, Milestones, and license |

---

## Build from Source (PlatformIO)

```bash
git clone https://github.com/aguayoki/TDeck-APRS.git
cd TDeck-APRS

# Option A: latest published pre-release
git checkout v0.2.0-beta.4

# Option B: active development on main (0.2.0-dev.*)
# git checkout main

pio run
```

* `scripts/set_version.py` resolves `FW_VERSION` and `ENABLE_AUTO_DEBUG_LOG`: **`ON`** for `-dev` / `-beta`, **`OFF`** for stable or RC tags.
* In trees without `.git` (ZIP/tarball), it uses `include/defaults.h` (verified against the tag by `.github/workflows/release.yml`). Local overrides: `TDECK_FW_VERSION` or `TDECK_AUTO_DEBUG_LOG=0|1`.
* Post-build hook `scripts/merge_bin.py` outputs `.pio/build/<env>/CA3EAP-TDeck-merged.bin` (flash at `0x0`).

---

## Repository Structure

```text
├── .github/
│   ├── ISSUE_TEMPLATE/     # field-report-en.yml & field-report.yml
│   └── workflows/          # pages.yml (Web Studio + latest.json) & release.yml (tag guard)
├── docs/
│   ├── en/                 # English documentation (default)
│   └── es/                 # Documentación en español
├── include/                # defaults.h (neutral, EN default), pin_config.h, custom_characters.h, types.h
├── scripts/                # set_version.py & merge_bin.py
├── src/
│   ├── main.cpp            # Boot, FreeRTOS (Core 0/1), GNSS filter, GPS RTC, speed & battery smoothing
│   ├── core/               # ConfigManager (beacon budget), MessageStore (5-col TSV), AudioManager, DebugLog
│   ├── maps/               # MapManager (layers.json, atomic RGB565, OSM anti-403)
│   ├── radio/              # TransportManager (SX1262, s_netMutex, beacon mask, ambiguity, WX/Mic-E)
│   └── ui/                 # Strings.h (EN/ES flash, 17999 B), UIManager (+ NEW presets + 3x2 cache), UIInput, Views
├── tools/                  # sd_preparer.html (4-view Web Studio EN/ES, 170101 B) & fetch_tiles.py (CLI)
├── CHANGELOG.md
├── CONTRIBUTING.md         # EN (+ CONTRIBUTING.es.md)
├── LICENSE                 # GNU GPL-3.0-or-later
├── README.es.md
└── THIRD_PARTY_NOTICES.md
```

---

## Legal, Maps & RF Compliance

* **Code license:** released under **GNU GPL-3.0-or-later** ([`LICENSE`](LICENSE)). Dependency licenses and reference credits are detailed in [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).
* **Amateur radio use:** this firmware is intended for **licensed amateur radio operators**. Each operator is responsible for complying with local band plans, frequency allocations, and power limits within the hardware capabilities of the device.
* **Map data:** downloaded tiles are not covered by the firmware GPL (`© OpenStreetMap contributors`, `OpenTopoMap`, `Thunderforest`).

## Credits & Acknowledgments

* **Alonso (`CA3AHT`)** – *Beta Tester*: extensive field testing and real-world logs (`CA3AHT-7`) that helped validate and refine `@` (`Sym+P`), USB-C battery calibration, top-bar **TX/ACK** animation, **per-mode SSID**, **`APSPOT`** POTA spots, chat UX, Wi-Fi stability, and in `v0.2.0-beta.4` uncovered the RF `1-in-3` compact-comment perception, `comment[48]` battery clipping, whitespace-only message retries, parked phantom speed/SmartBeaconing bursts, and RF TX battery sag.
* The LoRa APRS community, especially lessons and interoperability patterns inspired by **Ricardo Guzmán (`CE2RXU`)** *(APRS bot active as `CA2RXU-15`, alongside `CA3EAP-12`)*.
