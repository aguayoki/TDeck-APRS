# Roadmap — CA3EAP T-Deck

Hoja de ruta de desarrollo para **TDeck-APRS** en **LilyGO T-Deck Plus** (ESP32-S3, LoRa UHF 433 MHz, GPS, pantalla táctil, trackball, teclado QWERTY y MicroSD).

* **Última pre-release publicada:** `v0.2.0-beta.2` *(anterior: `v0.2.0-beta.1`)*
* **En desarrollo (`main` / `0.2.0-dev`):** `v0.2.0-beta.3` *(cierre UX, i18n EN y saneamiento de `0.2.0`)* → `v0.2.0` *(estable)*
* **Siguiente rama de desarrollo:** `0.3.0-dev` *(en rama dedicada para mantener limpio el testeo y cierre de `0.2.0`)*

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

## `v0.2.0-beta.1` *(Publicada — Núcleo RF, Energía, Mic-E y UX de Chat)*

* [x] **CAD (Listen-Before-Talk)** en `SX1262` ajustado para `SF12` (`4` intentos × `700–1200 ms`, *bypass* en SOS).
* [x] **Rumbo y velocidad (`ccc/sss`)** en balizas TX con GPS en vivo (`>= 4 km/h`).
* [x] **Guard de vuelo:** omite `WIDE1-1`/`WIDE2-1` si `velocidad > 200 km/h` o `altitud > 9000 m`.
* [x] **Comentario cada `3` balizas RF** y telemetría compacta de batería (`V/%` o etiqueta `USB` en alimentación externa).
* [x] **Protección por voltaje bajo** de batería Li-Po 1S en dos umbrales (`3450 mV` Wi-Fi OFF / `3300 mV` *deep sleep*).
* [x] **Recorte de spam `WiFi try`**, fix de carrera Core 0/1 en `loopRadio()`, cooldown anti-ráfaga en balizas sin canal y buffers ampliados en `DebugLog` (`140–180 B`).
* [x] **Decodificación Mic-E en RX** (`'`, `` ` ``, `0x1C`, `0x1D`, altitud `XXX}`, `[EMERG]` y estados cortos) y silencio de DTIs no posicionales (`>`, `<`, `T`, `?`, `#`, `*`).
* [x] **Balizas TX con DTI `=`**, filtro **anti-eco `TCPIP`** (protege `s_rfHeard` y omite `ACK` RF redundante) y **plegado latino a ASCII** (`foldLatinToAscii()` para UTF-8 / ISO-8859-1 / Win-1252).
* [x] **Presets rápidos `APRSThursday`** (`HOTG -> ANSRVR`) y **`APSPOT`** (`! POTA REF 146.520 FM APTEST`, cursor tras `REF`, alta en `isKnownMessagingBot()` y normalización `APSPOT-`).
* [x] **Edición de chat y borradores:** cursor vertical navegable con **trackball (`75 ms`)** y **toque directo** en caja de texto (y en cabecera de destinatario), **word-wrap** en globos (`46` car.) e input (`50` car. vía `computeComposeSpans()`), **`8` borradores LRU en RAM** con marca `Borr:` en bandeja, contador visual y bloqueo seguro de `65 car.`, y **tipografía dinámica (`size 2` `<= 25` / `size 1` `> 25`)**.
* [x] **Robustez en `MessageStore` y `ConfigManager`:** guard `gotSnap` en `rewriteHistoryToSd()`, coincidencia simétrica de `WHO-IS-`, `sanitizeCallsign()`/`trimInPlace()`, filtro `[A-Za-z0-9-]` en `SET_CALLSIGN`, validación de rangos y `sizeof(buf)` en `syncWithSd()`.
* [x] **Release automatizado:** `-DENABLE_AUTO_DEBUG_LOG=0|1` en `scripts/set_version.py` y guard `defaults.h == tag` en `.github/workflows/release.yml`.

---

## `v0.2.0-beta.2` *(Publicada — Filtro GNSS, Política TX y Fix Reloj QSO)*

* [x] **Filtro GNSS en `src/main.cpp`:** exige `location.isUpdated() && isValid()`, `S >= 4`, `0.0 < HDOP <= 5.0`, frescura (`<= 2000/3000 ms`), altitud `[-500, 50000] m`, confirmación en `3` épocas (`700–5000 ms`), guard anti-salto (`> 1,0 km` a `> 350 km/h`, o `> 300 m` en `<= 10 s`), re-anclaje tras `3` épocas consistentes, referencia anti-salto desde `lastGps*` (evita falsos rechazos en `MANUAL_FIXED`), guardado inmediato del primer fix en NVS y logs `FIX` / `FIX reancla` / `FIX omit` con cooldown.
* [x] **Prioridad `EST. FIJA + AUTO_PRIO` (`resolveActivePosition()`):** prefiere `GPS_LIVE > MANUAL > GPS_LAST` (solo fija `MANUAL` sobre GPS en `MANUAL_FIXED`) y restaura coordenadas desde `lastGps*` al volver a `GPS_LIVE`.
* [x] **Política contextual de baliza automática (`TransportManager.cpp` + `UIInput.cpp`):** `SOS` y `MANUAL_FIXED` emiten siempre; modos móviles exigen `GPS_LIVE`; `EST. FIJA` (`AUTO_PRIO` / `LAST_GPS`) hace polling GPS `60 s` antes de degradar; gracia inicial Wi-Fi de `25 s` en `AUTO_HYBRID`; etiquetas `[MAN]` / `[LGPS]` / `[NO-FIX]` solo sin `GPS_LIVE` y toasts manuales (`Baliza TX (MANUAL)` / `Baliza TX (ULT.GPS)`).
* [x] **Reloj QSO en barra superior solo en `EST. FIJA` (`UIInput.cpp`):** restringe el toque sobre el reloj (`tx = 134..186, ty <= 23`) a `ActiveView::MAIN_TRACKER` con `OperatingMode::FIXED` y sin `DebugView`/modales activos *(validado en terreno)*.

---

## `v0.2.0-beta.3` *(En desarrollo — `0.2.0-dev`: Cierre UX, i18n EN y Saneamiento antes de `v0.2.0` estable)*

### Por implementar en `0.2.0-dev`

* [ ] **Fecha y hora en globos del chat (`MessageStore.cpp` + `ViewMessaging.cpp` + `main.cpp`):** sincronizar `settimeofday()` UTC desde GPS (modo `SOLO RF`), añadir `uint32_t epochUtc` a `AprsMessage`, persistencia retrocompatible de `5` columnas en `/msgs/history.tsv` (`4` columnas previas → `0`) y render `"DD/MM HH:MM"` alineado a la derecha en la cabecera del globo.
* [ ] **Cápsula GPS (`● 12 A/M/L`) y atajo `G` (`UIManager.cpp` + `UIInput.cpp`):** minicápsula de `34×16 px` que conserva punto de fix y número de satélites junto a la letra de modo (`A` = `AUTO_PRIO`, `M` = `MANUAL_FIXED`, `L` = `LAST_GPS`); tecla **`G`** para alternar `AUTO_PRIO ↔ MANUAL_FIXED` con guardado en NVS/SD *(en `SOS` prioriza siempre `GPS_LIVE` si está disponible)*.
* [ ] **Ambigüedad de posición GPS/APRS (privacidad):** selector en Configuración (`Exacta` / `~1,8 km` / `~18 km`) aplicando espacios estándar APRS en latitud/longitud al emitir balizas.
* [ ] **Plantilla `APSPOT` en modo producción:** quitar **`APTEST`** de `! POTA REF 146.520 FM APTEST` → **`! POTA REF 146.520 FM`** para evitar pérdida de spots reales en `dev.pota.app`.
* [ ] **Pulido UX final de `0.2.0`:** auto-retorno opcional desde menús estáticos tras `30 s`, comentarios rápidos y refinamiento visual del indicador TX/ACK en la cápsula de transporte.
* [ ] **Localización al inglés (firmware + Estudio Web):** traducir textos, menús, avisos y etiquetas del firmware y de `tools/sd_preparer.html` al inglés como cierre de `v0.2.0`.
* [ ] **Saneamiento de datos de ejemplo:** reemplazar coordenadas, indicativos y otros valores personales por defecto en `include/defaults.h` y `tools/sd_preparer.html` por ejemplos genéricos neutros.

### Validación pendiente antes de `v0.2.0` estable

* [x] **Arranque bajo techo en `EST. FIJA + AUTO_PRIO`** *(build `0.2.0-dev.20261226.g21fb7b5.d0025`)*: `polling GPS (60s)` → `WiFi OK` / `IS OK` → `fallback pos` en `[62]` → `TX OK ... [MAN] USB` por APRS-IS.
* [x] **Reloj QSO, `APSPOT` y UX de chat** *(validados inicialmente por `CA3EAP` y `CA3AHT`)*.
* [ ] **Prueba exterior del filtro GNSS:** primer fix `GPS_LIVE` (`S >= 4`, `HDOP <= 5.0`), rechazo `FIX omit` ante `S:3` o salto cinemático, y espera silenciosa en `CAMINAR` sin fix.
* [ ] **Muestra real Mic-E RX** en terreno (handy/tracker comercial por RF o APRS-IS) y **guard de vuelo** (`> 200 km/h` o `> 9000 m`).
* [ ] **Prueba de descarga real** sobre los umbrales de batería (`3450 mV` / `3300 mV`).
* [ ] **Prueba manual de sanitización** en `SET_CALLSIGN` y `syncWithSd()` con espacios en `/config/tdeck.json`.
* [ ] **Evaluación UX del input dinámico (`size 2` ↔ `size 1`) con más testers:** confirmar si el salto visual sin histéresis en `25 ↔ 26` car. resulta cómodo en terreno *(posible regresión futura a `size 1` fijo)*.

---

## `v0.3.0` *(En rama dedicada `0.3.0-dev`: Modo Activador Agnóstico + Mini-Log QSO)*

* [ ] **Modo Activador agnóstico (`ActiveView::ACTIVATOR`):** vista dedicada para terreno compatible con `SOTA`, `POTA`, `WWFF`, `SIOTA`, **`VENTURAK`** y salidas libres sin depender de catálogos externos ni alterar `OperatingMode`.
* [ ] **Perfil temporal en RAM:** programa/etiqueta, referencia o nombre de cumbre opcional, frecuencia primaria/secundaria, modo (`FM`, `SSB`, `CW`, `AM`, `DATA`, `FT8`, `FRS`/`PMR`), símbolo APRS temporal y **bloqueo de `CALL-SSID`** (evita que `autoSsidByMode` cambie el SSID registrado en `VENTURAK` u otros sistemas al pasar a `EST. FIJA`).
* [ ] **Constructor de baliza (`CHECK-IN` / `QRT`):** arma `customComment` compacto (`<= 50 car.`) con programa, referencia/cumbre, frecuencia y modo, con disparo manual inmediato con `GPS_LIVE` (crítico para verificación automática por APRS-IS en `VENTURAK` vía `aprs.fi`/`aprs.to`, ya que `EST. FIJA` baliza cada `600 s`).
* [ ] **Mini-Log QSO en MicroSD (`/logs/`):** captura rápida con teclado QWERTY (`indicativo/alias`, `RST`, `QRG`/modo, hora `UTC` automática y nota) exportada en **`.adi` (ADIF)** y **`.csv`** legible (respaldo directo para confirmaciones manuales, p. ej. ventana de `7 días` en `VENTURAK`).
* [ ] **Formulario guiado `APSPOT`** *(sobre el bot/preset ya añadido en `v0.2.0-beta.1`)*: armado de spots `! <Actividad> <Ref> <Freq MHz> <Modo> [Comentario]` (`WWFF`, `SOTA`, `POTA`, `SIOTA`), historial reciente de referencias y consultas `spots <actividad> [modo] [n]` (`POTA`, `SOTA`, `WWFF`).

### Portal Web y Estudio Web *(en paralelo al firmware)*

* [ ] **Sitio web explicativo en GitHub Pages (`index.html` / landing):** portada clara orientada a usuarios nuevos (qué es TDeck-APRS, capturas, guía paso a paso de puesta en marcha, modos de transporte, mapa de controles, descargas/releases, FAQ y solución de problemas), con acceso directo al **Estudio Web**.
* [ ] **Estudio Web mejorado y *stand-alone* (`tools/sd_preparer.html`):** conservar el archivo único autocontenido sin backend ni paso de compilación (utilizable tanto desde el enlace del sitio como abriéndolo localmente en Chrome/Brave/Edge), pulir su UX (navegación, validación de `tdeck.json`/`layers.json`, estado de MicroSD y flasheo USB-C) y dejar preparada la arquitectura para sumar `/refs/` (`v0.4.0`), rutas `.gpx` y sesiones `.adi`/`.csv` (`v0.5.0+`).

---

## `v0.4.0` *(Catálogo Extensible Opcional de Referencias — `/refs/`)*

* [ ] **Esquema genérico offline en MicroSD (`/refs/`):** manifiesto ligero + archivos TSV compactos agnósticos del programa con **`ref` opcional** (`programa, nombre, lat, lon, alt_m, ref_opcional`) para programas `*OTA` y cumbres locales (como **`VENTURAK`**, que hoy no expone API, CSV público ni bot APRS de spots).
* [ ] **Lectura streaming** desde MicroSD filtrando las *N* referencias más cercanas por Haversine (sin presionar RAM interna ni PSRAM).
* [ ] **Importador/gestor en `tools/sd_preparer.html`** para normalizar planillas CSV/JSON propias (con filtro por país/región o radio GPS) al formato TSV de `/refs/`.
* [ ] **Visualización en mapa táctico, `Target` directo** (rumbo y distancia al punto) y precarga automática hacia el perfil del Modo Activador / formulario `APSPOT`.

---

## Evolución Posterior (`v0.5.0+` / `v1.x`)

* **Operación fija, rutas y logs (`v0.5.0`):**
  * [ ] **Registro de rutas `.gpx`** en PSRAM con exportación estándar a `/routes/` (compatible con expediciones *multi-día* en **`VENTURAK`**) y visualización en el Estudio Web.
  * [ ] Descarga y visualización de sesiones **`.adi` / `.csv`** de `/logs/` desde `tools/sd_preparer.html`.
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
* **Banda `2m` (`144–148 MHz`) / `915 MHz`**, **Meshtastic/MQTT** *(fuera del stack APRS)* y periféricos externos (ventilador, PA 1 W, PTT, linterna/LEDs).
* **Reparticionado de Flash** y **Portal Wi-Fi SoftAP temporal**.