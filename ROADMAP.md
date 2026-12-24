# Roadmap — CA3EAP T-Deck

Hoja de ruta de desarrollo para **TDeck-APRS** en **LilyGO T-Deck Plus** (ESP32-S3, LoRa UHF 433 MHz, GPS, pantalla táctil, trackball, teclado QWERTY y MicroSD).

- **Pre-release actual:** `v0.1.0-beta.6` *(en validación de estabilidad en terreno)*
- **Objetivo `v0.2.0`:** Equiparar optimizaciones de radio LoRa y mensajería con `LoRa_APRS_Tracker` y cerrar estabilidad base.

---

## `v0.1.0-beta.6` *(Actual)*

- [x] Modo manual **`HYB RF` / `HYB!`** (`RF_WIFI_MAP = 3`: APRS solo por LoRa RF, Wi-Fi activo para mapas y NTP).
- [x] Roaming Wi-Fi *round-robin* real y escaneo ordenado por RSSI descendente.
- [x] Versión visible (`v<FW_VERSION>`) en splash de arranque y encabezado de **Debug Log** (renombrado desde *Monitor RF*).
- [x] Despertar instantáneo por backlight PWM desacoplado de `_spiMutex`, drenaje FIFO de teclado y ventanas de gracia.
- [x] Deduplicación entrante `(peer, msgId, text)`, backoff diferenciado (`IS` vs. `RF`), cola ACK RF (`1,5 s`) y watchdog APRS-IS (`90 s`).
- [x] Diagnóstico `RST:` + `AutoLog` por lotes en MicroSD y buffer `RTC_NOINIT_ATTR` (activo en builds `-dev`/`-beta`).
- [x] Flasheador web (`tools/sd_preparer.html`) con verificación MD5 y autodetección de imagen *merged*.
- [ ] Validación final descartando reinicios anómalos.

---

## `v0.2.0` *(Optimización RF y Mensajería — Paridad `CA2RXU`)*

- [ ] **CAD (Listen-Before-Talk)** en `SX1262` antes de transmitir en LoRa `SF12` para reducir colisiones half-duplex y errores `ERR -7`.
- [ ] **Decodificación Mic-E en RX** (`'` / `` ` ``) para visualizar handies y móviles comerciales en lista y mapa.
- [ ] **Rumbo y velocidad (`ccc/sss`)** en balizas TX para los modos `BICICLETA` y `CONDUCIR`.
- [ ] **Protección por voltaje bajo** de batería Li-Po 1S (aviso crítico + *sleep* protector).
- [ ] **Comentario cada *N* balizas** (ahorro de tiempo de aire en `SF12`) y voltaje opcional en comentario/telemetría.
- [ ] **Guard de vuelo:** omitir `WIDE1-1` si `velocidad > 200 km/h` o `altitud > 9000 m`.
- [ ] Auditoría de saneamiento de indicativos y espacios en configuración.

---

## Prioridad de Producto — Modo Activador (`*OTA`)

Conjunto de funciones orientadas a activaciones en terreno (**SOTA / POTA / BOTAs / *OTA**), aprovechando la pantalla `320×240`, el teclado QWERTY y la MicroSD:

- [ ] **Referencias `*OTA` en mapas y base local:** carga/consulta de referencias cercanas (cumbre, parque, etc.) sobre el mapa táctico offline y lista rápida.
- [ ] **Pantalla / Modo Activación:** vista dedicada (estilo `EST. FIJA` / Shack, pero optimizada para terreno) con hora UTC, Grid Maidenhead, referencia activa, contador/registro rápido de QSOs y estado de radio/batería.
- [ ] **Envío de spots vía bot `APSPOT`:** plantilla guiada para enviar spots (referencia, frecuencia, modo y comentario) mediante mensajería APRS estándar con confirmación `ACK`.

---

## Evolución Posterior (`v1.x`)

- **Operación fija y red:**
  - [ ] Presets rápidos de **APRSThursday** (`HOTG`) sobre `ANSRVR`.
  - [ ] Modo **`iGate RX`** opcional (solo en `EST. FIJA` con Wi-Fi activo).
  - [ ] Modo **`Digipeater` fill-in (`WIDE1-1`)** con buffer de deduplicación RX (`25–30 s`).
  - [ ] Refinamiento visual del indicador TX/ACK en la cápsula de transporte.
- **Rutas y utilidades de campo:**
  - [ ] **Registro de rutas `.gpx`** en PSRAM con exportación a `/routes/` y visualización en el Estudio Web.
  - [ ] **Comentarios rápidos / status** seleccionables y notas locales por indicativo.
  - [ ] Auto-retorno opcional desde menús estáticos tras `30 s` de inactividad.
- **Mensajería avanzada:**
  - [ ] **Cliente Winlink (`WLNK-1` / APRSLink)** sobre APRS con almacenamiento en `/winlink/`.
  - [ ] Codificación Mic-E saliente opcional.
  - [ ] TNC KISS por USB-C Serial (según demanda).

---

## Fuera de Alcance (Hardware T-Deck Plus)

No se contemplan funciones exclusivas de otras placas o incompatibles con el T-Deck Plus *standalone*:

- **Bluetooth Classic (`SPP`)** *(no soportado en hardware por ESP32-S3)*.
- **BLE KISS/TNC y NMEA por BLE** *(alto consumo de RAM interna crítica y batería; innecesario con pantalla y teclado propios)*.
- **Sensores externos I2C (`BME280`/`BMP280`/`BME680`) y `WX TX`** *(equipo cerrado con bus I2C compartido entre teclado y táctil)*.
- **Banda `2m` (`144–148 MHz`) / `915 MHz`** y periféricos externos (ventilador, PA 1 W, PTT, linterna/LEDs).
- **Reparticionado de Flash** y **Portal Wi-Fi SoftAP temporal**.