# Transports, Top Bar, Beacon Customization & SOS — TDeck-APRS

[← Back to `README.md`](../../README.md) · [Español](../es/TRANSPORTS.md)

The `320 px` top bar keeps the **local clock centered** (`139..180`) and right-aligns the **GPS mini-capsule**, **touch transport capsule**, and **battery/USB** indicator. **Tap the transport capsule from any view** (or press **`W`** outside chat) to cycle through the four modes, saving automatically to internal device memory (and MicroSD when inserted):

`RF ON/RF SL` → **`HYB RF/HYB!`** *(manual, Wi-Fi maps only)* → `HYB` *(auto hybrid)* → `IS` → back to `RF ON`.

## Top Bar Layout (`320 px`)

| Element | `x` Coordinates | Width | Notes |
| :--- | :--- | :---: | :--- |
| **Callsign + Symbol + MSG + Lock** | `3..118` *(max)* | variable | Min `20 px` clear before the clock. |
| **Local Clock / `!SOS!`** *(center `160`)* | `139..180` | `42 px` | Tap freezes QSO start time **only on `FIXED` home screen**. |
| **Clock → GPS gap** | `181..197` / `181..203` | `17–23 px` | Clear separation even while `!SOS!` flashes. |
| **GPS Mini-Capsule** *(dynamic)* | `198..228` / `204..228` | `31` / `25 px` | Fix dot + satellites (`0..99`) + **`A`/`M`/`L`** (`2 px` inner margins). |
| **Transport Capsule** *(touch `231..284`)* | `233..282` | `50 px` | `4 px` from GPS, `3 px` from battery. |
| **Battery / USB** *(+ `2 px` nub)* | `286..317` | `30 + 2 px` | On USB-C shows white **`USB`** on petroleum **`0x02F3`** (`6.88:1` contrast). |

* **GPS Mini-Capsule (`● <sats> <A|M|L>`):**
  * **Dot color:** green (`GPS_LIVE`), cyan (fallback with valid position), yellow (`NMEA` active, no fix), red (no `NMEA`).
  * **Mode color:** **`A`** (`AUTO_PRIO`, green/grey border), **`M`** (`MANUAL_FIXED`, amber `0x41C0` / orange border / yellow letter), **`L`** (`LAST_GPS`, blue `0x0169` / cyan border & letter). Press **`G`** to toggle **`A ↔ M`**.
* **Why `USB` instead of `100%+`:** on USB-C, `BAT_ADC_PIN` reads the charge rail (`~4.7–4.9 V`) rather than the Li-Po cell; battery `%` returns when unplugged (`0x03E0` green `> 25%`, `TFT_RED` `<= 25%`).

---

## Comparison of the 4 Transport Modes

| Mode | Power management | Periodic beacons | Messages & ACKs |
| :--- | :--- | :--- | :--- |
| **RF ONLY** (`LORA_ONLY`) | Wakes LoRa and **powers Wi-Fi OFF** (lowest noise, best battery life). | LoRa UHF only with configured RF path (`WIDE1-1` default). | LoRa UHF only (anti-collision ACK queue `1.5 s`). |
| **HYB RF (MAP)** (`RF_WIFI_MAP = 3`) | LoRa active + **Wi-Fi ON for maps/NTP only** (APRS-IS disabled). | LoRa UHF only (`WIDE1-1` default). | LoRa UHF only (anti-collision ACK queue `1.5 s`). |
| **HYBRID** (`AUTO_HYBRID`) | LoRa RX active + Wi-Fi ON. | **APRS-IS** when connected; automatic **RF fallback** if internet/socket drops. | Bots/internet via **IS**; RF neighbors (heard on RF or via RF in the last **60 min**) via **RF + IS**, falling back to RF if IS fails. ACKs follow inbound channel *(skips redundant RF ACK on `TCPIP` echo while IS is up)*. |
| **APRS-IS** (`WIFI_IS`) | Wi-Fi ON. Honors manual LoRa `SLEEP` (useful without UHF antenna). | TCP/APRS-IS only (`,TCPIP*`). | TCP/APRS-IS only (`,TCPIP*`). |

---

## Transport Capsule Colors (`pw = 50 px`)

| Label | Fill / border | Meaning |
| :--- | :--- | :--- |
| **`RF ON`** | Dark green / green border & dot | **RF ONLY** with LoRa RX active (Wi-Fi OFF). |
| **`RF SL`** | Dark orange / orange border, red dot | **RF ONLY** with LoRa manually in `SLEEP`. |
| **`HYB RF`** *(manual)* | **Dark violet (`0x4012`) / lavender (`0xE3BF`), cyan dot** | **HYB RF (MAP)** manual with **Wi-Fi connected** (maps/NTP active, APRS-IS OFF, TX/ACK via RF). |
| **`HYB RF`** *(manual)* | **Plum (`0x280B`) / yellow or red border & dot** | **HYB RF (MAP)** manual **scanning Wi-Fi** (yellow) or **Wi-Fi OFF** (red). |
| **`HYB!`** *(manual)* | **Dark magenta (`0x6006`) / magenta border & Wi-Fi dot** | **HYB RF (MAP)** manual with **LoRa in `SLEEP`**. |
| **`HYB`** + cyan bars | Petroleum / cyan border & bars | **HYBRID** with Wi-Fi and **APRS-IS connected**. |
| **`HYB`** + yellow bars | Dark green / yellow border & bars | **HYBRID** with Wi-Fi connected, **no APRS-IS session yet**. |
| **`HYB RF`** *(auto)* | Dark green / green border | **HYBRID** without Wi-Fi, running on **automatic LoRa RF fallback**. |
| **`HYB!`** *(auto)* | Dark orange / orange border | **HYBRID** without Wi-Fi and LoRa in `SLEEP`. |
| **`IS`** + cyan bars | **Blue / cyan border & bars** | **APRS-IS** connected and operational. |
| **`IS`** + yellow bars | Dark grey / yellow text & bars | **APRS-IS** with Wi-Fi up, **connecting/retrying APRS-IS**. |
| **`IS...`** | Dark grey / yellow text | **APRS-IS** searching for Wi-Fi. |
| **`IS OFF`** | Dark red / red border | **APRS-IS** with **Wi-Fi OFF**. |

* **Wi-Fi bars** (`barsX0 = px + 33`): `3` if `RSSI > -60 dBm`, `2` if `> -75 dBm`, `1` otherwise.
* **TX/ACK animation** (`arrowCx = px + 38`): flashes ~`1.6 s` — showing **`HRF`** in manual `HYB RF` — with **`↑`** (beacon/msg), inverted **`↓`** (ACK), or red **`×`** (failure).

---

## Configurable Beacon Fields & Dynamic Comment Budget (`v0.2.0-beta.4`)

Field testing on LoRa `SF12` (`CA3AHT-7` logs by Alonso `CA3AHT`) showed two UX pain points with the earlier hard-coded format:
1. Sending full comment text only `1` of every `3` RF beacons (`65.2%` compact beacons in `CA3AHT-7`'s RF log vs. `100%` full over `APRS-IS`) felt overly restrictive to operators who wanted their text visible more often.
2. When a full RF beacon combined a `38–42`-char comment with speed/altitude prefixes, the receiver's old `StationInfo::comment[48]` clipped off the trailing voltage/`USB` string.

`v0.2.0-beta.4` resolves both by making optional beacon elements configurable (`beaconFieldsMask` + `beaconCommentEveryN`), dynamically expanding the allowed comment length (keeping `infoFull <= 94 B` for healthy `SF12` airtime), and enlarging RX storage to `StationInfo::comment[80]` (`79` visible chars, 2-line wrap on the map card):

| Settings toggle (`beaconFieldsMask`) | Bit | Overhead | Note |
| :--- | :---: | :---: | :--- |
| **`Beacon: Course/Spd`** (`ccc/sss`) | `0x01` | `7 B` | Coupled APRS 1.0.1 field; requires live GPS + real motion (`>= 5.5 km/h` and `>= 20 m` moved or `>= 15 km/h`) and `posAmbiguity == 0`. |
| **`Beacon: Altitude`** (`/A=xxxxxx`) | `0x02` | `9 B` | Omitted automatically when `posAmbiguity >= 2`. |
| **`Beacon: [MAN/LGPS]`** (`[MAN]`/`[LGPS]`/`[NO-FIX]`) | `0x04` | max `9 B` | Recommended ON so manual positions remain distinguishable from live GPS on handhelds. |
| **`Beacon: Bat / USB`** (`4.05V` / `4.05V 96%` / `USB`) | `0x08` | `6–10 B` | Text battery telemetry; raw voltage only in full beacons, `V %` in compact RF beacons. |

| Active field profile | Optional overhead | Max user comment | Max `infoFull` |
| :--- | :---: | :---: | :---: |
| **All ON** *(default `0x0F`)* | `31 B` | **`42` chars** | `94 B` |
| **Battery OFF** (`0x07`) | `25 B` | **`48` chars** | `94 B` |
| **Battery + tag OFF** (`0x03`) | `16 B` | **`57` chars** | `94 B` |
| **Altitude only** (`0x02`) | `9 B` | **`64` chars** | `94 B` |
| **Comment only** (`0x00`) | `0 B` | **`67` chars** | `88 B` |

* **`RF Text Every` (`beaconCommentEveryN`, `1..3`, default `3`):** **`Always (1)`** sends the full comment on **every** RF beacon (more `SF12` airtime); **`Every 2`** sends full every 2nd; **`Every 3`** sends full every 3rd (default). **`APRS-IS` and `SOS` always send full comments, and `SOS` forces all fields ON (`0x0F`) and exact coordinates (`posAmbiguity = 0`).**

---

## Contextual Position Policy & APRS Ambiguity

| Combination | Priority order | Auto-beacon behavior |
| :--- | :--- | :--- |
| **`MANUAL_FIXED`** *(any mode)* | `MANUAL > GPS_LIVE > GPS_LAST` | Sends after `8 s` (`25 s` Wi-Fi grace in `AUTO_HYBRID`) with `[MAN]` *(if tag ON)*. |
| **`LAST_GPS`** *(mobile)* | `GPS_LIVE > GPS_LAST` | Waits for validated **`GPS_LIVE`**. |
| **`LAST_GPS`** *(`FIXED`)* | `GPS_LIVE > GPS_LAST` | Polls GPS **`60 s`**, then falls back with `[LGPS]`. |
| **`AUTO_PRIO`** *(mobile)* | `GPS_LIVE > GPS_LAST > MANUAL` | Waits for validated **`GPS_LIVE`**. |
| **`AUTO_PRIO`** *(`FIXED`)* | `GPS_LIVE > MANUAL > GPS_LAST` | Sends clean `GPS_LIVE` when valid; polls **`60 s`** then falls back to `[MAN]` *(or `[LGPS]`)*. |

* **APRS ambiguity (`posAmbiguity` `0..3`):** `0` = exact, `1` = `~185 m`, `2` = `~1.8 km`, `3` = `~18.5 km`. Suppresses `ccc/sss` when `> 0` and `/A=` when `>= 2`.
* **Initial Wi-Fi grace (`25 s`):** in `AUTO_HYBRID` with Wi-Fi ON and no APRS-IS session yet, waits up to `25 s` before transmitting an `SF12` RF beacon.
* **Manual TX (`T` / Menu):** always allowed even without `GPS_LIVE` (`2000 ms` debounce prevents accidental double-fire).

---

## `70 cm` Regions, RF Path, Flight Guard & SOS

* **LoRa `70 cm` region (`ITU R1` / `R2` / `R3` / `CUSTOM`):** presets `433.775`, `433.900`, `432.500`, `434.855 MHz`, or custom **`420.000–450.000 MHz`** (blocks `868/915 MHz`, warns outside `430–440 MHz`). Ham power levels **`10 / 14 / 17 / 22 dBm`** available in all regions (`10–14 dBm` recommended for battery life; avoid TX in `435–438 MHz` satellite sub-band).
* **RF paths:** `WIDE1-1 (Std)` and `1-1, 2-1 (Rural)` (`WIDE1-1,WIDE2-1`). APRS-IS always uses `,TCPIP*`.
* **Flight guard:** with validated `GPS_LIVE`, omits `WIDE1-1`/`WIDE2-1` on RF if `speed > 200 km/h` or `altitude > 9000 m`.
* **Emergency SOS:** **Menu → `5. SOS EMERGENCY`** forces **`GPS_LIVE`** (even if in `MANUAL_FIXED`), **exact position (`posAmbiguity = 0`)**, and **all beacon fields (`0x0F`)**, transmitting every `60 s` via `WIDE1-1,WIDE2-1` + APRS-IS bypassing `CAD`, GPS wait, and Wi-Fi grace.
