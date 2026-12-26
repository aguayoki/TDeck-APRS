# Roadmap — CA3EAP T-Deck

[← Volver al `README.md`](../README.md)

Hoja de ruta de hitos macro para **TDeck-APRS** (**LilyGO T-Deck Plus**, ESP32-S3, LoRa UHF `433 MHz`, GPS, pantalla táctil, trackball, teclado QWERTY y MicroSD).
El seguimiento operativo diario, bugs y checklist de pruebas en terreno viven en [**GitHub Issues y Milestones**](https://github.com/aguayoki/TDeck-APRS/milestones); el historial detallado por versión está en [`CHANGELOG.md`](../CHANGELOG.md).

* **Última pre-release publicada:** `v0.2.0-beta.2` *(anterior: `v0.2.0-beta.1`, `v0.1.0-beta.6`)*
* **Rama `main` (`0.2.0-dev`):** cierre de **`v0.2.0-beta.3`** → **`v0.2.0`** estable
* **Rama `0.3.0-dev` *(en paralelo tras congelar alcance de `0.2.0`)*:** Modo Activador Agnóstico + actualización por MicroSD

---

## `v0.1.0-beta.6` *(Publicada — Estabilidad y Conectividad)*

Modo manual `HYB RF`/`HYB!`, roaming Wi-Fi *round-robin*, despertar PWM desacoplado de `_spiMutex`, deduplicación y backoff diferenciado en mensajería, cola ACK RF, watchdog APRS-IS (`90 s`), `AutoLog` SD + ring-buffer RTC y flasheador web con MD5.

---

## `v0.2.0` *(Cierre del Tracker Base — `beta.1` / `beta.2` publicadas → `beta.3` → estable)*

* **Ya implementado (`beta.1` + `beta.2`):**
  * Núcleo RF/energía (CAD `SF12`, `ccc/sss`, guard de vuelo `WIDE1-1`, comentario cada `3` balizas RF + `V/%`/`USB`, corte batería `3450/3300 mV`, compresión de spam Wi-Fi, DTI `=`, anti-eco `TCPIP`, Mic-E RX, plegado latino a ASCII).
  * Mensajería y UX (`APRSThursday`, `APSPOT`, cursor TB/táctil, *word-wrap*, `8` borradores LRU `Borr:`, límite `65 car.`, tipografía dinámica `size 2/1` *en evaluación*).
  * Filtro GNSS (`S >= 4`, `HDOP <= 5.0`, `3` épocas, anti-salto desde `lastGps*`), prioridad `EST. FIJA + AUTO_PRIO` (`GPS_LIVE > MANUAL > GPS_LAST`), política contextual de baliza (`polling 60 s` en `EST. FIJA`, gracia Wi-Fi `25 s`, `[MAN]`/`[LGPS]`/`[NO-FIX]`) y reloj QSO restringido a portada de `EST. FIJA`.
  * CI/CD (`set_version.py` + guard `defaults.h == tag` en `release.yml`).
* **Alcance final para `v0.2.0-beta.3` (`0.2.0-dev`, Milestone `v0.2.0`):**
  * Fecha/hora en globos del chat (`settimeofday()` UTC desde GPS + `history.tsv` de `5` columnas retrocompatible).
  * Minicápsula GPS (`34×16 px`, `● 12 A/M/L`) + atajo **`G`** (`AUTO_PRIO ↔ MANUAL_FIXED`) con prioridad `GPS_LIVE` en `SOS`.
  * Ambigüedad de posición APRS para privacidad (`Exacta` / `~2 km` / `~18 km`).
  * Retirar `APTEST` de la plantilla `APSPOT` *(spot real validado en `beta.1`/`beta.2`)*.
  * Auto-retorno `30 s` en menús estáticos, comentarios rápidos y refinamiento visual TX/ACK.
  * **Licencia `GPL-3.0-or-later`** (`LICENSE` + `THIRD_PARTY_NOTICES.md`) y documentación particionada en `docs/` (luego traducida a **EN/ES** junto al firmware y Estudio Web).
  * **Selector País/Región** para planes de banda de radioaficionados en **`433 MHz` (`70 cm`)**, independiente del idioma y con límites de potencia acordes a licencia ham y capacidades del hardware (`SX1262`).
  * **Sanitización** de coordenadas/datos de ejemplo en `include/defaults.h` y `tools/sd_preparer.html`.

---

## `v0.3.0` *(Rama `0.3.0-dev` — Modo Activador Agnóstico + Actualizador SD + Portal Web)*

* **Modo Activador agnóstico (`ActiveView::ACTIVATOR`):** perfil temporal en RAM (programa/etiqueta, referencia/cumbre opcional, `QRG`/modo, símbolo y **bloqueo de `CALL-SSID`**), constructor de baliza `CHECK-IN`/`QRT`, Mini-Log QSO en `/logs/` (`.adi` y `.csv`) y formulario guiado **`APSPOT`** (`WWFF`, `SOTA`, `POTA`, `SIOTA`). Compatible con **`VENTURAK`** y salidas libres sin catálogos externos.
* **Actualización de firmware desde MicroSD (`/firmware/update.bin`):** usando la librería `Update` sobre tabla dual-OTA (`app-only .bin`, verificación `MD5`/`SHA-256`, chequeo de batería/USB, LoRa en `SLEEP` y confirmación manual), más publicación del artefacto *app-only* en `release.yml`/`pages.yml` para agilizar beta testing *(sujeto a verificar `board_build.partitions` en `platformio.ini`)*.
* **Portal Web y Estudio Web *(en paralelo)*:** landing explicativa en GitHub Pages (`index.html`) + mejora del Estudio Web *stand-alone* (`tools/sd_preparer.html`), preparado para sumar `/refs/`, `.gpx` y `/logs/`.

---

## `v0.4.0` *(Catálogo Extensible `/refs/` + OTA Wi-Fi)*

* **Catálogo offline opcional (`/refs/`):** esquema genérico TSV con `ref` opcional (`programa, nombre, lat, lon, alt_m, ref_opcional`), lectura streaming por cercanía (Haversine), importador CSV/JSON en `sd_preparer.html` y `Target`/precarga hacia Modo Activador y `APSPOT`.
* **Actualización OTA por Wi-Fi HTTPS:** reutiliza el actualizador `Update` validado en MicroSD para descargar `firmware.bin` desde `firmware/latest.json` en GitHub Pages (selector de canal `estable`/`beta`, checksum obligatorio y resguardo de heap interno `>= 45 KB` antes de TLS).

---

## `v0.5.0+` / `v1.x` *(Evolución Posterior)*

* **Rutas y operación fija:** grabación y exportación de rutas **`.gpx`** en `/routes/` (expediciones *multi-día* en **`VENTURAK`**), visor/descarga de `.adi`/`.csv` y `.gpx` en Estudio Web, modo **`iGate RX`** opcional (`EST. FIJA` + Wi-Fi) y **`Digipeater` fill-in (`WIDE1-1`)**.
* **Mensajería avanzada:** cliente **Winlink (`WLNK-1` / APRSLink)** sobre APRS (`/winlink/`), Mic-E saliente opcional y TNC KISS por USB-C Serial.

---

## Fuera de Alcance (Hardware T-Deck Plus)

* **Bluetooth Classic (`SPP`)** *(no soportado en ESP32-S3)* y **BLE KISS/NMEA** *(alto consumo de RAM interna/batería)*.
* **Sensores externos I2C (`BME280`/`BMP280`/`BME680`) y `WX TX`** *(bus compartido con teclado/táctil)*.
* **Bandas `2m` (`144–148 MHz`) / `915 MHz`**, **Meshtastic/MQTT**, periféricos externos (PA 1 W, PTT, ventilador, linterna) y **Portal Wi-Fi SoftAP temporal**.
* **Remapeo por software del botón lateral `RESET`** *(cableado al pin `EN` / `CHIP_PU`)*.
* **Reparticiones personalizadas de Flash** *(salvo adoptar una tabla dual-OTA estándar si `platformio.ini` actual solo contemplara una partición de aplicación)*.
