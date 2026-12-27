# Changelog

All notable changes to **TDeck-APRS** are documented in this file.
See [`docs/en/ROADMAP.md`](docs/en/ROADMAP.md) ([ES](docs/es/ROADMAP.md)) for macro milestones.

## [Unreleased]

### Pending before `v0.2.0` stable
- **Web Studio browser QA (`tools/sd_preparer.html`):** run `node --check` (if available) and verify all 4 views live in Chrome/Brave/Edge with DevTools console open (Web Serial flash, SD read/write, `Download tdeck.json`, and `3eap_tdeck_*` migration).
- **Screenshots & visual diagrams (`docs/images/`):** capture `320×240` English screens via key `P` and add an annotated top-bar diagram.
- **Field validation (Issues `#2`–`#7`, `#9` + `beta.4` issue):** confirm `beta.3` + `beta.4` on hardware (incl. EN/ES live switching, responsive Settings text editor, `?` bot presets, No-SD flows), real **Mic-E RX**, **flight guard**, battery discharge (`3450 / 3300 mV`), and `size 2 ↔ size 1` input UX with additional testers.

---

## [0.2.0-beta.4] - 2026-12-27

#### Added
- **Full firmware `i18n` with English default (`include/defaults.h`, `src/ui/Strings.h`, `src/ui/UIManager.h/.cpp`, `src/ui/UIInput.cpp`, `src/ui/View*.cpp`, `src/main.cpp`):**
  - Changed factory default `DEFAULT_UI_LANG` to **`1` (`EN`)** for new devices without prior NVS/SD (existing devices preserve their saved `ui_lang`).
  - Added pure 7-bit ASCII flash-resident string tables (`kStrEn` / `kStrEs` in `src/ui/Strings.h`, **`17999 B`**, `0 B` dynamic RAM) covering boot splash, modes, filters, bottom buttons (`<= 8` chars), modals, all `7` views, and all **`49`** settings rows with plain user-facing terminology (`bootAllocRam`, `RF Text Every` / `Texto RF cada`, `Always (1)` / `Todas (1)`, `Beacon: Course/Spd`, `Beacon: Bat / USB`, `GPS Speed` / `Velocidad GPS`, `Sync SD Card` / `Sincronizar SD`, localized `LoRa SLEEP` / `LoRa REPOSO`).
  - Added **`Language / Idioma` (`SET_UI_LANG`)** at row `0` in Settings for live EN/ES switching (`DebugLog` stays single-language for consistent issue reports).
- **Configurable beacon fields, RF comment cadence & dynamic comment budget (`include/defaults.h`, `include/types.h`, `include/core/ConfigManager.h/.cpp`, `src/radio/TransportManager.cpp`, `src/ui/ViewSettings.cpp`, `src/ui/UIInput.cpp`):**
  - Persisted `beaconFieldsMask` (`bcn_msk`, default `0x0F`) with `4` toggles: **`BCN_FLD_COURSE_SPEED` (`0x01`, `ccc/sss`, `7 B`)**, **`BCN_FLD_ALTITUDE` (`0x02`, `/A=`, `9 B`)**, **`BCN_FLD_POS_TAG` (`0x04`, `[MAN]/[LGPS]/[NO-FIX]`, max `9 B`)**, and **`BCN_FLD_BATTERY` (`0x08`, `V/%` or `USB`, `6–10 B`)**. **`SOS` always overrides to `0x0F`.**
  - Persisted `beaconCommentEveryN` (`bcn_evn`, `1..3`, default `3`) so operators can choose full comment text on every RF beacon (`1`, shown as `Always (1)` / `Todas (1)`), every 2nd (`2`), or every 3rd (`3`).
  - Expanded `SystemState::aprsComment[44]` → **`[68]`** and added `ConfigManager::getMaxCommentLen(mask)` keeping `infoFull <= 94 B`: **`42`** (all ON) / **`48`** (no bat) / **`57`** (no bat, no tag) / **`64`** (alt only) / **`67`** (comment only), enforced in both `UIInput.cpp` and `ViewSettings.cpp` (with trim toast).
- **Responsive text editor with trackball/touch cursor in Settings (`src/ui/Strings.h`, `src/ui/UIManager.h`, `src/ui/ViewSettings.cpp`, `src/ui/UIInput.cpp`):**
  - Unified edit limits in `getEditableTextMaxLen(int)` across `SET_COMMENT` and all editable text settings (`9 / 6 / getMaxCommentLen(mask) / 46 / 7 / 11 / 32`).
  - Upgraded the `312×48 px` edit box to reuse `computeComposeSpans()`: **`size 2`** (`<= 25` chars) switching smoothly to **`size 1`** (`26..50` centered 1 line, `51..67` 2-line word-wrap) with a vertical `TFT_CYAN` cursor.
  - Added right-aligned counter pill reusing `msgCntFmt` (yellow warning when `<= 10` left only for `maxLen >= 20`, double red border at `0`, and `%u/%u (+%u)` over-limit indicator if shrinking `beaconFieldsMask` puts saved text over `dynMax`), resting row `%.18s..` ellipsis when `> 20` chars, and `setEditLimitFmt` toast (`1.5 s` cooldown).
  - Enabled cursor-position keyboard insert/backspace (`SET_CALLSIGN` uppercase preserved), **`75 ms` trackball L/R** cursor movement, **Up/Down line jump** (`moveSettingCursorVertical()`) on 2-line wrapped text, direct **touch-to-place cursor** (`ty = 170..203`), and `_settingEditCursor = 0` cleanup on commit/`ESC`/`Cancel`/`Back`/view change.
- **Redesigned 4-view Web Studio (`tools/sd_preparer.html`, `170101 B`, EN default):**
  - Replaced the single cramped layout + modal wizard with **`4` independent views**: **`1. Setup Wizard`** *(inline 5-step onboarding explaining no-SD vs. FAT32 in plain language)*, **`2. Configuration`** *(2-column layout with sticky nav, `7` sections, `?` hover/focus tooltips, and `Download tdeck.json`)*, **`3. SD Maps`** *(sole split-screen Leaflet view with `map.invalidateSize()` on entry)*, and **`4. USB Flash`** *(standalone Web Serial + `esptool-js@0.4.5` with MD5)*.
  - Added collapsible bottom Activity Log drawer (auto-opens on flash/download/audit), neutral `0000.00N/00000.00E` beacon preview when base coords are unset, neutral `localStorage` keys (`tdeck_aprs_cfg`, `tdeck_aprs_layers`, `tdeck_aprs_lang` with fallback migration from `3eap_tdeck_*`), fixed `cfgTransport` option label mapping (`0, 3, 2, 1`), and full EN/ES UI translation including `alert()`/`confirm()`/`log()`/toasts without internal jargon.
- **Bilingual documentation & issue templates:**
  - Split docs into **`docs/en/`** (default) and **`docs/es/`** with `README.md` (EN) + `README.es.md`, `CONTRIBUTING.md` (EN) + `CONTRIBUTING.es.md`, and `.github/ISSUE_TEMPLATE/field-report-en.yml`.

#### Changed
- **`+ NEW` / `+ NUEVO` chat modal bot presets (`src/ui/UIManager.h/.cpp`, `src/ui/UIInput.cpp`, `src/ui/Strings.h`):**
  - Moved **`CA2RXU-15`** (`kCa2rxuPresetIdx = 4`) and **`CA3EAP-12`** (`kCa3eapPresetIdx = 5`) out of `kQuickBots` (`6` → `4`: `SMSGTE`, `WXBOT`, `WHO-IS`, `ANSRVR`) into cyan preset rows styled like `APRSThursday` / `APSPOT`: **`* CA2RXU-15 (Bot: ? commands)`** / **`* CA3EAP-12 (Bot: ? commands)`**.
  - Selecting either prefills **`?`** (`_composeCursor = 1`) and shows toast **`%s ? ready (Enter=TX)`** / **`%s ? listo (Enter=TX)`** with no auto-TX.
  - Deduplicated trackball and touch selection into `UIManager::activateNewChatItem(int)`.
- **Graceful No-SD UX (`src/ui/ViewMap.cpp`, `src/ui/ViewMessaging.cpp`, `src/ui/ViewDebug.cpp`, `src/ui/ViewSettings.cpp`, `src/maps/MapManager.cpp`, `src/main.cpp`):**
  - Map skips tile cache and `mapNeedsFetch` without SD, displaying **`Map needs SD card (FAT32)`** / **`Mapa requiere SD (FAT32)`**.
  - Messaging clarifies RAM-only history (`No SD: chats stay in RAM only.` / `Chat with %s (RAM only, no SD).`).
  - Debug export button and Settings `Sync SD Card` row render dimmed as **`NO SD`** / **`SIN SD`** and **`[NO SD]`** / **`[SIN SD]`**; saving without SD shows **`Saved on device (no SD)`** / **`Guardado en equipo (sin SD)`** and footer `Pass:%u | Clock:%s | No SD (RAM)`.
  - Boot SD check (`main.cpp`) and missing SD layers (`MapManager::loadLayersConfig(false)` → `"Capas: sin SD (def 3)"`) now log with `isError = false`.

#### Fixed *(field-log findings from Alonso `CA3AHT` / `CA3AHT-7` and `CA3EAP-7`)*
- **RX comment truncation (`include/types.h`, `src/ui/ViewMap.cpp`):** expanded `StationInfo::comment[48]` → **`[80]`** (`79` visible chars) and wrapped the map detail card to **2 lines** (`48 + 48`) so trailing voltage/`USB`/`[MAN]` is no longer clipped when another T-Deck prepends speed/altitude to a `38–42`-char comment. *(Reported via `CA3AHT-7` log by Alonso `CA3AHT`.)*
- **Whitespace-only APRS messages (`src/ui/ViewMessaging.cpp`):** added `_composeText.trim()` before emptiness validation in `sendCurrentMessage()`, clearing empty drafts and blocking 4× `SF12` retries of blank messages (`:PEER     :     {66`). *(Observed in `CA3AHT-7` log by Alonso `CA3AHT`.)*
- **Parked phantom speed & SmartBeaconing bursts (`src/main.cpp`, `src/radio/TransportManager.cpp`):** GNSS now requires **`2` consecutive epochs `>= 4 km/h`** (or `>= 18 m` real step) before reporting speed/heading; TX `ccc/sss` requires `speedKmh >= 5.5` and `>= 20 m` moved (or `>= 15 km/h`), and `WALK` fast interval / `turnTrigger` require `>= 30 m` displacement (`>= 6 km/h`, `>= 20 s` min gap). *(Observed in `CA3AHT-7` log: `33/207` parked RF beacons with `ccc/sss` up to `12 kt` and `29–90 s` bursts.)*
- **Transient battery sag during RF TX (`src/main.cpp`):** widened `sampleBatteryMv()` to **`24 × 1000 µs` (~`24 ms`)** dropping the lowest `4` and highest `4` samples, skips EMA updates during and `1 s` after TX (`txAnimUntilMs`), softens EMA (`16/20 + 4/20`), and caps downward slew to **`40 mV / 3 s`**. *(Observed in `CA3AHT-7` log: `-80` to `-170 mV` dips after TX bursts.)*
- **Manual beacon double-fire (`src/ui/UIInput.cpp`):** added **`2000 ms`** cooldown (`_lastManualBeaconMs`) across keyboard/menu/touch manual beacon triggers *(explaining the same-second pair seen in `CA3EAP-7` log)*.
- **Wi-Fi slot 1-indexing in Settings (`src/ui/ViewSettings.cpp`):** fixed connected badge from `ON R%u` (`0..2`) to **`ON R%u` (`activeWifiSlot + 1`, `R1..R3`)**.
- **Remaining branding sanitization & warning cleanup (`src/ui/ViewDebug.cpp`, `src/maps/MapManager.cpp`, `src/ui/ViewStations.cpp`):** updated export header to `# TDeck-APRS Debug Log`, updated HTTP `User-Agent` to `TDeck-APRS/2.0 (Amateur Radio APRS Tracker; github.com/aguayoki/TDeck-APRS)`, localized `loraSleepBadge`, and fixed narrowing cast on `millis() + 600000UL`.

---

## [0.2.0-beta.3] - 2026-12-26

### Added
- **Messaging timestamps (`main.cpp`, `types.h`, `MessageStore.h/.cpp`, `ViewMessaging.cpp`):** pure UTC civil-to-epoch conversion (`gpsCivilToUtcEpoch()` + `settimeofday()`) for offline `RF ONLY` timestamps, `epochUtc` field, backwards-compatible **5-column TSV** (`O|I\tpeer\tstatus\tepochUtc\ttext\n`; reads legacy 4-col rows with `epochUtc = 0`), and right-aligned `"DD/MM HH:MM"` local headers on bubbles (`0x9CD3`).
- **Redesigned top bar (`UIManager.cpp`, `UIInput.cpp`):** dynamic GPS mini-capsule (**Proposal A**: `25/31 px`, right-anchored at `x = 228`, fix dot + sats `0..99` + **`A`/`M`/`L`**, `17–23 px` clear of clock), compact transport capsule (`pw = 50`, `x = 233..282`, touch hitbox `tx = 231..284`), and battery `bw = 30` (`x = 286..317`) showing **`USB`** in white on petroleum **`0x02F3`** (`6.88:1` contrast) while on USB-C.
- **Position, privacy & safety:** global shortcut **`G`** (`AUTO_PRIO ↔ MANUAL_FIXED`), **`SOS` override** forcing `GPS_LIVE` + exact coordinates (`posAmbiguity = 0`), and APRS position ambiguity (`0..3`: Exact / `~185 m` / `~1.8 km` / `~18.5 km`, suppressing `ccc/sss` when `> 0` and `/A=` when `>= 2`).
- **ITU `70 cm` regions & custom frequency:** persisted `loraRegionIdx` (`0=R1`, `1=R2`, `2=R3`, `3=CUSTOM`), `loraCustomFreqMhz` (`420.000–450.000 MHz`, warning outside `430–440 MHz`, blocking `868/915 MHz`), and `uiLang` preparation; all 4 ham TX power levels (`10/14/17/22 dBm`) unlocked in all regions.
- **UX & governance:** removed `APTEST` from both `APSPOT` triggers (`"! POTA REF 146.520 FM"`, preserving `CA2RXU-15`), added `30 s` idle auto-return from `Menu`/`Settings` (`kMenuAutoReturnMs`), sanitized `defaults.h`, `[BOOT]`, APRS-IS keepalive/`vers`, and `MAPS.md` examples (`JJ00aa`), added `GPL-3.0-or-later` `LICENSE`, `THIRD_PARTY_NOTICES.md`, `CONTRIBUTING.md`, `field-report.yml`, partitioned `docs/`, and corrected Ricardo Guzmán's personal callsign to **`CE2RXU`** (`CA2RXU-15` bot retained).

---

## [0.2.0-beta.2] - 2026-12-26

### Added
- **GNSS quality filter (`main.cpp`):** requires `location.isUpdated() && isValid()`, `S >= 4`, `0.0 < HDOP <= 5.0`, freshness `<= 2000/3000 ms`, altitude `[-500, 50000] m`, `3`-epoch confirmation (`700–5000 ms`), kinematic anti-jump guard (`> 1.0 km` at `> 350 km/h` or `> 300 m` in `<= 10 s`) with `3`-epoch re-anchor from `lastGps*`, immediate NVS save on first fix, and rate-limited `FIX` / `FIX reancla` / `FIX omit` logs.
- **Contextual auto-beacon policy (`TransportManager.cpp`, `UIInput.cpp`):** `SOS` and `MANUAL_FIXED` always transmit; mobile modes require `GPS_LIVE`; `FIXED` polls GPS `60 s` before falling back; `25 s` initial Wi-Fi grace in `AUTO_HYBRID`; `[MAN]`/`[LGPS]`/`[NO-FIX]` tags only when not `GPS_LIVE`; explicit manual TX toasts.

### Changed
- `FIXED + AUTO_PRIO` prioritizes `GPS_LIVE > MANUAL > GPS_LAST` and restores `lastGps*` when returning to live fix.

### Fixed
- Top-bar clock touch (`tx = 134..186, ty <= 23`) restricted to `MAIN_TRACKER` in `FIXED` mode with no `DebugView` or modal open.

---

## [0.2.0-beta.1] - 2026-12-25

- **Radio & power:** `SX1262` `SF12` CAD (`4` attempts × `700–1200 ms`, bypassed in SOS), `ccc/sss` motion vector, airborne guard (drops `WIDE1-1`/`WIDE2-1` when `> 200 km/h` or `> 9000 m`), **Mic-E RX** decoding (`'`, `` ` ``, `0x1C`, `0x1D`, Base-91 alt, `[EMERG]`), 2-stage low-battery protection (`3450 mV` Wi-Fi OFF / `3300 mV` deep sleep), DTI `!` → `=`, `1-in-3` compact RF beacon cadence, anti-echo `TCPIP`, Core 0/1 `loraRxFlag` re-check, and `foldLatinToAscii()`.
- **Messaging & UX:** `APRSThursday` / `APSPOT` presets, trackball/touch editable cursor, `8`-slot LRU RAM drafts (`704 B`), word-wrap (`46` bubble / `50` compose), `65`-char limit guard, dynamic `size 2` (`<= 25`) / `size 1` (`> 25`) compose font, `DebugLog` buffer expansion, Wi-Fi log compression, and `set_version.py` + `release.yml` tag guard.

---

## [0.1.0-beta.6] - 2026-12-21

- Added SD `AutoLog` (`/debug/auto_XXXX.log`, `128 KB`, max `5` files, paused without USB at `<= 15%`) + `3 KB` CRC32 RTC crash ring-buffer (active only in `-dev`/`-beta`), `v<FW_VERSION>` display, RF ACK anti-collision queue (`1.5 s`), `s_igateRfHeard`, APRS-IS `90 s` watchdog, differentiated backoff (`35/70/120 s` IS vs. `60/120/180 s` RF/iGate), and lock-free PWM backlight wake.

---

## [0.1.0-beta.5]

- Added manual `HYB RF`/`HYB!` mode (`RF_WIFI_MAP = 3`), round-robin Wi-Fi roaming, Web Studio (`tools/sd_preparer.html`) with `/maps/layers.json`, `403` audit, MD5 USB-C flashing, incoming `(peer, msgId, text)` `10 min` deduplication, and atomic `/msgs/history.tsv` writes.
