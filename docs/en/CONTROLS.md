# Physical Controls & Keyboard Shortcuts — TDeck-APRS

[← Back to `README.md`](../../README.md) · [Español](../es/CONTROLS.md)

| Action | Control / Key | Description |
| :--- | :--- | :--- |
| **Cycle Transport** | **Tap top capsule (`tx = 231..284`)** / **`W`** | Cycles `RF ONLY` → `HYB RF (MAP)` → `HYBRID` → `APRS-IS` *(outside chat)*. |
| **Toggle GPS / Manual** | **`G`** | Toggles **`AUTO_PRIO (A)` ↔ `MANUAL_FIXED (M)`** (warns if manual coords unset; `LAST_GPS (L)` is set in Settings). |
| **Global Station Filter** | **`F`** / **`F:...` pill** / **`FILTER`** | Cycles `ALL`, `RF`, `IS`, `MSG`, `OBJ`, `WX` across Home, List, and Map *(TB Left/Right in List)*. |
| **Lock / Unlock** | **Hold Trackball (`1.5 s`)** | Locks touch, keyboard, and trackball; shows orange padlock in top bar. |
| **Debug Log** | **`D`** / **Menu → `6. Debug Log`** | Opens RF/IS/GPS/SYS console *(outside chat; export button shows dimmed `NO SD` without MicroSD)*. |
| **Screenshot** | **`P`** | Saves `320×240` BMP to `/screenshots/scr_XXXX.bmp` on MicroSD. |
| **Keyboard Backlight** | **`Alt + B`** | Native hardware toggle inside the QWERTY keyboard controller. |
| **Send Beacon** | **`T`** | Sends immediate beacon (**`2 s`** debounce prevents double-fire; shows `[MANUAL]`/`[LAST GPS]` toast when not `GPS_LIVE`). |
| **Mark QSO Start** | **Tap top clock** *(`FIXED` home only)* or **`Q`** | Records UTC/Local QSO start time *(top tap ignored on other views, mobile modes, DebugView, and modals)*. |
| **Clear Target** | **`X`** or tap `TGT` pill | Stops active navigation target. |
| **Screen Sleep** | **`Z`** | Turns TFT backlight off (PWM `0`) while radios keep running *(outside chat)*. |
| **Wake Screen** | **Trackball click** / touch / any key | Wakes backlight instantly without triggering underlying controls. |
| **Menu Auto-Return** | *(auto, `30 s`)* | Returns to Home after `30 s` idle in `Menu` or resting `Settings` *(disabled during editing, modals, Map, List, Chat, or Debug Log)*. |
| **Quick Navigation** | **`1`–`5`** / **`H` `L` `C` `M` `S`** | Jumps to Home, Stations, Inbox, Map, Menu *(in chat, `1`–`5` only when draft is empty)*. |
| **New Chat / Bot Presets** | **`+ NEW`** *(Inbox)* | Lists `4` quick blank bots (`SMSGTE`, `WXBOT`, `WHO-IS`, `ANSRVR`), cyan `?`-prefilled presets **`CA2RXU-15`** & **`CA3EAP-12`** *(opens with `?`, cursor `1`, toast `ready (Enter=TX)`, no auto-TX)*, **`APRSThursday`**, **`APSPOT`**, and custom callsign. |
| **Chat Controls** | **TB L/R** / tap box, **TB Up/Dn**, **`Tab`** / header, **`Enter`**, **`ESC`** | Move cursor (`size 2 <= 25`, `size 1` wrapped `> 25`), scroll history (`DD/MM HH:MM`), edit peer *(`@` via `Sym+P`)*, send *(whitespace-only messages trimmed & blocked)*, save draft (`8` LRU slots). Hard limit `65` chars. |
| **Map Controls** | **`I`/`O`** or **`+`/`-`**, **`L`**, **`F`**, **`Space`/`0`** | Zoom in/out, cycle enabled layers (`/maps/layers.json`), cycle global filter, recenter on position. Without SD, displays `Map needs SD card (FAT32)`. |
| **Settings Rows** | **`Click`/`EDIT`**, **`<`/`>`** or **`-`/`+`**, **`OK`** | Unlocks selector/text rows *(row `0`: `Language / Idioma`; includes `RF Text Every` (`Always (1)` / `Every 2` / `Every 3`), `Beacon: Course/Spd`, `Beacon: Altitude`, `Beacon: [MAN/LGPS]`, `Beacon: Bat / USB`, `APRS Ambiguity`, `LoRa 70cm Region`, `Custom Freq MHz`, `GPS Speed`, and `Sync SD Card` / `[NO SD]`)*. |
| **Settings Text Editor** | **TB L/R** (`75 ms`), **TB Up/Dn**, **Tap box (`ty = 170..203`)**, **`Enter`/`SAVE`**, **`ESC`/`CANCEL`** | Responsive `312×48` editor for `APRS Comment` (`42..67` chars) & all text fields: `size 2` (`<= 25`) / `size 1` (`26..50` 1 line, `51..67` 2-line wrap), vertical cyan cursor, **Up/Down** line jump when wrapped, counter pill (`yellow <= 10` if `maxLen >= 20`, red at `0`, `(+N)` if over limit), and limit toast (`1.5 s` cooldown). |
| **Debug Log Controls** | **TB Up/Dn**, **`F`/L-R**, **`Space`**, **`C`**, **`S`**, **`ESC`/`D`** | Scroll, filter, pause/resume, clear, export to SD *(shows `NO SD` if unmounted)*, exit. |
