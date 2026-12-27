# Offline Tactical Map & Layers — TDeck-APRS

[← Back to `README.md`](../../README.md) · [Español](../es/MAPS.md)

PSRAM-accelerated rendering (`320×240`) with a **`3×2` cache** (`6` PSRAM slots covering the `320×180 px` viewport with no side bars) and **7 PNG `256×256` layers** stored as native **`RGB565`** (`131072 B` per tile) in separate MicroSD folders:

| ID (`layers.json`) | HUD | SD Folder | Provider | API Key | Recommended offline preload |
| :--- | :--- | :--- | :--- | :---: | :--- |
| `osm` | `OSM` | `/maps/osm` | Classic OpenStreetMap | No | **Automatic download from the T-Deck over Wi-Fi only** |
| `topo` | `TOPO` | `/maps/topo` | OpenTopoMap | No | T-Deck, Web Studio, or CLI (`1` thread, `>= 0.5 s` delay) |
| `tf_outdoors` | `OUTD` | `/maps/tf_outdoors` | Thunderforest Outdoors | Yes | **Recommended** (trails/contours, great for Walk) |
| `tf_atlas` | `ATLS` | `/maps/tf_atlas` | Thunderforest Atlas | Yes | **Recommended** (urban/streets, OSM alternative) |
| `tf_cycle` | `CYCL` | `/maps/tf_cycle` | Thunderforest OpenCycleMap | Yes | **Recommended** (cycleways, great for Bike) |
| `tf_transport` | `TRNS` | `/maps/tf_transport` | Thunderforest Transport | Yes | **Recommended** (roads/transit, great for Drive) |
| `tf_landscape` | `LAND` | `/maps/tf_landscape` | Thunderforest Landscape | Yes | **Recommended** (clean terrain) |

> **Recommendation:** use **Thunderforest** as your primary SD map provider (free key from `thunderforest.com`, stored in `/config/tdeck.json` and `/maps/apikey.txt`). It supports fast multi-threaded downloads and optional auto-switching by operating mode (`autoByMode`).
>
> **Classic OpenStreetMap (`/maps/osm`):** due to volunteer tile server usage policies on `tile.openstreetmap.org`, bulk downloads from browsers or external scripts return `"403 Access blocked"` images even with HTTP `200`. `/maps/osm` is therefore **downloaded automatically only from the T-Deck over Wi-Fi** (using `X-Blocked` header checks, `RGB565` anti-403 detection, `10 min` cooldown, and `User-Agent: TDeck-APRS/2.0 (Amateur Radio APRS Tracker; github.com/aguayoki/TDeck-APRS)`).

*(Without `/maps/layers.json`, defaults are `osm`, `topo`, and `tf_outdoors`. Without a MicroSD card, the Map screen displays **`Map needs SD card (FAT32)`** and skips tile fetches. Auto-prefetch is also skipped while position remains at `0,0`.)*

---

## 4-View Web Studio (`tools/sd_preparer.html`)

Open in **Google Chrome, Brave, or Edge** *(fully bilingual **EN/ES**, defaulting to **EN**; toggle **EN | es** top-right)*:

* **`1. Setup Wizard`:** inline 5-step onboarding *(no popup modal)* comparing no-SD vs. FAT32 MicroSD use, linking to USB-C flashing, radio & beacon live preview, optional clearable Maidenhead Grid, and direct SD save or **`Download tdeck.json`**.
* **`2. Configuration`:** 2-column form with sticky section nav (`7` sections), `?` tooltips on technical settings, neutral `0000.00N/00000.00E` preview when base location is unset, live triple beacon preview (**RF Full**, **RF Compact**, **APRS-IS**, **Other T-Deck**, bytes & `SF12` airtime), and sticky save bar (`Download tdeck.json`, `Save Config to SD`, `Config + 5km Map Pack`). Uses neutral browser storage keys (`tdeck_aprs_cfg`, `tdeck_aprs_layers`, `tdeck_aprs_lang`, auto-reading legacy `3eap_tdeck_*`).
* **`3. SD Maps`** *(sole split-screen Leaflet view, auto-resizing with `map.invalidateSize()`)*: manage `/maps/layers.json` (autosaved, optional per-mode layers), double-click base picker, RGB565 tile inspector, batch download for **Thunderforest** and **OpenTopoMap** *(auto-stops on `HTTP 403`, `429`, `X-Blocked`, or 5 consecutive errors)*, and **`Audit 403/Corrupt`** cleanup.
* **`4. USB Flash`:** standalone Web Serial + `esptool-js@0.4.5` flasher with **MD5** verification, merged-image autodetection (`0xE9` / `0xE9`), full flash erase, and compression toggle.
* **Activity Log drawer:** collapsed at the bottom during normal use and automatically opens when flashing, downloading tiles, or running an SD audit.

---

## Advanced CLI Utility (`tools/fetch_tiles.py`)

Optional command-line helper (`pip install pillow`) supporting **Thunderforest** (`--workers 1..4`) and **OpenTopoMap** (`1` thread, `1.0 s` default delay) — never `osm`:

```bash
# Audit and clean OSM 403, corrupt, or .tmp tiles already on MicroSD
python3 tools/fetch_tiles.py --sd /Volumes/TDECK --layer osm --scan-blocked
python3 tools/fetch_tiles.py --sd /Volumes/TDECK --layer osm --clean-blocked

# Fast multi-layer Thunderforest download (replace JJ00aa with your Maidenhead Grid)
python3 tools/fetch_tiles.py --sd /Volumes/TDECK --layer tf_atlas,tf_outdoors,tf_cycle \
  --grid JJ00aa --radius 10 --zmin 10 --zmax 14 --workers 4

# OpenTopoMap preload (forced 1 thread, 1.0 s delay)
python3 tools/fetch_tiles.py --sd /Volumes/TDECK --layer topo \
  --grid JJ00aa --radius 5 --zmin 10 --zmax 13
```

---

## Map Pin Colors & Station Card

| Element | Fill | Border / detail | Label | Meaning |
| :--- | :--- | :--- | :--- | :--- |
| **Your position** | Red | White + sky-blue chevron | — | Current GPS or manual location and heading. |
| **Active Target** | Red | Red (larger) | White on red | Pinned destination *(always shown & tappable even under global filter)*. |
| **APRS Object** | Magenta | White *(yellow if selected)* | Black on white/yellow | APRS Object (`;`). |
| **Messaging-capable** | Green | White *(yellow if selected)* | Black on white/yellow | Accepts APRS messages (`=` / `@`). |
| **Other stations** | Blue | White *(yellow if selected)* | Black on white/yellow | Standard beacons, WX without messaging, etc. |
| **Selected station** | Keeps fill | Yellow (larger) | Black on yellow | Opens bottom card with `CHAT` (or disabled `NO MSG`), `TARGET`, `CLOSE`, and up to **2 lines of comment** (`48 + 48`, preserving trailing `V`/`USB`/`[MAN]`). |

* **Color priority:** `Target (red) → Object (magenta) → Messaging (green) → Other (blue)`.

## Cartographic Attribution

* OpenStreetMap: `© OpenStreetMap contributors`
* OpenTopoMap: `© OpenStreetMap contributors, SRTM | © OpenTopoMap`
* Thunderforest: `Maps © Thunderforest, Data © OpenStreetMap contributors`
