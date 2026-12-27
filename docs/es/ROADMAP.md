# Roadmap — TDeck-APRS

[← Volver al `README.es.md`](../../README.es.md) · [English](../en/ROADMAP.md)

Hoja de ruta macro de **TDeck-APRS** (**LilyGO T-Deck Plus**, ESP32-S3, LoRa UHF `70 cm`, GPS, táctil, trackball, teclado QWERTY y MicroSD).
El seguimiento diario vive en [**GitHub Issues y Milestones**](https://github.com/aguayoki/TDeck-APRS/milestones); el detalle por versión en [`CHANGELOG.md`](../../CHANGELOG.md).

* **Última pre-release publicada:** `v0.2.0-beta.3`
* **Rama `main` (`0.2.0-dev`):** **`v0.2.0-beta.4`** (`i18n` EN por defecto + balizas configurables/fixes + editor responsivo en Configuración + UX sin SD + presets `?` + Estudio Web de 4 vistas + docs bilingües) → **QA navegador y capturas** → **`v0.2.0` estable**
* **Rama `0.3.0-dev` *(tras congelar `v0.2.0`)*:** Modo Activador Agnóstico + actualizador SD + Portal Web

---

## `v0.2.0` *(Cierre del Tracker Base — `beta.1`–`beta.3` publicadas → `beta.4` → estable)*

* **Publicadas (`beta.1` + `beta.2` + `beta.3`):**
  * Núcleo RF/energía (`SF12` CAD, `ccc/sss`, guard de vuelo, Mic-E RX, corte `3450/3300 mV`, anti-eco `TCPIP`, `foldLatinToAscii()`), mensajería (`APRSThursday`, `APSPOT`, cursor/borradores/*word-wrap*/`65` car., TSV `5` col. + RTC GPS).
  * Filtro GNSS (`S >= 4`, `HDOP <= 5.0`, anti-salto), política contextual TX, barra superior Propuesta A (`25/31 px` `A/M/L`, `pw = 50`, `USB` `0x02F3`), tecla **`G`**, override `SOS`, ambigüedad (`0..3`), regiones ITU `70 cm` / custom `420–450 MHz`, auto-retorno `30 s`, `GPL-3.0-or-later` y corrección **`CE2RXU`** / `CA2RXU-15`.
* **Listo en `0.2.0-dev` para `v0.2.0-beta.4`:**
  * **`i18n` EN/ES completo en firmware** (`src/ui/Strings.h`, `17999 B`, **`EN` por defecto**, fila `0`, lenguaje natural), docs bilingües (`README.md`/`README.es.md`, `docs/en/`, `docs/es/`, `field-report-en.yml`).
  * Campos de baliza configurables (`beaconFieldsMask`), `Texto RF cada` (`Todas (1)` / `2` / `3`), presupuesto dinámico (`42..67` car.), `StationInfo::comment[80]` con `2` líneas en mapa y **editor responsivo de texto en Configuración** con cursor en trackball/táctil y `setEditLimitFmt`.
  * **Presets `?` en `+ NUEVO`** (`CA2RXU-15`, `CA3EAP-12` vía `activateNewChatItem()`, `kQuickBots[4]`), **UX limpia sin SD** (`Mapa requiere SD (FAT32)`, avisos RAM, `SIN SD` / `[SIN SD]`, `isError = false`) y fix `ON R1..R3`.
  * Fixes de los logs `CA3AHT-7` / `CA3EAP-7` (Alonso **`CA3AHT`**): `.trim()` en mensajes vacíos, velocidad en `2` épocas + anti-drift, batería `24 ms` + skip TX + slew `-40 mV/3 s`, debounce manual `2 s`, sanitización `ViewDebug`/`MapManager`.
  * **Estudio Web rediseñado de 4 vistas (`tools/sd_preparer.html`, `170101 B`):** `1. Asistente` integrado de 5 pasos, `2. Configuracion` en 7 secciones con tooltips `?` y `Descargar tdeck.json`, `3. Mapas SD` como única vista dividida con Leaflet, `4. USB Flash` (`esptool-js@0.4.5` + MD5), cajón de log colapsable, muestra neutra `0000.00N/00000.00E`, claves `tdeck_aprs_*` y UI 100% EN/ES.
* **Pendiente antes de `v0.2.0` estable:**
  * **QA del Estudio Web en navegador:** ejecutar `node --check` y validar las 4 vistas en Chrome/Brave/Edge (flasheo Web Serial, SD, `Descargar tdeck.json` y migración `3eap_tdeck_*`).
  * **Capturas y diagramas (`docs/images/`):** pantallas `320×240` en inglés con tecla `P` + diagrama anotado de la barra superior.
  * **Validación en terreno** en issues abiertos (`#2`–`#7`, `#9` y checklist `beta.4` / `CA3AHT-7`).

---

## `v0.3.0` *(Rama `0.3.0-dev` — Modo Activador Agnóstico + Actualizador SD + Portal Web)*

* **Modo Activador agnóstico (`ActiveView::ACTIVATOR`):** perfil temporal en RAM (programa/etiqueta, referencia opcional, `QRG`/modo, símbolo, **bloqueo `CALL-SSID`**), balizas `CHECK-IN`/`QRT`, Mini-Log QSO `/logs/` (`.adi`/`.csv`) y formulario guiado **`APSPOT`** (`WWFF`, `SOTA`, `POTA`, `SIOTA`). Compatible con **`VENTURAK`**.
* **Actualizador MicroSD (`/firmware/update.bin`):** usa la tabla dual-OTA **`default_16MB.csv`** ya configurada en `platformio.ini`, hash `MD5`/`SHA-256`, verificación de energía, LoRa en `SLEEP` y confirmación manual.
* **Portal Web (`index.html`):** landing dedicada junto al Estudio Web de 4 vistas (`tools/sd_preparer.html`).

---

## `v0.4.0` *(Catálogo `/refs/` + OTA Wi-Fi HTTPS)*

* Catálogo offline opcional TSV en `/refs/` (streaming Haversine, importador web, precarga Activador/`APSPOT`).
* OTA Wi-Fi HTTPS desde `firmware/latest.json` en GitHub Pages (`>= 45 KB` heap interno pre-TLS).

---

## `v0.5.0+` / `v1.x` *(Evolución Posterior — Deseables Pre-1.0)*

* **Telemetría APRS Base-91 configurable (`tlmMode`):** selector `TEXTO` / `MINIMO` / `B91 SOLO IS` / `B91 IS+RF` para hacer opcional el voltaje/`USB` en el comentario (manteniendo `[MAN]`/`[LGPS]` por seguridad) y enviar `|ss1122334455bb|` (`Vbat mV`, `0` en `USB`, `RSSI` LoRa, sats, `RSSI` Wi-Fi o `SNR`, `OperatingMode`, `8` bits de estado), emitiendo `PARM`/`UNIT`/`EQNS`/`BITS` solo por `APRS-IS` (al conectar y cada `24 h`).
* **Rutas `.gpx`** (`/routes/`), exportador web, `iGate RX` / `Digipeater` fill-in (`WIDE1-1`), **Winlink (`WLNK-1`)**, Mic-E saliente y TNC KISS USB-C.

---

## Fuera de Alcance (Hardware T-Deck Plus)

* **Bluetooth Classic (`SPP`)** y **BLE KISS/NMEA**, **sensores I2C externos (`BME280`/`BMP280`) y `WX TX`**, **bandas `2m` / `915 MHz`**, **Meshtastic/MQTT**, PA/PTT/ventilador/linterna, **SoftAP temporal** y **remapeo del botón `RESET`** *(cableado a `EN`/`CHIP_PU`)*.
