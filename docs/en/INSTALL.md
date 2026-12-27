# Installation & Getting Started — TDeck-APRS

[← Back to `README.md`](../../README.md) · [Español](../es/INSTALL.md)

## Requirements

* **LilyGO T-Deck Plus** (`433 MHz` / `70 cm` UHF, `16 MB` flash using standard dual-OTA `default_16MB.csv`) and a **data USB-C cable**.
* **Supported browsers:** Google Chrome, Brave, or Microsoft Edge *(required for Web Serial API and direct MicroSD folder access)*.
* **MicroSD card** formatted as **FAT32** *(optional; without SD, settings save in internal device memory and chat history stays in `RAM` for the current session)*.

---

## Step 1: Flash Firmware over USB-C

1. Open the **4-view Web Studio** at [**https://aguayoki.github.io/TDeck-APRS/**](https://aguayoki.github.io/TDeck-APRS/) and select **`4. USB Flash`** *(defaults to **EN**; toggle **EN | es** in the top-right corner)*.
2. Keep **"Latest published release (GitHub Pages)"** (`aguayoki/TDeck-APRS`) and address **`0x0 (Full Merged Image)`** *(served from GitHub Pages via `firmware/latest.json` to avoid CORS issues)*.
   * Local `.bin` uploads autodetect merged images (`0xE9` / `0xE9`) and verify **MD5** after flashing (`esptool-js@0.4.5`).
   * Safety options: **Full flash erase** *(clears saved device settings)* and **Use compression** *(keep OFF on USB-C if unstable)*, keeping `flashSize`, `flashMode`, and `flashFreq` set to `keep`.
3. Connect the T-Deck via USB-C and click **`Connect USB-C & Flash Firmware`**.
4. Pick the ESP32-S3 serial port (`USB JTAG/serial debug unit`) and wait for completion and reboot.

> **Bootloader recovery:** if the port fails to enter flash mode automatically, turn the T-Deck off, hold the **Trackball click** while switching it on, then flash again. If the screen stays dark after flashing, cycle the physical `ON/OFF` switch.
>
> **Side `RESET` button:** on enclosures exposing this physical button, it is hardwired to ESP32-S3 `EN` (`CHIP_PU`) and **cannot be remapped in software**. To avoid accidental resets in the field, trim/remove the keycap or use a recessed pinhole enclosure; you can always reboot with the `ON/OFF` switch.

---

## Step 2: Configure Device & Prepare Offline Maps

Choose either the guided **`1. Setup Wizard`** *(5 inline steps: Welcome → Firmware → SD Card → Radio & Beacon → Location & Save)* or jump straight to **`2. Configuration`** *(7 sections with sticky navigation and `?` hover/focus tooltips)*:

1. **With MicroSD:** insert your FAT32 card into your computer, click **`Select SD Folder`** in the top bar, and grant read/write access.
2. Under **`1. Setup Wizard`** or **`2. Configuration`**:
   * **Callsign / Base SSID:** factory `N0CALL-7` blocks TX until you enter your licensed callsign; APRS-IS passcode is computed automatically.
   * **LoRa `70 cm` Region (ITU) & Frequency:** choose `ITU R1`, `ITU R2`, `ITU R3`, or `Custom (420–450 MHz)` *(warns outside `430–440 MHz` for bandplan/SWR)*. **Ham TX power:** `10 dBm` (`Eco`) up to `22 dBm`.
   * **Device & Studio Language:** **`EN` (`1`, default)** or `ES` (`0`), independent of RF region *(also row `0` in on-device Settings)*.
   * **Beacon Fields & RF Text Every:** toggle Course/Speed, Altitude, `[MAN]/[LGPS]` tag, and Battery/USB (`beaconFieldsMask`), and choose full comment cadence on RF (`Always (1)`, `Every 2nd`, or `Every 3rd`). Comment length adjusts dynamically from `42` up to `67` characters, with live preview showing a neutral `0000.00N/00000.00E` sample while base coordinates are unset.
   * **Base Location:** starts unset (`0.0, 0.0`); enter a `4`- or `6`-char **Maidenhead Grid**, click **`Clear Grid`** to unset, or double-click the map in **`3. SD Maps`**.
   * **APRS Ambiguity:** `Exact (0)`, `~185 m (1)`, `~1.8 km (2)`, or `~18.5 km (3)` *(`SOS` always sends exact coordinates)*.
   * **UTC Offset (`-12..+14`)**, **GPS Speed** (`Auto 9600/38400`), **Wi-Fi** (up to 3 profiles), and **Thunderforest API key** *(recommended for fast offline tiles)*.
3. Under **`3. SD Maps`**, choose active layers (`/maps/layers.json`) and optional auto-layer switching by operating mode.
4. Click **`Save Config to SD`** or **`Config + 5km Map Pack`** to write `/config/tdeck.json`, `/maps/layers.json` (and `/maps/apikey.txt`), and initial `RGB565` tiles. **`/maps/osm` downloads automatically only from the T-Deck over Wi-Fi.**
5. Insert the MicroSD into the T-Deck and power on: it imports `/config/tdeck.json` into internal device memory and loads `/maps/layers.json`.

*(Without linking an SD card, click **`Download tdeck.json`** to copy it later to `/config/tdeck.json`, or configure everything directly on the T-Deck under **Menu → Settings**.)*

---

## Local Build (Developers)

```bash
git clone https://github.com/aguayoki/TDeck-APRS.git
cd TDeck-APRS
git checkout v0.2.0-beta.3   # or 'main' for active development (0.2.0-dev.*)
pio run
pio run --target upload && pio device monitor -b 115200
```

| Source tree state | Compiled `FW_VERSION` | `AutoLog` SD + RTC |
| :--- | :--- | :---: |
| Clean exact tag (`v0.2.0-beta.3` / `beta.4`) | `0.2.0-beta.3` / `0.2.0-beta.4` | `ON` (`-beta`) |
| Clean stable or RC tag (`v0.2.0`, `v1.0.0-rc.1`) | `0.2.0` / `1.0.0-rc.1` | `OFF` *(excluded)* |
| Clean commit on `main` | `<core>-dev.YYYYMMDD.g<hash>` | `ON` (`-dev`) |
| Dirty working tree | `<core>-dev.YYYYMMDD.g<hash>.d<HHMM>` | `ON` (`-dev`) |
| ZIP/tarball without `.git` | Literal value in `include/defaults.h` | Per `-dev` / `-beta` |

* Override locally via `TDECK_FW_VERSION` or `TDECK_AUTO_DEBUG_LOG=0|1` before `pio run`.
* Post-build merged image (`scripts/merge_bin.py`): `.pio/build/<env>/CA3EAP-TDeck-merged.bin` (`0x0`).
* **Partition table (`platformio.ini`):** `default_16MB.csv` provides dual-OTA app partitions, ready for SD updates (`/firmware/update.bin` in `v0.3.0`) and Wi-Fi HTTPS OTA (`v0.4.0`).
