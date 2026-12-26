# Roadmap — TDeck-APRS

[← Volver al `README.md`](../README.md)

Hoja de ruta de hitos macro para **TDeck-APRS** (**LilyGO T-Deck Plus**, ESP32-S3, LoRa UHF `70 cm` / `433 MHz`, GPS, pantalla táctil, trackball, teclado QWERTY y MicroSD).
El seguimiento operativo diario, bugs y checklist de pruebas en terreno viven en [**GitHub Issues y Milestones**](https://github.com/aguayoki/TDeck-APRS/milestones); el historial detallado por versión está en [`CHANGELOG.md`](../CHANGELOG.md).

* **Última pre-release publicada:** `v0.2.0-beta.2` *(anteriores: `v0.2.0-beta.1`, `v0.1.0-beta.6`)*
* **Rama `main` (`0.2.0-dev`):** **`v0.2.0-beta.3`** lista para build/pruebas → **`i18n` ES/EN completo** → **`v0.2.0`** estable
* **Rama `0.3.0-dev` *(separada tras congelar `0.2.0`)*:** Modo Activador Agnóstico + actualizador SD + Portal Web

---

## `v0.1.0-beta.6` *(Publicada — Estabilidad y Conectividad)*

Modo manual `HYB RF`/`HYB!`, roaming Wi-Fi *round-robin*, despertar PWM desacoplado de `_spiMutex`, deduplicación y backoff diferenciado en mensajería, cola ACK RF, watchdog APRS-IS (`90 s`), `AutoLog` SD + ring-buffer RTC y flasheador web con MD5.

---

## `v0.2.0` *(Cierre del Tracker Base — `beta.1` / `beta.2` publicadas → `beta.3` → `i18n` → estable)*

* **Publicadas (`v0.2.0-beta.1` + `v0.2.0-beta.2`):**
  * Núcleo RF/energía (CAD `SF12`, `ccc/sss`, guard de vuelo `WIDE1-1`, comentario cada `3` balizas RF + `V/%`/`USB`, corte batería `3450/3300 mV`, compresión de spam Wi-Fi, DTI `=`, anti-eco `TCPIP`, Mic-E RX, plegado latino a ASCII).
  * Mensajería y UX (`APRSThursday`, `APSPOT`, cursor TB/táctil, *word-wrap*, `8` borradores LRU `Borr:`, límite `65 car.`, tipografía dinámica `size 2/1`).
  * Filtro GNSS (`S >= 4`, `HDOP <= 5.0`, `3` épocas, anti-salto desde `lastGps*`), prioridad `EST. FIJA + AUTO_PRIO`, política contextual TX (`polling 60 s`, gracia Wi-Fi `25 s`, `[MAN]`/`[LGPS]`/`[NO-FIX]`) y reloj QSO restringido a portada de `EST. FIJA`.
  * CI/CD (`set_version.py` + guard `defaults.h == tag` en `release.yml`).
* **Listo en `0.2.0-dev` para `v0.2.0-beta.3`:**
  * Fecha/hora en globos del chat (`settimeofday()` UTC desde GPS + `history.tsv` de `5` columnas retrocompatible).
  * Barra superior rediseñada: minicápsula GPS Propuesta A (dinámica `25/31 px`, `● <sats> A/M/L`), cápsula transporte `pw = 50` (`touch 231..284`) y batería `bw = 30` con **`USB`** blanco sobre petróleo (`0x02F3`).
  * Atajo **`G`** (`AUTO_PRIO ↔ MANUAL_FIXED`), override **`GPS_LIVE`** + posición exacta en `SOS`, ambigüedad APRS (`0..3`), región ITU `70 cm` + frecuencia custom `420–450 MHz` (potencia ham `10–22 dBm`), retiro de `APTEST` en `APSPOT` (`CA2RXU-15` intacto) y auto-retorno `30 s` en menús estáticos.
  * Sanitización neutra (`defaults.h`, `main.cpp`, `TransportManager.cpp`, `ViewSettings.cpp`, `UIManager.cpp`, `sd_preparer.html`), toggle inicial `ES | EN` + `uiLang` persistido, licencia **`GPL-3.0-or-later`**, `docs/` particionado y `field-report.yml`.
* **Pendiente antes de `v0.2.0` estable *(Issues Milestone `v0.2.0`)*:**
  * Validación en terreno de `beta.2`/`beta.3` (barra superior, timestamps offline, atajo `G`, ambigüedad, GNSS exterior, Mic-E RX real, guard de vuelo, descarga batería `3450/3300 mV`, `APSPOT` real, UX `size 2/1` con más usuarios).
  * **Localización completa `i18n` (ES/EN)** *(como `v0.2.0-beta.4` o PR final pre-`v0.2.0`)*: tablas de cadenas en todas las vistas/toasts del firmware usando `uiLang`, traducción integral de `tools/sd_preparer.html` (logs/alertas/inventario/flash) y traducción de `README.md` + `docs/` (`en/` y `es/`).

---

## `v0.3.0` *(Rama `0.3.0-dev` — Modo Activador Agnóstico + Actualizador SD + Portal Web)*

* **Modo Activador agnóstico (`ActiveView::ACTIVATOR`):** perfil temporal en RAM (programa/etiqueta, referencia/cumbre opcional, `QRG`/modo, símbolo y **bloqueo de `CALL-SSID`**), constructor de baliza `CHECK-IN`/`QRT`, Mini-Log QSO en `/logs/` (`.adi` y `.csv`) y formulario guiado **`APSPOT`** (`WWFF`, `SOTA`, `POTA`, `SIOTA`). Compatible con **`VENTURAK`** y salidas libres sin catálogos externos.
* **Actualización de firmware desde MicroSD (`/firmware/update.bin`):** `platformio.ini` ya emplea **`default_16MB.csv`** (tabla estándar dual-OTA en flash `16 MB`, sin reparticionar). Usar librería `Update` sobre artefacto *app-only* (`firmware.bin` + hash `MD5`/`SHA-256` publicado por `release.yml`/`pages.yml`), verificación de batería/USB, LoRa en `SLEEP` y confirmación manual.
* **Portal Web y Estudio Web *(en paralelo)*:** landing explicativa en GitHub Pages (`index.html`) + mejora del Estudio Web *stand-alone* (`tools/sd_preparer.html`), preparado para sumar `/refs/`, `.gpx` y `/logs/`.

---

## `v0.4.0` *(Catálogo Extensible `/refs/` + OTA Wi-Fi)*

* **Catálogo offline opcional (`/refs/`):** esquema genérico TSV con `ref` opcional (`programa, nombre, lat, lon, alt_m, ref_opcional`), lectura streaming por cercanía (Haversine), importador CSV/JSON en `sd_preparer.html` y `Target`/precarga hacia Modo Activador y `APSPOT`.
* **Actualización OTA por Wi-Fi HTTPS:** reutiliza el motor `Update` validado en MicroSD descargando `firmware.bin` desde `firmware/latest.json` en GitHub Pages (selector de canal `estable`/`beta`, checksum obligatorio y resguardo de heap interno `>= 45 KB` antes de TLS).

---

## `v0.5.0+` / `v1.x` *(Evolución Posterior)*

* **Rutas y operación fija:** grabación y exportación de rutas **`.gpx`** en `/routes/` (expediciones *multi-día* en **`VENTURAK`**), visor/descarga de `.adi`/`.csv` y `.gpx` en Estudio Web, modo **`iGate RX`** opcional (`EST. FIJA` + Wi-Fi) y **`Digipeater` fill-in (`WIDE1-1`)**.
* **Mensajería avanzada:** cliente **Winlink (`WLNK-1` / APRSLink)** sobre APRS (`/winlink/`), Mic-E saliente opcional y TNC KISS por USB-C Serial.
* **Telemetría APRS configurable (`tlmMode`):** selector `TEXTO` / `MINIMO` / `B91 SOLO IS` / `B91 IS+RF` para hacer opcional el voltaje/`USB` en el comentario (liberando caracteres y manteniendo `[MAN]`/`[LGPS]` por seguridad) y enviar telemetría Base-91 comprimida (`Vbat mV` con `0` en `USB`, último `RSSI` LoRa, satélites, `RSSI` Wi-Fi o `SNR`, `OperatingMode` y `8` bits de estado), emitiendo `PARM`/`UNIT`/`EQNS`/`BITS` únicamente por `APRS-IS` (al conectar y cada `24 h`).

---

## Fuera de Alcance (Hardware T-Deck Plus)

* **Bluetooth Classic (`SPP`)** *(no soportado en ESP32-S3)* y **BLE KISS/NMEA** *(alto consumo de RAM interna/batería)*.
* **Sensores externos I2C (`BME280`/`BMP280`/`BME680`) y `WX TX`** *(bus compartido con teclado/táctil)*.
* **Bandas `2m` (`144–148 MHz`) / `915 MHz`**, **Meshtastic/MQTT**, periféricos externos (PA 1 W, PTT, ventilador, linterna) y **Portal Wi-Fi SoftAP temporal**.
* **Remapeo por software del botón lateral `RESET`** *(cableado al pin `EN` / `CHIP_PU`)*.
