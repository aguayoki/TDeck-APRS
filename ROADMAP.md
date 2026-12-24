# Roadmap — CA3EAP T-Deck

Hoja de ruta de desarrollo para **TDeck-APRS** en **LilyGO T-Deck Plus** (ESP32-S3, LoRa UHF 433 MHz, GPS, pantalla táctil, trackball, teclado QWERTY y MicroSD).

* **Última pre-release publicada:** `v0.1.0-beta.6` *(publicada y en validación de estabilidad en terreno)*
* **Siguiente hito:** `v0.2.0` *(en dos pasadas: `0.2.0-beta.1` y `0.2.0-beta.2`)*

---

## `v0.1.0-beta.6` *(Publicada — Estabilidad y Conectividad)*

* [x] Modo manual **`HYB RF` / `HYB!`** (`RF_WIFI_MAP = 3`: APRS solo por LoRa RF, Wi-Fi activo para mapas y NTP).
* [x] Roaming Wi-Fi *round-robin* real y escaneo ordenado por RSSI descendente.
* [x] Versión visible (`v<FW_VERSION>`) en splash de arranque, menú y encabezado de **Debug Log** (renombrado desde *Monitor RF*).
* [x] Despertar instantáneo por backlight PWM desacoplado de `_spiMutex`, drenaje FIFO de teclado y ventanas de gracia.
* [x] Deduplicación entrante `(peer, msgId, text)`, backoff diferenciado (`IS` vs. `RF`), cola ACK RF (`1,5 s`) y watchdog APRS-IS (`90 s`).
* [x] Diagnóstico `RST:` + `AutoLog` por lotes en MicroSD y buffer `RTC_NOINIT_ATTR` (activo en builds `-dev`/`-beta`).
* [x] Flasheador web (`tools/sd_preparer.html`) con verificación MD5 y autodetección de imagen *merged*.

---

## `v0.2.0` *(Núcleo RF, Energía y Compatibilidad RX — Paridad `CA2RXU`)*

### `0.2.0-beta.1` *(1.ª pasada — Núcleo RF y Energía)*

* [ ] **CAD (Listen-Before-Talk)** en `SX1262` antes de transmitir en LoRa `SF12` para reducir colisiones half-duplex y errores `ERR -7`.
* [ ] **Rumbo y velocidad (`ccc/sss`)** en balizas TX para los modos `BICICLETA` y `CONDUCIR`.
* [ ] **Guard de vuelo:** omitir `WIDE1-1` si `velocidad > 200 km/h` o `altitud > 9000 m`.
* [ ] **Comentario cada *N* balizas** (ahorro de tiempo de aire en `SF12`) y voltaje opcional en comentario/telemetría.
* [ ] **Protección por voltaje bajo** de batería Li-Po 1S (aviso crítico + *sleep* protector).
* [ ] **Recorte de spam `WiFi try`** en logs cuando no hay red disponible.

### `0.2.0-beta.2` *(2.ª pasada — Compatibilidad RX y Preparación de Release)*

* [ ] **Decodificación Mic-E en RX** (`'` / `` ` ``) para visualizar handies y móviles comerciales en lista y mapa.
* [ ] **Preset rápido `APRSThursday`** (`HOTG`) sobre `ANSRVR`.
* [ ] Auditoría de saneamiento de indicativos y espacios en `ConfigManager.cpp`.
* [ ] Automatizar `-DENABLE_AUTO_DEBUG_LOG=0` en `scripts/set_version.py` y workflows de release.

---

## `v0.3.0` *(Modo Activador + `APSPOT` + Mejoras de UX)*

* [ ] **Pantalla / Modo Activación (`ActiveView::ACTIVATOR`):** vista dedicada para terreno (estilo `EST. FIJA` / Shack), reutilizando reloj UTC/Local, Grid Maidenhead, altitud, contador/registro rápido de QSOs, frecuencia y batería sin alterar `OperatingMode`.
* [ ] **Envío guiado de spots vía bot `APSPOT`:** plantilla rápida (referencia manual + historial reciente, frecuencia, modo, comentario y acción `QRT`/re-spot) usando mensajería APRS estándar con confirmación `ACK`.
* [ ] Dar de alta **`APSPOT`** en `isKnownMessagingBot()` y en la lista de bots rápidos.
* [ ] **Refinamiento visual** del indicador TX/ACK en la cápsula de transporte.
* [ ] **Comentarios/estados rápidos** seleccionables y auto-retorno opcional desde menús estáticos tras `30 s`.

---

## `v0.4.0` *(Catálogo Extensible de Referencias — `*OTA` y Programas Locales)*

* [ ] **Esquema genérico offline en MicroSD (`/refs/`):** manifiesto ligero + archivos TSV compactos agnósticos del programa (`*OTA` y programas locales como **`AVENTURAK`**).
* [ ] **Lectura streaming** desde MicroSD filtrando las *N* referencias más cercanas por Haversine (sin presionar RAM interna ni PSRAM).
* [ ] **Importador/gestor en `tools/sd_preparer.html`** para normalizar planillas CSV/JSON al formato TSV de `/refs/`.
* [ ] **Visualización en mapa táctico, `Target` directo** (rumbo y distancia al punto) y precarga automática hacia el formulario de `APSPOT`.

---

## Evolución Posterior (`v0.5.0+` / `v1.x`)

* **Operación fija y rutas (`v0.5.0`):**
  * [ ] **Registro de rutas `.gpx`** en PSRAM con exportación a `/routes/` y visualización en el Estudio Web.
  * [ ] Modo **`iGate RX`** opcional (solo en `EST. FIJA` con Wi-Fi activo).
  * [ ] Modo **`Digipeater` fill-in (`WIDE1-1`)** con buffer de deduplicación RX (`25–30 s`).
* **Mensajería avanzada:**
  * [ ] **Cliente Winlink (`WLNK-1` / APRSLink)** sobre APRS con almacenamiento en `/winlink/`.
  * [ ] Codificación Mic-E saliente opcional.
  * [ ] TNC KISS por USB-C Serial (según demanda).

---

## Fuera de Alcance (Hardware T-Deck Plus)

No se contemplan funciones exclusivas de otras placas o incompatibles con el T-Deck Plus *standalone*:

* **Bluetooth Classic (`SPP`)** *(no soportado en hardware por ESP32-S3)*.
* **BLE KISS/TNC y NMEA por BLE** *(alto consumo de RAM interna crítica y batería; innecesario con pantalla y teclado propios)*.
* **Sensores externos I2C (`BME280`/`BMP280`/`BME680`) y `WX TX`** *(equipo cerrado con bus I2C compartido entre teclado y táctil)*.
* **Banda `2m` (`144–148 MHz`) / `915 MHz`** y periféricos externos (ventilador, PA 1 W, PTT, linterna/LEDs).
* **Reparticionado de Flash** y **Portal Wi-Fi SoftAP temporal**.