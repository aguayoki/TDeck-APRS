# Roadmap — TDeck-APRS

[← Back to `README.md`](../../README.md) · [Español](../es/ROADMAP.md)

Macro roadmap for **TDeck-APRS** (**LilyGO T-Deck Plus**, ESP32-S3, `70 cm` LoRa UHF, GPS, touchscreen, trackball, QWERTY keyboard, MicroSD).
Daily tracking lives in [**GitHub Issues & Milestones**](https://github.com/aguayoki/TDeck-APRS/milestones); version history is in [`CHANGELOG.md`](../../CHANGELOG.md).

* **Latest published pre-release:** `v0.2.0-beta.4`
* **Branch `main` (`0.2.0-dev`):** **`v0.2.0-beta.4`** (`i18n` EN default + beacon config/fixes + responsive Settings editor + No-SD UX + `?` bot presets + 4-view Web Studio + bilingual docs) → **browser QA & screenshots** → **`v0.2.0` stable**
* **Branch `0.3.0-dev` *(after freezing `v0.2.0`)*:** Agnostic Activator Mode + SD Updater + Web Portal

---

## `v0.2.0` *(Base Tracker Completion — `beta.1`–`beta.3` published → `beta.4` → stable)*

* **Published (`beta.1` + `beta.2` + `beta.3`):**
  * RF/power core (`SF12` CAD, `ccc/sss`, flight guard, Mic-E RX, `3450/3300 mV` cutoff, `TCPIP` anti-echo, `foldLatinToAscii()`), messaging UX (`APRSThursday`, `APSPOT`, cursor/drafts/wrap/`65`-char cap, `5`-col TSV + offline GPS RTC timestamps).
  * GNSS quality filter (`S >= 4`, `HDOP <= 5.0`, anti-jump), contextual TX policy, top bar Proposal A (`25/31 px` `A/M/L`, `pw = 50`, `USB` petroleum `0x02F3`), **`G`** shortcut, `SOS` `GPS_LIVE` override, APRS ambiguity (`0..3`), ITU `70 cm` regions / custom `420–450 MHz`, `30 s` menu auto-return, `GPL-3.0-or-later`, and `CE2RXU` / `CA2RXU-15` attribution cleanup.
* **Ready in `0.2.0-dev` for `v0.2.0-beta.4`:**
  * Full **EN/ES firmware `i18n`** (`src/ui/Strings.h`, `17999 B`, **`EN` default**, row `0` live switcher, plain user-facing labels), bilingual docs (`README.md`/`README.es.md`, `docs/en/`, `docs/es/`, `field-report-en.yml`).
  * Configurable beacon fields (`beaconFieldsMask`), `RF Text Every` (`Always (1)` / `2` / `3`), dynamic comment budget (`42..67` chars), `StationInfo::comment[80]` + 2-line map card wrap, and **responsive Settings text editor** with trackball/touch cursor & `setEditLimitFmt`.
  * **`+ NEW` chat modal `?` presets** (`CA2RXU-15`, `CA3EAP-12` via `activateNewChatItem()`, `kQuickBots[4]`), clean **No-SD UX** (`Map needs SD card (FAT32)`, RAM-only chat hints, dimmed `NO SD` / `[NO SD]`, `isError = false`), and `ON R1..R3` Wi-Fi slot fix.
  * Fixes from `CA3AHT-7` / `CA3EAP-7` logs (Alonso `CA3AHT`): whitespace message `.trim()`, 2-epoch speed + anti-drift guards, `24 ms` trimmed battery ADC + TX sag skip + `-40 mV/3 s` slew clamp, `2 s` manual TX debounce, and sanitized `ViewDebug`/`MapManager` strings.
  * **Redesigned 4-view Web Studio (`tools/sd_preparer.html`, `170101 B`):** inline 5-step `Setup Wizard`, 7-section `Configuration` with `?` tooltips & `Download tdeck.json`, `SD Maps` as sole split-screen Leaflet view, standalone `USB Flash` (`esptool-js@0.4.5` + MD5), collapsible Activity Log drawer, neutral `0000.00N/00000.00E` preview, `tdeck_aprs_*` keys, and full EN/ES UI localization.
* **Remaining before `v0.2.0` stable:**
  * **Web Studio browser QA:** run `node --check` and live smoke test across all 4 views in Chrome/Brave/Edge (Web Serial flash, SD sync, `Download tdeck.json`, `3eap_tdeck_*` migration).
  * **Screenshots & diagrams (`docs/images/`):** capture `320×240` EN screens via key `P` and add annotated top-bar diagram.
  * **Hardware & field validation** across open issues (`#2`–`#7`, `#9`, and `beta.4` / `CA3AHT-7` checklist).

---

## `v0.3.0` *(Branch `0.3.0-dev` — Agnostic Activator Mode + SD Updater + Web Portal)*

* **Agnostic Activator Mode (`ActiveView::ACTIVATOR`):** RAM-only session profile (program/tag, optional ref/summit, `QRG`/mode, symbol, **`CALL-SSID` lock**), `CHECK-IN`/`QRT` beacon builder, `/logs/` Mini-Log (`.adi` & `.csv`), and guided **`APSPOT`** form (`WWFF`, `SOTA`, `POTA`, `SIOTA`). Compatible with **`VENTURAK`** and freeform trips.
* **MicroSD firmware updater (`/firmware/update.bin`):** `platformio.ini` already uses dual-OTA `default_16MB.csv`; verify `MD5`/`SHA-256`, battery/USB check, LoRa `SLEEP`, and manual confirmation via `Update`.
* **Web Portal (`index.html`):** dedicated landing page alongside the 4-view Web Studio (`tools/sd_preparer.html`).

---

## `v0.4.0` *(Generic `/refs/` Catalog + HTTPS Wi-Fi OTA)*

* Optional streaming TSV `/refs/` catalog (Haversine nearest lookup, Web Studio CSV/JSON importer, Activator/`APSPOT` prefill).
* Wi-Fi HTTPS OTA pulling `firmware.bin` + checksum from GitHub Pages `firmware/latest.json` (`>= 45 KB` internal heap guard).

---

## `v0.5.0+` / `v1.x` *(Later Evolution — Pre-1.0 Nice-to-Haves)*

* **Configurable APRS Base-91 telemetry (`tlmMode`):** `TEXT` / `MINIMAL` / `B91 IS-ONLY` / `B91 IS+RF` — makes comment voltage/`USB` optional (keeping `[MAN]`/`[LGPS]` for integrity) and transmits compressed Base-91 `|ss1122334455bb|` (`Vbat mV`, `0` on `USB`, LoRa `RSSI`, sats, Wi-Fi `RSSI` or `SNR`, `OperatingMode`, `8` status bits), sending `PARM`/`UNIT`/`EQNS`/`BITS` only over `APRS-IS` (on connect and every `24 h`).
* **`.gpx` track logging** (`/routes/`), Web Studio log/track exporter, optional `iGate RX` / fill-in `WIDE1-1` digipeater, **Winlink (`WLNK-1`)** client, outgoing Mic-E, and USB-C KISS TNC.

---

## Out of Scope (T-Deck Plus Hardware)

* **Bluetooth Classic (`SPP`)** *(unsupported on ESP32-S3)* and **BLE KISS/NMEA** *(high internal RAM / battery cost)*.
* **External I2C sensors (`BME280`/`BMP280`) & `WX TX`**, **`2m` / `915 MHz` bands**, **Meshtastic/MQTT**, external PA/PTT/fan/flashlight, **SoftAP portal**, and **software remapping of the side `RESET` button** *(wired to `EN`/`CHIP_PU`)*.
