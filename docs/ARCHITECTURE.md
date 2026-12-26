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

* **Frecuencia y región (`resolveEffectiveLoRaFreqMhz()`):** `433.775 MHz` por defecto (`BW 125 kHz`, `SF12`, `CR 4/5`, `SW 0x12`, `RxBoostedGainMode`, `DIO2` RF switch, `140 mA`). Soporta selector de región ITU (`R1/R2/R3/CUSTOM`) y frecuencia personalizada `420.000–450.000 MHz` cuando `loraRegionIdx == 3`. Potencias ham **`10/14/17/22 dBm`** disponibles en todas las regiones.
* **CAD (`Listen-Before-Talk`):** `4` intentos × `700–1200 ms` ajustados a `SF12` *(bypass en SOS)*. Re-verificación de `loraRxFlag` dentro de `_spiMutex` en `loopRadio()` para evitar falsas lecturas por carrera entre Core 0 y Core 1.
* **Balizas TX y ambigüedad APRS:** DTI **`=`**, `applyAprsAmbiguity()` (`posAmbiguity` `0..3`, reemplazando dígitos finales por espacios; suprime `ccc/sss` si `> 0` y `/A=` si `>= 2`; siempre **`0`** en `SOS`), guard de vuelo (omite `WIDE1-1`/`WIDE2-1` si `> 200 km/h` o `> 9000 m`), comentario completo cada `3` balizas RF, telemetría (`V/%` o `USB`) y etiquetas `[MAN]`/`[LGPS]`/`[NO-FIX]` solo sin `GPS_LIVE`. En APRS-IS omite `r/0/0` cuando la posición aún no está configurada.
* **Decodificación RX:** posiciones sin compresión, Base-91, **Mic-E** (`'`, `` ` ``, `0x1C`, `0x1D`, altitud `XXX}`, `[EMERG]` y estados cortos), objetos (`;`), estaciones `WX` y tráfico de terceros (`DTI '}'`) con **anti-eco `TCPIP`** (no contamina `s_rfHeard` y omite `ACK` RF redundante si IS está activo). Silencia DTIs no posicionales (`>`, `<`, `T`, `?`, `#`, `*`).
* **Comentarios legibles *(sin alterar tramas crudas en `DebugLog`)*:** parser `WX` secuencial estricto (`C`, `%`, `hPa`, `V`/`R`, `L1`/`L24`/`Ll`, `N`, marcadores `.`/`_`, incluso Base-91), conversión de altitud/rumbo/velocidad/`PHG`/`RNG`, `foldLatinToAscii()` (UTF-8 / ISO-8859-1 / Win-1252 → ASCII 7 bits), limpieza DAO (`!wXX!`/`!Wdd!`) y sustitución de telemetría `|...|` aislada por `[TLM]`.

---

## GPS Multi-Revisión, Filtro GNSS y Sincronización RTC (`src/main.cpp`)

* **Auto-baud `9600` / `38400 bps`:** ventana de `6 s` por velocidad y limpieza de búfer RX (también seleccionable fijo en Configuración).
* **Filtro GNSS:** exige `location.isUpdated() && isValid()`, coordenadas finitas en rango, `age <= 2000 ms`, `satellites >= 4` (`age <= 3000 ms`), `0.0 < HDOP <= 5.0` (`age <= 3000 ms`) y altitud `[-500, 50000] m` cuando es fresca; confirmación en `3` épocas (`700–5000 ms`, `<= 250 m`, `|dAlt| <= 300 m`); guard anti-salto (`> 1,0 km` a `> 350 km/h` o `> 300 m` en `<= 10 s`, re-anclaje tras `3` épocas consistentes, referencia contra `lastGps*` en `MANUAL_FIXED`); y guardado inmediato del primer fix en NVS (luego cada `300 s`).
* **Reloj UTC offline (`gpsCivilToUtcEpoch()` + `settimeofday()`):** conversión civil→epoch UTC pura (sin `mktime()` ni `TZ`) que sincroniza el reloj del sistema desde el GPS al fijar y cada `300 s` si la deriva supera `±2 s`, permitiendo timestamps reales incluso en `SOLO RF` sin NTP.
* **Prioridad de posición (`resolveActivePosition()`):** en **`SOS`** con fix válido fuerza siempre **`GPS_LIVE`**; fuera de `SOS`, `EST. FIJA + AUTO_PRIO` prioriza `GPS_LIVE > MANUAL > GPS_LAST`. Omite la precarga automática de teselas de mapa cuando las coordenadas están en `0,0`.

---

## Mensajería APRS (`src/core/MessageStore.cpp`, `src/ui/ViewMessaging.cpp`)

* Tramas estándar (`::DEST     :texto{seq`), validación estricta de `ACK`/`REJ` y `msgId`, **deduplicación entrante de `10 min` por `(peer, msgId, text)`**.
* **Backoff dinámico diferenciado:** `35/70/120 s` (gap `2 s`) en APRS-IS puro; `60/120/180 s` (gap `8 s`) en rutas RF/iGate. Cola anticolisión para ACKs por RF (`1,5 s`). Avance de secuencia coprimo (`+17`).
* Filtro `g/<activo>[/<base>][/<raíz>]` en APRS-IS y coincidencia por raíz/prefijos (incl. `WHO-IS-` y `APSPOT-`).
* **Persistencia TSV de 5 columnas retrocompatible (`/msgs/history.tsv`):** formato `O|I\tpeer\tstatus\tepochUtc\ttext\n` (`row[128]`, `lineBuf[160]`, `.tmp` + `rename` con guard `gotSnap`). `parseHistoryLine()` valida 1–10 dígitos decimales en la 4.ª columna y acepta filas *legacy* de 4 columnas dejando `epochUtc = 0`. `resolveEpochUtc()` usa `time(nullptr)` si no se pasa época explícita.
* **Bots y presets:** `CA2RXU-15` *(bot activo de Ricardo Guzmán, `CE2RXU`)*, `CA3EAP-12`, `SMSGTE`, `WXBOT`, `WHO-IS`, `ANSRVR`, `APSPOT`; presets `APRSThursday` y **`APSPOT`** (`! POTA REF 146.520 FM`, sin `APTEST`).
* **Edición y UX:** fecha/hora local `"DD/MM HH:MM"` alineada a la derecha en globos (`0x9CD3`, omitida si `epochUtc == 0`), cursor vertical (`75 ms` TB o toque en caja), **`8` borradores LRU en RAM** (`704 B`, `Borr:`), *word-wrap* editable (`50` car.) y en globos (`46` car.), tipografía dinámica `size 2` (`<= 25`) / `size 1` (`> 25`), límite seguro `65` car., plegado latino a ASCII, aprendizaje de `canMessage` y botón `SIN MSG`.

---

## Barra Superior, Red Wi-Fi, Concurrencia y Energía

* **Barra superior (`UIManager.cpp` / `UIInput.cpp`):** reloj centrado `139..180` (`touch` restringido a portada de `EST. FIJA`), minicápsula GPS Propuesta A anclada en `x = 228` (ancho dinámico `25 px` para `0..9` sats / `31 px` para `10..99` sats, punto + satélites + `A`/`M`/`L`), cápsula de transporte `pw = 50` en `233..282` (`touch 231..284`) y batería `bw = 30` en `286..317` (en USB muestra **`USB`** blanco sobre petróleo `0x02F3` con contraste `6.88:1`, dado que el ADC lee `~4.7–4.9 V`).
* **Roaming Wi-Fi:** *round-robin* entre 3 slots, `WiFi.disconnect(false)`, compresión de logs (`12 s × 6`, luego `25 s`, resumen `5 min`), escaneo pausando Core 0 (`300 ms/canal`, top `6` por RSSI).
* **Estabilidad FreeRTOS / SD:** `aprsClient` serializado con `s_netMutex`, watchdog APRS-IS (`90 s`), reconexión al cambiar indicativo/SSID, `loopNetwork()` entre teselas, lectura no bloqueante (`256 B`), guard heap interno (`45 KB`) antes de TLS, escrituras atómicas `.tmp`, exportación bufferizada (`512 B`) en `ViewDebug` y guards `SD.exists()`.
* **Batería Li-Po 1S:** promedio recortado de `16` muestras, EMA (`13/20` + `7/20`), histéresis externa (`>= 4160 mV` ON / `>= 4120 mV` mantener), curva por tramos (`3300–4090 mV`) y protección en 2 umbrales (`3450 mV` Wi-Fi OFF / `3300 mV` *deep sleep*).

---

## Diagnóstico, Configuración, Pantalla y Táctil

* **Debug Log (`Menú → 6. Debug Log` / `D`):** versión `v<FW_VERSION>` en splash y consola, `RST:<motivo> RAMi:<KB> PS:<KB>`, códigos SX1262 (`L:`/`B:`), último `RSSI`/`SNR` y `ERR -7`, contadores, filtros (`TODO`, `RF`, `IS`, `GPS`, `ERR`), espejo Serial (`115200 bps`) y exportación `/debug/dbg_XXXX.txt`.
* **AutoLog SD + Captura RTC *(solo `-dev` / `-beta`)*:** lotes en Core 0 a `/debug/auto_XXXX.log` (`128 KB`, máx. `5` archivos, pausa sin USB si batería `<= 15%`) y ring-buffer de `3 KB` en `RTC_NOINIT_ATTR` con CRC32.
* **Configuración segura y sync NVS ↔ SD:** selectores bloqueados (`< valor >`), filtro `[A-Za-z0-9-]` en `SET_CALLSIGN`, validación `std::isfinite()` en coordenadas y `loraCustomFreqMhz`, sanitización neutra en `defaults.h` (preservando `3eap_deck`/`3eap_msg` y `APZEAP`), `uiLang` persistido (`0=ES, 1=EN`), auto-retorno `30 s` en menús estáticos (`kMenuAutoReturnMs`) y recarga de `/maps/layers.json` con `Sincronizar SD`.
* **Backlight PWM y GT911:** reposo/encendido desacoplado de `_spiMutex`, `drainKeyboardQueue()`, guardas (`300 / 400 ms`), autodetección GT911 (`0x5D` / `0x14`), limpieza condicional de `0x814E` y escaneo I2C + `TOUCH_INT`.
