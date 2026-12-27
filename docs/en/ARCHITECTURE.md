# Architecture & Technical Details — TDeck-APRS

[← Back to `README.md`](../../README.md) · [Español](../es/ARCHITECTURE.md)

Internal technical reference for the firmware modules in `src/`.

## Operating Modes & Global Filter

* **4 operating modes** *(with **SSID by Mode**: `FIXED` or `BY MODE` `0..15`, and optional `autoByMode` map layer)*: `WALK`, `BIKE`, `DRIVE`, and `FIXED` (shack clock, QSO timer, local `APRS Wx` card).
* **Global station filter (`ALL`, `RF`, `IS`, `MSG`, `OBJ`, `WX`):** shared across Home, Station List, and Tactical Map; active `Target` remains visible/tappable and `FIXED` WX card is unaffected.

---

## LoRa SX1262 & APRS Codec (`src/radio/TransportManager.cpp`)

* **Frequency & region (`resolveEffectiveLoRaFreqMhz()`):** `433.775 MHz` default (`BW 125 kHz`, `SF12`, `CR 4/5`, `SW 0x12`, `RxBoostedGainMode`, `DIO2` RF switch, `140 mA`); supports ITU `R1/R2/R3/CUSTOM` (`420.000–450.000 MHz`) and ham powers `10/14/17/22 dBm`.
* **CAD (LBT):** `4` attempts × `700–1200 ms` tuned for `SF12` *(bypassed in SOS)*; re-checks `loraRxFlag` inside `_spiMutex` in `loopRadio()`.
* **Configurable TX beacons (`beaconFieldsMask` + `beaconCommentEveryN`):**
  * DTI **`=`**, dynamic `ConfigManager::getMaxCommentLen()` budget keeping `infoFull <= 94 B` (`42..67` user chars; `cmtBuf[88]`, `infoFull[176]`, `infoCompact[96]`).
  * `SOS` forces `effMask = 0x0F`, `effAmbig = 0`, `WIDE1-1,WIDE2-1`, and bypasses `CAD`.
  * **Anti-drift vector guard:** `ccc/sss` emitted only when `speedKmh >= 5.5` and `>= 20 m` moved since last beacon (or `>= 15 km/h`); `WALK` fast interval / `turnTrigger` (`>= 6 km/h`, `>= 20 s`) require `>= 30 m` moved (`beaconDistKm()`).
  * Ambiguity (`applyAprsAmbiguity()`), flight guard (`> 200 km/h` or `> 9000 m`), omits `r/0/0` in APRS-IS filter when unset.
* **RX decoding:** uncompressed, Base-91, **Mic-E** (`'`, `` ` ``, `0x1C`, `0x1D`, Base-91 alt, `[EMERG]`), objects (`;`), `WX`, and third-party `}` with **anti-echo `TCPIP`**. Enlarged **`StationInfo::comment[80]`** (`79` visible chars; `formattedComment[80]`) prevents truncating trailing `V`/`USB`/`[MAN]`. `isKnownMessagingBot()` covers `CA2RXU-15`, `CA3EAP-12`, `SMSGTE`, `WXBOT`, `WHO-IS`, `ANSRVR`, and `APSPOT`.
* **Readable comments:** strict sequential `WX` parser, `PHG`/`RNG`, `foldLatinToAscii()`, DAO stripping, and `[TLM]` replacement for standalone Base-91 telemetry blocks.

---

## GNSS Multi-Revision, Anti-Drift Speed & Offline RTC (`src/main.cpp`)

* **Auto-baud `9600` / `38400 bps`:** `6 s` window with RX flush.
* **GNSS filter:** `location.isUpdated() && isValid()`, `S >= 4`, `0.0 < HDOP <= 5.0`, freshness `<= 2000/3000 ms`, altitude `[-500, 50000] m`, `3`-epoch confirmation (`700–5000 ms`, `<= 250 m`, `|dAlt| <= 300 m`), anti-jump guard (`> 1.0 km` at `> 350 km/h` or `> 300 m` in `<= 10 s`) with `3`-epoch re-anchor from `lastGps*`.
* **2-epoch speed confirmation:** rejects single-epoch multipath speed spikes when stationary (requires `2` consecutive epochs `>= 4 km/h` or `>= 18 m` real step; zeroes speeds `< 2.0 km/h`).
* **Offline UTC RTC (`gpsCivilToUtcEpoch()` + `settimeofday()`):** pure civil→UTC conversion syncing system clock on fix and every `300 s` when drift `> ±2 s`.
* **Position priority (`resolveActivePosition()`):** `SOS` forces `GPS_LIVE`; `FIXED + AUTO_PRIO` uses `GPS_LIVE > MANUAL > GPS_LAST`. Skips map auto-prefetch at `0,0`.

---

## APRS Messaging (`src/core/MessageStore.cpp`, `src/ui/ViewMessaging.cpp`, `src/ui/UIInput.cpp`)

* Standard `::DEST     :text{seq`, strict `ACK`/`REJ`, `10 min` `(peer, msgId, text)` dedup, differentiated backoff (`35/70/120 s` IS vs. `60/120/180 s` RF/iGate), `1.5 s` RF ACK queue, coprime `+17` seq step, `g/` APRS-IS filter.
* **Backwards-compatible 5-col TSV (`/msgs/history.tsv`):** `O|I\tpeer\tstatus\tepochUtc\ttext\n` (`row[128]`, `lineBuf[160]`, atomic `.tmp` + `rename` with `gotSnap`). Legacy 4-col rows load with `epochUtc = 0`.
* **`+ NEW` modal (`UIManager::activateNewChatItem(int)`):** `kQuickBots[4]` (`SMSGTE`, `WXBOT`, `WHO-IS`, `ANSRVR`, blank compose), cyan `?`-prefilled presets **`kCa2rxuPresetIdx = 4`** (`CA2RXU-15`) & **`kCa3eapPresetIdx = 5`** (`CA3EAP-12`) (`_composeText = "?"`, `_composeCursor = 1`, no auto-TX), `kAprsThursdayPresetIdx = 6` (`ANSRVR`), `kApSpotPresetIdx = 7` (`APSPOT`, `"! POTA REF 146.520 FM"`, no `APTEST`), and `kNewChatCustomIdx = 8`. Trackball and touch share the exact same activation path.
* **Input & UX:** `_composeText.trim()` before send (blocks whitespace-only retries), local `"DD/MM HH:MM"` bubble headers (`0x9CD3`), `8` LRU RAM drafts (`704 B`), word-wrap (`46`/`50`), `size 2/1` dynamic compose font, `65`-char cap.

---

## Localization (`src/ui/Strings.h`), Responsive Settings Editor & No-SD UX

* **Zero-RAM `i18n`:** `struct UiStrings` with `const` flash tables `kStrEs` and `kStrEn` (**`17999 B`**, pure 7-bit ASCII, `DEFAULT_UI_LANG = 1` EN). Row `0` (`SET_UI_LANG`) switches language live; bottom buttons constrained to `<= 8` chars; user-facing labels avoid `NVS`/`PSRAM`/`I2S`/`SX1262` jargon (`bootAllocRam`, `loraSleepBadge`). `DebugLog` remains single-language.
* **Responsive Settings text editor (`ViewSettings.cpp`, `UIInput.cpp`, `UIManager.h`):** single-source `getEditableTextMaxLen(int)` (`9 / 6 / getMaxCommentLen(mask) / 46 / 7 / 11 / 32`), `_settingEditCursor`, `312×48 px` box reusing `computeComposeSpans()` (`size 2 <= 25`, `size 1` 1 line `26..50`, 2-line wrap `51..67`), `TFT_CYAN` vertical cursor, counter pill (`msgCntFmt`, yellow warning `<= 10` only when `maxLen >= 20`, double red border at `0`, `%u/%u (+%u)` over-limit state), resting `%.18s..` ellipsis, `setEditLimitFmt` toast (`1.5 s` cooldown), `75 ms` trackball L/R cursor, `moveSettingCursorVertical(int)` Up/Down jump, and touch placement (`ty = 170..203`).
* **Graceful No-SD behavior:** `ViewMap` returns early without setting `mapNeedsFetch` (`mapNoSd`); `ViewMessaging` shows RAM-only copy (`inboxEmpty1NoSd` / `msgEmpty1NoSd`); `ViewDebug` dims export button as `NO SD`/`SIN SD`; `ViewSettings` dims `SET_SD_SYNC` as `[NO SD]`/`[SIN SD]` with `setSavedNoSd` & `setFooterNoSdFmt` (and fixes `ON R%u` to 1-indexed `activeWifiSlot + 1`); `main.cpp` and `MapManager::loadLayersConfig(false)` log missing SD with `isError = false`.

---

## Top Bar, Concurrency, Battery & Persistence

* **Top bar (`UIManager.cpp` / `UIInput.cpp`):** centered clock `139..180` (`FIXED`-home touch only), dynamic GPS capsule Proposal A (`25/31 px`, right-anchored `x = 228`), transport `pw = 50` (`233..282`, touch `231..284`), battery `bw = 30` (`286..317`, **`USB`** white on `0x02F3`, `6.88:1`).
* **FreeRTOS / SD / Maps:** `s_netMutex` for `aprsClient`, `90 s` APRS-IS watchdog, `45 KB` internal-RAM guard before TLS, atomic `.tmp` writes, `ViewDebug` export header `# TDeck-APRS Debug Log`, `MapManager` `User-Agent: TDeck-APRS/2.0 (...)`, `ViewMap` 2-line station comment wrap (`48 + 48`).
* **1S Li-Po Battery hardening:** `24 × 1000 µs` (`~24 ms`) sorted trimmed mean (drops lowest `4` & highest `4`), skips EMA updates during and `1 s` after TX (`txAnimUntilMs`), EMA `16/20 + 4/20`, max `-40 mV / 3 s` downward slew, USB hysteresis (`4160/4120 mV`), and low-voltage protection (`3450 mV` Wi-Fi OFF / `3300 mV` deep sleep).
* **Persistence:** NVS namespaces (`3eap_deck` / `3eap_msg`, `APZEAP` preserved for compatibility), `buf[72]` in `syncWithSd()` so `67`-char comments aren't clipped, `30 s` menu auto-return (`kMenuAutoReturnMs`), and **`2000 ms`** manual beacon debounce (`_lastManualBeaconMs`).
