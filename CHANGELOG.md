# Changelog

Todos los cambios relevantes de **TDeck-APRS** se documentan en este archivo.
La hoja de ruta y próximos hitos están en [`docs/ROADMAP.md`](docs/ROADMAP.md).

## [Unreleased]

### Planeado para `0.2.0-beta.1` (Núcleo RF y Energía)
- **Radio:** CAD (`Listen-Before-Talk`) en `SX1262` antes de transmitir en LoRa `SF12`.
- **Radio:** rumbo y velocidad (`ccc/sss`) en balizas TX para `BICICLETA` y `CONDUCIR`.
- **Radio:** guard de vuelo para omitir `WIDE1-1` con `velocidad > 200 km/h` o `altitud > 9000 m`.
- **Radio:** comentario cada *N* balizas y voltaje opcional en comentario/telemetría.
- **Energía:** protección por voltaje bajo de batería Li-Po 1S (aviso crítico + *sleep* protector).
- **Logs:** recorte de spam `WiFi try` cuando no hay red disponible.

### Planeado para `0.2.0-beta.2` (Compatibilidad RX y Release Prep)
- **Radio:** decodificación **Mic-E** en RX (`'` / `` ` ``).
- **Mensajería:** preset rápido **`APRSThursday`** (`HOTG`) sobre `ANSRVR`.
- **Config:** auditoría de saneamiento de indicativos y espacios en `ConfigManager.cpp`.
- **Build:** automatizar `-DENABLE_AUTO_DEBUG_LOG=0` en `scripts/set_version.py` y workflows de release.

---

## [0.1.0-beta.6] - 2026-12-21

### Added
- **AutoLog SD + Captura RTC:** volcado automático por lotes en Core 0 (`/debug/auto_XXXX.log`, rotación a `128 KB`, máx. `5` archivos, pausa sin USB si batería `<= 15%`) y buffer circular de `3 KB` en `RTC_NOINIT_ATTR` con CRC32 (`/debug/crash_last.txt` ante resets anómalos y `/debug/prev_rst.txt` en `SW`), activo solo en compilaciones `-dev` / `-beta`.
- **Debug Log:** versión `v<FW_VERSION>` visible en el splash de arranque, menú, encabezado de consola y cabecera de logs exportados a SD (`# FW=v...`).
- **Radio / Mensajería:** cola anticolisión para ACKs por RF (`1,5 s`, path configurado) y tabla separada de estaciones RF detrás de iGate (`s_igateRfHeard`).
- **APRS-IS:** watchdog de lectura de `90 s` para detectar y reconectar sockets TCP mudos.

### Changed
- **UI:** renombrado **"Monitor RF"** a **"Debug Log"**.
- **Mensajería:** backoff dinámico diferenciado según ruta (`35/70/120 s` con gap `2 s` en APRS-IS puro; `60/120/180 s` con gap `8 s` en rutas RF/iGate).
- **Docs:** actualizados `README.md`, `GEMINI.md` y simplificado `docs/ROADMAP.md`.

### Fixed
- **Pantalla / Teclado:** despertar instantáneo por backlight PWM desacoplado de `_spiMutex`, drenaje del FIFO I2C del teclado (`drainKeyboardQueue()`) y ventanas de gracia (`300 ms` / `400 ms`) para evitar rebotes y teclas colgadas en Mensajería.
- **Mensajería:** recorte de espacios finales en `msgBody` antes de deduplicar y `markAcked()` booleano para evitar doble alerta sonora ante ACKs repetidos.

---

## [0.1.0-beta.5]

### Added
- **Transporte:** modo manual **`HYB RF` / `HYB!`** (`RF_WIFI_MAP = 3`: APRS solo por LoRa RF, Wi-Fi activo para mapas y NTP).
- **Wi-Fi:** roaming *round-robin* real entre los 3 perfiles y escaneo ordenado por RSSI descendente.
- **Mapas y Flasheo Web:** Estudio Web (`tools/sd_preparer.html`) con gestión de `/maps/layers.json`, auditoría/limpieza de teselas `403` y flasheo USB-C con verificación MD5 y autodetección de imagen *merged*.
- **Mensajería:** deduplicación entrante `(peer, msgId, text)` en ventana de `10 min`, soporte de bots (`SMSGTE`, `WXBOT`, `WHO-IS`, `ANSRVR`, etc.) y persistencia atómica en `/msgs/history.tsv`.