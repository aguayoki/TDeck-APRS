# Changelog

Todos los cambios relevantes de **TDeck-APRS** se documentan en este archivo.
La hoja de ruta y próximos hitos están en [`docs/ROADMAP.md`](docs/ROADMAP.md).

## [Unreleased]

### En desarrollo para `v0.2.0-beta.3` (`0.2.0-dev`)
- **Mensajería / Timestamps en globos:** sincronización offline `settimeofday()` desde GPS en `src/main.cpp` (para modo `SOLO RF` sin NTP), campo `uint32_t epochUtc` en `AprsMessage`, persistencia retrocompatible de `5` columnas en `/msgs/history.tsv` (`row[128]`, `lineBuf[160]`, leyendo filas previas de `4` columnas como `0`) y fecha/hora local `"DD/MM HH:MM"` alineada a la derecha en la cabecera de cada globo (`ViewMessaging.cpp`).
- **GPS / Barra superior y atajo `G`:** minicápsula GPS compacta de `34×16 px` (`● 12 A/M/L`) conservando el punto de fix y el número de satélites junto al modo (`AUTO_PRIO` / `MANUAL_FIXED` / `LAST_GPS`), y tecla **`G`** para alternar **`AUTO_PRIO ↔ MANUAL_FIXED`** con guardado en NVS/SD *(priorizando `GPS_LIVE` en `SOS`)*.
- **Privacidad / Ambigüedad de posición APRS:** selector configurable (`Exacta` / `~1,8 km` / `~18 km`) que aplica espacios de ambigüedad estándar APRS en latitud/longitud al transmitir balizas.
- **Mensajería / `APSPOT` producción:** eliminación de **`APTEST`** de la plantilla rápida **`APSPOT`** (`! POTA REF 146.520 FM`) para evitar enviar spots reales por error a `dev.pota.app`.
- **UX / Menús:** auto-retorno opcional tras `30 s` desde menús estáticos, comentarios rápidos y refinamiento visual del indicador TX/ACK en la cápsula de transporte.
- **i18n / Localización (cierre `v0.2.0`):** localización al inglés del firmware y del **Estudio Web** (`tools/sd_preparer.html`).
- **Privacidad / Saneamiento de ejemplos (cierre `v0.2.0`):** reemplazo de coordenadas, indicativos y otros datos de ejemplo personales en `include/defaults.h` y `tools/sd_preparer.html` por valores genéricos neutros.

### Pendiente de validación en terreno antes de `v0.2.0` estable
- **GPS:** prueba exterior del filtro GNSS (primer fix `GPS_LIVE` con `S >= 4`, `HDOP <= 5.0`, rechazo `FIX omit` ante `S:3` o salto cinemático, y espera silenciosa en `CAMINAR` sin fix).
- **Radio:** muestra real de **Mic-E** en RX (`'`, `` ` ``, `0x1C`, `0x1D`) y **guard de vuelo** (`> 200 km/h` o `> 9000 m`).
- **Energía:** prueba de descarga real sobre los umbrales `3450 mV` (Wi-Fi OFF) y `3300 mV` (*deep sleep*).
- **Config:** verificación manual de sanitización en `SET_CALLSIGN` y `syncWithSd()` con espacios en `/config/tdeck.json`.
- **Mensajería / UX:** pruebas de usabilidad con más usuarios del cambio dinámico **`size 2` (`<= 25`) ↔ `size 1` (`> 25`)** en el input del chat *(posible regresión futura si el salto visual distrae al editar cerca del carácter `25`; alternativa: `size 1` fijo)*.

---

## [0.2.0-beta.2] - 2026-12-26

Endurecimiento de adquisición GNSS, política contextual de balizas automáticas y protección del reloj QSO en la barra superior.

### Added
- **GPS / `main.cpp`:** filtro GNSS de calidad (`location.isUpdated() && isValid()`, `S >= 4`, `0.0 < HDOP <= 5.0`, frescura `<= 2000/3000 ms`, altitud `[-500, 50000] m`), confirmación en `3` épocas (`700–5000 ms`), guard anti-salto cinemático (`> 1,0 km` a `> 350 km/h` o `> 300 m` en `<= 10 s`) con re-anclaje en `3` épocas desde `lastGps*`, guardado inmediato del primer fix en NVS y logs `FIX` / `FIX reancla` / `FIX omit` con cooldown.
- **Radio / `TransportManager.cpp` + `UIInput.cpp`:** política contextual de baliza automática (`SOS` y `MANUAL_FIXED` emiten siempre; modos móviles exigen `GPS_LIVE`; `EST. FIJA` hace polling GPS `60 s` antes de degradar), gracia inicial Wi-Fi de `25 s` en `AUTO_HYBRID`, etiquetas `[MAN]` / `[LGPS]` / `[NO-FIX]` solo sin `GPS_LIVE` y toasts manuales (`Baliza TX (MANUAL)` / `Baliza TX (ULT.GPS)`).

### Changed
- **Posición / `main.cpp`:** `EST. FIJA + AUTO_PRIO` prioriza `GPS_LIVE > MANUAL > GPS_LAST` (solo fija `MANUAL` sobre GPS en `MANUAL_FIXED`) y restaura coordenadas desde `lastGps*` al regresar a `GPS_LIVE`.
- **Docs / `docs/ROADMAP.md`:** actualizada la hoja de ruta a `v0.2.0-beta.2` y agendada la mejora del **Portal Web explicativo + Estudio Web *stand-alone*** (`tools/sd_preparer.html`).

### Fixed
- **UI / `UIInput.cpp`:** toque sobre el reloj de la barra superior (`tx = 134..186, ty <= 23`) restringido a `ActiveView::MAIN_TRACKER` en modo `EST. FIJA` sin `DebugView`/modales activos para evitar congelar la hora de QSO por error *(mantiene tecla `Q`, cabecera `ty = 24..45` en portada y `clearQsoStartTime()` intactos)*.
- **GPS / `main.cpp`:** referencia anti-salto tomada desde `lastGps*` cuando `hasLastGps == true`, evitando falsos rechazos `FIX omit salto` en `MANUAL_FIXED` lejos de la ubicación base.

---

## [0.2.0-beta.1] - 2026-12-25

Consolida las pasadas de núcleo RF/energía y compatibilidad RX/UX de mensajería previstas para `v0.2.0`.

### Added
- **Radio — CAD (`Listen-Before-Talk`):** verificación de canal ocupado en `SX1262` antes de transmitir en LoRa `SF12` (`4` intentos × `700–1200 ms`, *bypass* automático en SOS).
- **Radio — Rumbo y velocidad (`ccc/sss`):** inclusión en balizas TX con GPS en vivo y movimiento (`>= 4 km/h`, fuera de `EST. FIJA`).
- **Radio — Guard de vuelo:** omite `WIDE1-1`/`WIDE2-1` en RF si `velocidad > 200 km/h` o `altitud > 9000 m` *(pendiente validación en vuelo)*.
- **Radio — Decodificación Mic-E en RX:** soporte para tramas `'`, `` ` ``, `0x1C` y `0x1D` (directas o desenvueltas de `}`), con rumbo/velocidad, altitud Base-91 `XXX}`, etiqueta `[EMERG]` y estados cortos si no hay comentario *(pendiente muestra real en terreno)*.
- **Energía:** protección por batería Li-Po 1S baja en dos umbrales (`3450 mV` apaga Wi-Fi y `3300 mV` entra en *deep sleep*; *pendiente prueba de descarga*).
- **Mensajería — Presets rápidos:** **`APRSThursday`** (`CQ HOTG de <activeCallsign> 73!` → `ANSRVR`, cursor al final) y **`APSPOT`** (`! POTA REF 146.520 FM APTEST` → `APSPOT`, cursor en índice `10` tras `REF` para editar rápido con `Backspace ×3`), junto al alta de `APSPOT` / `APSPOT-` en `isKnownMessagingBot()` y `normalizeConversationPeer()`. Modal **Nuevo Chat** ampliado a `9` filas (`y = 44 + i * 17`).
- **Mensajería — Cursor editable, *word-wrap* y borradores por chat:**
  - Cursor vertical (`|` cian en el input, amarillo en cabeceras de destinatario) navegable con **trackball izquierda/derecha** (debounce reducido a `75 ms` durante edición) y **toque directo** en la caja de escritura (`ty = 170..203`), permitiendo insertar o borrar en medio del texto y del indicativo.
  - **Borradores por chat en RAM (`8` slots LRU, `88 B/slot` = `704 B`):** preservan texto y cursor al cambiar de conversación (normalizando prefijos de bots `WXBOT-`, `SMSGTE-`, `ANSRVR-`, `WHO-IS-`, `APSPOT-`), muestran `Borr:` en amarillo en la bandeja y se limpian al enviar o pulsar `BORRAR`.
  - **Salto de línea por palabras (*word-wrap*):** en globos del chat (`46` car./línea, máx. `3` líneas) y en el input editable (`computeComposeSpans()`, `50` car./línea preservando espacios consecutivos, con *fallback* a corte duro si excediera `2` líneas).
  - **Contador visual y bloqueo de límite (`65 car.`):** cápsula `%u/%u (quedan %u)` en cabecera (`TFT_LIGHTGREY` → `TFT_YELLOW` `<= 10` → `TFT_RED` + doble borde rojo en `0`) y aviso `"Limite: 65 car. (Enter=TX)"` con enfriamiento de `1500 ms` (se reinicia con `Backspace`/`Enter`/`Tab`/`ESC`).
  - **Tipografía dinámica en el input del chat:** usa `size 2` (`12×16 px`) hasta `25` caracteres y pasa automáticamente a `size 1` (`6×8 px`) de `26` a `65` caracteres sin cambiar el alto de la caja (`30 px`). *(⚠️ **Nota UX / posible regresión futura:** transición determinista `25 ↔ 26` sin histéresis; validar comodidad en terreno con pruebas de usabilidad — ver `UIManager.h` y `ViewMessaging.cpp`).*
- **Build / CI:** automatización de `-DENABLE_AUTO_DEBUG_LOG=0|1` en `scripts/set_version.py` (`ON` en `-dev`/`-beta`, `OFF` en estables/RC) y validación `defaults.h == tag` en `.github/workflows/release.yml`.

### Changed
- **Radio — Balizas TX:** cambio de DTI **`!`** → **`=`** para anunciar soporte de mensajería; comentario completo cada `3` balizas en RF y telemetría compacta de batería (`V/%`) o etiqueta `USB` en alimentación externa.
- **Logs:** compresión del spam `WiFi try` (`2` barridos de `3` slots cada `12 s`, luego `25 s` y resumen cada `5 min` sin red); silencio en `DebugLog` de tramas APRS válidas sin posición (`>`, `<`, `T`, `?`, `#`, `*`); cooldown anti-ráfaga en espera de baliza (`30 s` / `15 s` en SOS, recordatorio cada `60 s` solo en SOS) y buffers ampliados en `DebugLog` (`140–180 B`).
- **Docs:** actualizados `README.md` y `docs/ROADMAP.md` a `v0.2.0-beta.1` (corrección `AVENTURAK` → **`VENTURAK`**, redefinición de `v0.3.0` como **Modo Activador Agnóstico**, `v0.4.0` con catálogo `/refs/` opcional y `v0.5.0+` con `.gpx` / logs / `iGate RX` / Winlink).

### Fixed
- **Radio — Anti-eco `TCPIP`:** detecta tramas desenvueltas de `}` que provienen de `,TCPIP`/`,TCPXX` para no contaminar `s_rfHeard` (ni con bots conocidos directos) y omite el `ACK` RF redundante cuando el duplicado ya fue recibido con sesión APRS-IS activa (`RF ACK omit (eco TCPIP)`).
- **Radio — Carrera Core 0/1:** re-verificación de `loraRxFlag` dentro de `_spiMutex` en `loopRadio()` para evitar falsas lecturas tras `TX_DONE`/`CAD_DONE`.
- **Radio / Mensajería — Caracteres latinos:** plegado `foldLatinToAscii()` de UTF-8, ISO-8859-1 y Windows-1252 a ASCII imprimible (7 bits) en mensajes y comentarios de estación/`WX` (ej. `Zuñiga` → `Zuniga`, `Cámara` → `Camara`, `22°C` → `22C`, descartando emojis multibyte).
- **Mensajería — Fuga a atajos en el límite:** `return` incondicional en `ActiveView::MESSAGING` para evitar que al llegar a `65` caracteres teclas como `c`, `z`, `h`, `t`, `w` o `1`–`5` cierren el chat, apaguen la pantalla o disparen acciones globales.
- **MessageStore:** guard `gotSnap` en `rewriteHistoryToSd()` para no borrar `/msgs/history.tsv` si expira `_mutex`, y coincidencia simétrica de `WHO-IS-` en `peerMatches()`.
- **ConfigManager:** `sanitizeCallsign()` y `trimInPlace()`, filtro `[A-Za-z0-9-]` en mayúsculas para `SET_CALLSIGN`, validación de rangos en enums (`op_mode`, `pos_mode`, `snd_al`) y `screenTimeoutSec` (`0..255`), condición `hasLat && hasLon` antes de omitir el fallback desde `manualGrid` y lectura con `sizeof(buf)` en `syncWithSd()`.
- **UI:** normalización de `headingToCardinal()` con `std::isfinite()` y doble `fmodf()`.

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