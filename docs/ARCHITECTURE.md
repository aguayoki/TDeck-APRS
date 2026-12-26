# Arquitectura y Detalles Técnicos — TDeck-APRS

[← Volver al `README.md`](../README.md)

Documento de referencia técnica sobre los subsistemas internos del firmware (`src/`).

## Modos Operativos y Filtro Global

* **4 modos operativos** *(con selector **SSID por Modo**: `FIJO` o `POR MODO` personalizable `0..15`, y capa de mapa automática opcional vía `autoByMode`)*:
  * `CAMINAR`: compás magnético/GPS y balizas peatonales.
  * `BICICLETA`: alternancia entre compás y velocímetro.
  * `CONDUCIR`: velocímetro digital de alto contraste y rumbo cardinal.
  * `EST. FIJA`: reloj UTC/Local, inicio de QSO y telemetría meteorológica local (`APRS Wx`, independiente del filtro global).
* **Filtro global de estaciones (`TODAS`, `RF`, `IS`, `MSG`, `OBJ`, `WX`):** estado único compartido entre Portada, Lista de Estaciones y Mapa Táctico; mantiene el **`Target`** siempre visible y tocable en el mapa y no afecta la tarjeta **Clima APRS (`WX`)** en `EST. FIJA`.

---

## Radio LoRa SX1262 y Decodificación APRS (`src/radio/TransportManager.cpp`)

* **Parámetros por defecto:** `433.775 MHz`, `BW 125 kHz`, `SF12`, `CR 4/5`, `SW 0x12`, `RxBoostedGainMode`, switch de antena `DIO2`, límite de corriente `140 mA` y manejo seguro de `DIO1` sobre SPI compartido.
* **CAD (`Listen-Before-Talk`):** `4` intentos × `700–1200 ms` ajustados a `SF12` *(bypass en SOS)*. Re-verificación de `loraRxFlag` dentro de `_spiMutex` en `loopRadio()` para evitar falsas lecturas por carrera entre Core 0 y Core 1.
* **Balizas TX:** DTI **`=`** (anuncia soporte de mensajería), rumbo/velocidad (`ccc/sss` con `GPS_LIVE` y `>= 4 km/h` fuera de `EST. FIJA`), guard de vuelo (omite `WIDE1-1`/`WIDE2-1` si `> 200 km/h` o `> 9000 m`), comentario completo cada `3` balizas RF y telemetría compacta (`V/%` o `USB`), más etiquetas `[MAN]`/`[LGPS]`/`[NO-FIX]` solo sin `GPS_LIVE`.
* **Decodificación RX:**
  * Posiciones sin compresión, comprimidas Base-91, **Mic-E** (`'`, `` ` ``, `0x1C`, `0x1D`, altitud `XXX}`, `[EMERG]` y estados cortos), objetos (`;`), estaciones `WX` y tráfico de terceros (`DTI '}'`) con **anti-eco `TCPIP`** (no contamina `s_rfHeard` y omite `ACK` RF redundante si IS está activo).
  * Silencia en `DebugLog` los DTIs válidos sin posición (`>`, `<`, `T`, `?`, `#`, `*`).
* **Comentarios legibles *(sin alterar tramas crudas en `DebugLog`)*:**
  * **Parser `WX` (`_`):** secuencial estricto para temperatura (`C`), humedad (`%`, `h00 → 100%`), presión (`hPa`), viento (`V:..k`), ráfaga (`R:..k`), lluvia (`L1`/`L24`/`Ll`), nieve 24 h (`N:..cm`) y marcadores faltantes (`.` / `_`), incluso en tramas Base-91; omite códigos de equipo pegados (`eMB50`, `X1d`) preservando comentarios humanos.
  * **Limpieza general:** altitud `/A=` / Base-91 / Mic-E a metros, `ccc/sss` a `km/h` + cardinal, `PHG`/`RNG` compacto, plegado latino a ASCII de 7 bits vía `foldLatinToAscii()` (UTF-8 / ISO-8859-1 / Windows-1252), eliminación de extensiones DAO (`!wXX!`/`!Wdd!`) y sustitución de telemetría Base-91 (`|...|`) aislada por `[TLM]`.

---

## GPS Multi-Revisión y Filtro GNSS (`src/main.cpp`)

* **Auto-baud `9600` / `38400 bps`:** ventana de `6 s` por velocidad y limpieza de búfer RX (también seleccionable fijo en Configuración).
* **Filtro GNSS (`v0.2.0-beta.2`):**
  * Exige `location.isUpdated() && isValid()`, coordenadas finitas en rango, `age <= 2000 ms`, `satellites >= 4` (`age <= 3000 ms`), `0.0 < HDOP <= 5.0` (`age <= 3000 ms`) y altitud `[-500, 50000] m` cuando es fresca.
  * Confirmación en `3` épocas (`700–5000 ms` de separación para no duplicar el par `RMC+GGA`, `<= 250 m` y `|dAlt| <= 300 m`).
  * Guard anti-salto cinemático: rechaza saltos `> 1,0 km` a `> 350 km/h` o `> 300 m` en `<= 10 s`; re-ancla tras `3` épocas consistentes. En `MANUAL_FIXED` referencia contra `lastGps*` (evita falsos rechazos lejos de casa).
  * Guarda el primer fix confirmado inmediatamente en NVS (y luego cada `300 s`). Logs `FIX`, `FIX reancla` y `FIX omit` con cooldown (`60 s` calidad / `10 s` salto).

---

## Mensajería APRS (`src/core/MessageStore.cpp`, `src/ui/ViewMessaging.cpp`)

* Tramas estándar (`::DEST     :texto{seq`), validación estricta de `ACK`/`REJ` y `msgId`, **deduplicación entrante de `10 min` por `(peer, msgId, text)`**.
* **Backoff dinámico diferenciado:** `35/70/120 s` (gap `2 s`) en APRS-IS puro; `60/120/180 s` (gap `8 s`) en rutas RF/iGate. Cola anticolisión para ACKs por RF (`1,5 s`). Avance de secuencia coprimo (`+17`).
* Filtro `g/<activo>[/<base>][/<raíz>]` en APRS-IS y coincidencia por raíz/prefijos (incl. `WHO-IS-` y `APSPOT-`).
* Persistencia atómica en MicroSD (`/msgs/history.tsv`, `.tmp` + `rename` y guard `gotSnap` si expira `_mutex`).
* Bots rápidos (`CA2RXU-15`, `CA3EAP-12`, `SMSGTE`, `WXBOT`, `WHO-IS`, `ANSRVR`, `APSPOT`) y presets (`APRSThursday`, `APSPOT`).
* **Edición y UX:** cursor vertical navegable con trackball (`75 ms`) o toque directo en la caja de texto (`ty = 170..203`), **`8` borradores LRU en RAM** (`88 B/slot` = `704 B`, marca `Borr:` en bandeja), *word-wrap* editable (`computeComposeSpans()`, `50` car./línea) y en globos (`46` car./línea), tipografía dinámica `size 2` (`<= 25` car.) / `size 1` (`> 25` car., *en evaluación de usabilidad*), contador/bloqueo de `65` car. sin fuga a atajos globales, plegado latino a ASCII, aprendizaje de `canMessage` y botón `SIN MSG`.

---

## Red Wi-Fi, Concurrencia Multi-Núcleo y Energía

* **Roaming Wi-Fi:** *round-robin* entre 3 slots (`offset = 1..3`), `WiFi.disconnect(false)` al cambiar de red, compresión de logs sin red (`12 s` × `6` intentos, luego `25 s` y resumen cada `5 min`). Escaneo pausando Core 0 (`wifiScanInProgress`), `300 ms/canal`, ordenado por RSSI descendente (top `6`).
* **Estabilidad FreeRTOS / SD:** `aprsClient` serializado entre Core 0 y Core 1 con `s_netMutex`, watchdog de lectura APRS-IS (`90 s`), reconexión ante cambio de indicativo/SSID, atención a `loopNetwork()` entre teselas, lectura no bloqueante (`256 B`), guard de heap interno libre (`45 KB`) antes de TLS, cooldowns anti-tormenta HTTPS, escrituras atómicas `.tmp` en `MapManager`/`ConfigManager`/`MessageStore`, exportación bufferizada (`512 B`) en `ViewDebug` y guards `SD.exists()`.
* **Batería Li-Po 1S:** promedio recortado de `16` muestras (descarta mín./máx.), EMA (`13/20` + `7/20`), histéresis externa (`>= 4160 mV` ON / `>= 4120 mV` mantener), curva por tramos (`3300 mV = 0%` a `4090 mV = 100%`), protección en 2 umbrales (`3450 mV` Wi-Fi OFF / `3300 mV` *deep sleep*).

---

## Diagnóstico, Configuración, Pantalla y Táctil

* **Debug Log (`Menú → 6. Debug Log` / `D`):** versión `v<FW_VERSION>` en splash y consola, log de arranque `RST:<motivo> RAMi:<KB> PS:<KB>`, códigos SX1262 (`L:`/`B:`), último `RSSI`/`SNR` y errores CRC `ERR -7`, contadores `RX`/`E`/`TX`/`IS`/`G`/`N`, filtros (`TODO`, `RF`, `IS`, `GPS`, `ERR`), espejo por Serial (`115200 bps`) y exportación a `/debug/dbg_XXXX.txt` (`# FW=v<FW_VERSION>`).
* **AutoLog SD + Captura RTC *(solo `-dev` / `-beta`)*:** volcado por lotes en Core 0 a `/debug/auto_XXXX.log` (rotación `128 KB`, máx. `5` archivos, pausa sin USB si batería `<= 15%`) y ring-buffer de `3 KB` en `RTC_NOINIT_ATTR` con CRC32 (`/debug/crash_last.txt` y `/debug/prev_rst.txt`).
* **Configuración segura y sync NVS ↔ SD:** selectores bloqueados hasta pulsar `Click`/`Enter`/`EDITAR` (`< valor >`), filtro `[A-Za-z0-9-]` en `SET_CALLSIGN`, saneamiento en `ConfigManager` (`sanitizeCallsign`, `trimInPlace`, validación de rangos) y recarga de `/maps/layers.json` con `Sincronizar SD`.
* **Backlight PWM y GT911:** reposo/encendido desacoplado de `_spiMutex` (`ledcWrite` en `TFT_BL_PIN`), drenaje FIFO I2C del teclado (`drainKeyboardQueue()`), guardas de rebote (`300 ms` / `400 ms`), autodetección GT911 (`0x5D` / `0x14`), limpieza condicional de `0x814E` y escaneo I2C + `TOUCH_INT` en `DebugLog`.
