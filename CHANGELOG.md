# Changelog

Todos los cambios relevantes de **TDeck-APRS** se documentan en este archivo.
La hoja de ruta y próximos hitos están en [`docs/ROADMAP.md`](docs/ROADMAP.md).

## [Unreleased]

### Pendiente antes de `v0.2.0` estable (`0.2.0-dev`)
- **Localización completa `i18n` (ES/EN):** tablas de texto en firmware (`uiLang` ya persistido en NVS/`tdeck.json`), cadenas restantes de `tools/sd_preparer.html` (alertas, logs, inventario y flash) y traducción de `README.md`/`docs/`.
- **Validaciones en terreno (Issues Milestone `v0.2.0`):** prueba física de barra superior/`G`/timestamps/ambigüedad/`beta.3`, fix GNSS exterior (`S >= 4`, `HDOP <= 5.0`), muestra real **Mic-E RX**, **guard de vuelo**, descarga real de batería (`3450 / 3300 mV`), sanitización manual `ConfigManager`, spot real `APSPOT` (sin `APTEST`) y evaluación UX `size 2 ↔ size 1` con más usuarios.

---

## [0.2.0-beta.3] - 2026-12-26
- **Mensajería — Fecha/hora en globos (`main.cpp`, `types.h`, `MessageStore.h/.cpp`, `ViewMessaging.cpp`):**
  - Sincronización del reloj del sistema desde GPS con `settimeofday()` y conversión civil→UTC pura (`gpsCivilToUtcEpoch()`, independiente de `mktime()`/`TZ`), garantizando marcas de hora reales incluso offline en `SOLO RF`.
  - Nuevo campo `uint32_t epochUtc` en `AprsMessage` y persistencia **TSV de 5 columnas retrocompatible** (`O|I\tpeer\tstatus\tepochUtc\ttext\n`, `row[128]`, `lineBuf[160]`); lectura segura de historiales *legacy* de 4 columnas (`epochUtc = 0`) sin mostrar fechas de 1970.
  - Render `"DD/MM HH:MM"` en hora local (`utcOffsetHours`) alineado a la derecha en la cabecera de cada globo (`0x9CD3`, sin alterar el alto del globo; se omite si `epochUtc == 0`).
- **UI — Barra superior optimizada (`UIManager.cpp`, `UIInput.cpp`):**
  - **Minicápsula GPS (`Propuesta A`, ancho dinámico `25/31 px`, anclada en `x = 228`):** conserva punto de fix, número de satélites (tope visual `99`, sin hueco muerto con `0..9` sats) y letra de modo **`A`** (`AUTO_PRIO`), **`M`** (`MANUAL_FIXED`, ámbar/naranja) o **`L`** (`LAST_GPS`, azul/cian), con márgenes internos simétricos de `2 px` y **`17–23 px`** libres respecto al reloj central.
  - **Cápsula de transporte compactada (`pw = 50 px`, `x = 233..282`):** reajuste de márgenes internos, barras Wi-Fi (`px + 33`) y flecha TX/ACK (`arrowCx = px + 38`); hit-box táctil alineado en `UIInput.cpp` (`tx = 231..284`).
  - **Batería / USB (`bw = 30 px`, `x = 286..317`):** al conectar USB-C (donde el ADC lee el riel de carga `~4.7–4.9 V`, no la celda Li-Po), muestra **`USB`** en blanco sobre fondo petróleo **`0x02F3`** (contraste `6.88:1`, coherente con verde `0x03E0` y rojo en descarga) en lugar del engañoso `100%+`.
- **Posición, privacidad y seguridad (`UIManager.h`, `UIInput.cpp`, `main.cpp`, `TransportManager.cpp`):**
  - Atajo global **`G`** (`toggleGpsManualMode()`) para alternar **`AUTO_PRIO ↔ MANUAL_FIXED`** (exige coordenada manual fijada antes de cambiar).
  - **Override `SOS`:** en emergencia activa prioriza siempre `GPS_LIVE` si hay fix válido aunque el equipo esté en `MANUAL_FIXED`, y fuerza coordenadas exactas (`posAmbiguity = 0`).
  - **Ambigüedad de posición APRS 1.0.1 (`posAmbiguity` `0..3`):** `Exacta` / `~185 m` / `~1.8 km` / `~18.5 km`, omitiendo rumbo/velocidad si `> 0` y `/A=` si `>= 2`.
- **Radio — Regiones ITU `70 cm` y frecuencia custom (`defaults.h`, `types.h`, `ConfigManager.cpp`, `TransportManager.cpp`, `ViewSettings.cpp`):**
  - Nuevos campos persistidos en NVS y `/config/tdeck.json`: `loraRegionIdx` (`0=R1`, `1=R2`, `2=R3`, `3=CUSTOM`), `loraCustomFreqMhz` (`420.000–450.000 MHz`, aviso fuera de `430–440 MHz` y bloqueo de `868/915 MHz`) y `uiLang` (`0=ES`, `1=EN`, preparación i18n).
  - Etiquetas neutras (`433.775 R1/R2/R3`, etc.) manteniendo los 4 niveles de potencia ham (`10/14/17/22 dBm`) disponibles en todas las regiones.
- **UX — `APSPOT` y menús (`UIInput.cpp`, `UIManager.cpp`):**
  - Retirado `APTEST` de ambos disparadores de la plantilla `APSPOT` (`"! POTA REF 146.520 FM"`, cursor tras `REF`) y del modal **Nuevo Chat** (`"* APSPOT (Spot POTA/SOTA/WWFF)"`), conservando **`CA2RXU-15`** como bot activo.
  - Auto-retorno de **`30 s`** (`kMenuAutoReturnMs`) a portada desde `MENU_SCREEN` y `SETTINGS` en reposo (inhibido en `DebugView`, modales y edición activa).
- **Sanitización Zero-Config y Estudio Web (`defaults.h`, `main.cpp`, `TransportManager.cpp`, `ViewSettings.cpp`, `UIManager.cpp`, `sd_preparer.html`):**
  - Valores neutros por defecto (`0.0, 0.0`, Grid vacío, `UTC 0`, `PROJECT_NAME = "TDeck-APRS"`), omitiendo filtro `r/0/0` en APRS-IS y precarga de mapas en `0,0`.
  - Sanitización de `[BOOT]`, keepalive `# TDeck-APRS keepalive` y `vers TDeck-APRS` (manteniendo intactos `APZEAP` y namespaces NVS/localStorage `3eap_*` por retrocompatibilidad).
  - `tools/sd_preparer.html` actualizado a `v0.2.0-dev` con mapa inicial `[20, 0]` zoom `2`, sin ciudades ni coordenadas personales, husos `UTC -12..+14`, selectores de Región ITU `70 cm`, Freq Custom `420–450 MHz`, Ambigüedad APRS, aviso de licencia ham, pie `GPL-3.0-or-later` e interruptor parcial **`ES | EN`** (`cfgUiLang`).
- **Documentación y gobernanza:**
  - Particionado de `README.md` (`295 → ~90` líneas) hacia `docs/` (`INSTALL`, `TRANSPORTS`, `MAPS`, `CONTROLS`, `ARCHITECTURE`, `ROADMAP`), creación de `CONTRIBUTING.md`, `THIRD_PARTY_NOTICES.md`, licencia **`GPL-3.0-or-later`** y plantilla `.github/ISSUE_TEMPLATE/field-report.yml`.
  - Actualizado el indicativo nominal de Ricardo Guzmán (`CA2RXU` → **`CE2RXU`**) en créditos y avisos (commit `0720296`); el bot permanece como `CA2RXU-15`.

---

## [0.2.0-beta.2] - 2026-12-26

### Added
- **GPS / `main.cpp`:** filtro GNSS de calidad (`location.isUpdated() && isValid()`, `S >= 4`, `0.0 < HDOP <= 5.0`, frescura `<= 2000/3000 ms`, altitud `[-500, 50000] m`), confirmación en `3` épocas (`700–5000 ms`), guard anti-salto cinemático (`> 1,0 km` a `> 350 km/h` o `> 300 m` en `<= 10 s`) con re-anclaje en `3` épocas desde `lastGps*`, guardado inmediato del primer fix en NVS y logs `FIX` / `FIX reancla` / `FIX omit` con cooldown.
- **Radio / `TransportManager.cpp` + `UIInput.cpp`:** política contextual de baliza automática (`SOS` y `MANUAL_FIXED` emiten siempre; modos móviles exigen `GPS_LIVE`; `EST. FIJA` hace polling GPS `60 s` antes de degradar), gracia inicial Wi-Fi de `25 s` en `AUTO_HYBRID`, etiquetas `[MAN]` / `[LGPS]` / `[NO-FIX]` solo sin `GPS_LIVE` y toasts manuales (`Baliza TX (MANUAL)` / `Baliza TX (ULT.GPS)`).

### Changed
- **Posición / `main.cpp`:** `EST. FIJA + AUTO_PRIO` prioriza `GPS_LIVE > MANUAL > GPS_LAST` (solo fija `MANUAL` sobre GPS en `MANUAL_FIXED`) y restaura coordenadas desde `lastGps*` al regresar a `GPS_LIVE`.

### Fixed
- **UI / `UIInput.cpp`:** toque sobre el reloj de la barra superior (`tx = 134..186, ty <= 23`) restringido a `ActiveView::MAIN_TRACKER` en modo `EST. FIJA` sin `DebugView`/modales activos para evitar congelar la hora de QSO por error *(mantiene tecla `Q`, cabecera `ty = 24..45` y `clearQsoStartTime()` intactos)*.

---

## [0.2.0-beta.1] - 2026-12-25

Consolida las pasadas de núcleo RF/energía y compatibilidad RX/UX de mensajería previstas para `v0.2.0`.

### Added
- **Radio — CAD (`Listen-Before-Talk`):** verificación de canal ocupado en `SX1262` antes de transmitir en LoRa `SF12` (`4` intentos × `700–1200 ms`, *bypass* automático en SOS).
- **Radio — Rumbo y velocidad (`ccc/sss`):** inclusión en balizas TX con GPS en vivo y movimiento (`>= 4 km/h`, fuera de `EST. FIJA`).
- **Radio — Guard de vuelo:** omite `WIDE1-1`/`WIDE2-1` en RF si `velocidad > 200 km/h` o `altitud > 9000 m` *(pendiente validación en vuelo)*.
- **Radio — Decodificación Mic-E en RX:** soporte para tramas `'`, `` ` ``, `0x1C` y `0x1D` (directas o desenvueltas de `}`), con rumbo/velocidad, altitud Base-91 `XXX}`, etiqueta `[EMERG]` y estados cortos si no hay comentario *(pendiente muestra real en terreno)*.
- **Energía:** protección por batería Li-Po 1S baja en dos umbrales (`3450 mV` apaga Wi-Fi y `3300 mV` entra en *deep sleep*; *pendiente prueba de descarga*).
- **Mensajería — Presets rápidos:** **`APRSThursday`** (`CQ HOTG de <activeCallsign> 73!` → `ANSRVR`) y **`APSPOT`** (`POTA` → `APSPOT`, cursor en índice `10` tras `REF`), junto al alta de `APSPOT` / `APSPOT-` en `isKnownMessagingBot()` y `normalizeConversationPeer()`. Modal **Nuevo Chat** ampliado a `9` filas (`y = 44 + i * 17`).
- **Mensajería — Cursor editable, *word-wrap* y borradores por chat:**
  - Cursor vertical (`|` cian en el input, amarillo en cabeceras de destinatario) navegable con **trackball izquierda/derecha** (`75 ms`) y **toque directo** (`ty = 170..203`).
  - **Borradores por chat en RAM (`8` slots LRU, `88 B/slot` = `704 B`):** preservan texto y cursor al cambiar de conversación (normalizando prefijos de bots), muestran `Borr:` en bandeja y se limpian al enviar o borrar.
  - **Salto de línea por palabras (*word-wrap*):** globos (`46` car./línea, máx. `3`) e input (`computeComposeSpans()`, `50` car./línea).
  - **Contador visual y bloqueo de límite (`65 car.`):** cápsula en cabecera y aviso `"Limite: 65 car. (Enter=TX)"` con enfriamiento de `1500 ms`.
  - **Tipografía dinámica en el input del chat:** `size 2` hasta `25` car. y `size 1` de `26` a `65` car. *(⚠️ **Nota UX:** transición sin histéresis; evaluar con más usuarios)*.
- **Build / CI:** automatización de `-DENABLE_AUTO_DEBUG_LOG=0|1` en `scripts/set_version.py` (`ON` en `-dev`/`-beta`, `OFF` en estables/RC) y validación `defaults.h == tag` en `.github/workflows/release.yml`.

### Changed
- **Radio — Balizas TX:** cambio de DTI **`!`** → **`=`**; comentario completo cada `3` balizas en RF y telemetría compacta (`V/%` o `USB`).
- **Logs:** compresión del spam `WiFi try`, silencio de DTIs no posicionales (`>`, `<`, `T`, `?`, `#`, `*`), cooldown anti-ráfaga (`30 s` / `15 s` en SOS) y buffers ampliados en `DebugLog` (`140–180 B`).

### Fixed
- **Radio — Anti-eco `TCPIP`:** evita contaminar `s_rfHeard` y omite `ACK` RF redundante cuando el duplicado llega con sesión APRS-IS activa.
- **Radio — Carrera Core 0/1:** re-verificación de `loraRxFlag` dentro de `_spiMutex` en `loopRadio()`.
- **Radio / Mensajería — Caracteres latinos:** plegado `foldLatinToAscii()` de UTF-8, ISO-8859-1 y Windows-1252 a ASCII 7 bits.
- **Mensajería — Fuga a atajos en el límite:** `return` incondicional en `ActiveView::MESSAGING`.
- **MessageStore:** guard `gotSnap` en `rewriteHistoryToSd()` y coincidencia simétrica de `WHO-IS-`.
- **ConfigManager:** `sanitizeCallsign()`/`trimInPlace()`, filtro `[A-Za-z0-9-]` en `SET_CALLSIGN`, validación de rangos y `sizeof(buf)` en `syncWithSd()`.
- **UI:** normalización de `headingToCardinal()` con `std::isfinite()` y doble `fmodf()`.

---

## [0.1.0-beta.6] - 2026-12-21

### Added
- **AutoLog SD + Captura RTC:** volcado automático por lotes en Core 0 (`/debug/auto_XXXX.log`, rotación a `128 KB`, máx. `5` archivos, pausa sin USB si batería `<= 15%`) y ring-buffer de `3 KB` en `RTC_NOINIT_ATTR` con CRC32, activo solo en builds `-dev` / `-beta`.
- **Debug Log:** versión `v<FW_VERSION>` visible en splash, menú, encabezado y cabecera `# FW=v...`.
- **Radio / Mensajería:** cola anticolisión para ACKs por RF (`1,5 s`), tabla `s_igateRfHeard` y watchdog APRS-IS (`90 s`).

### Changed
- **UI:** renombrado **"Monitor RF"** a **"Debug Log"**.
- **Mensajería:** backoff dinámico diferenciado (`35/70/120 s` en IS; `60/120/180 s` en RF/iGate).

### Fixed
- **Pantalla / Teclado:** despertar instantáneo por backlight PWM desacoplado de `_spiMutex`, `drainKeyboardQueue()` y guardas de rebote (`300 ms` / `400 ms`).
- **Mensajería:** recorte de espacios finales antes de deduplicar y `markAcked()` booleano.

---

## [0.1.0-beta.5]

### Added
- **Transporte:** modo manual **`HYB RF` / `HYB!`** (`RF_WIFI_MAP = 3`).
- **Wi-Fi:** roaming *round-robin* y escaneo ordenado por RSSI descendente.
- **Mapas y Flasheo Web:** Estudio Web (`tools/sd_preparer.html`) con `/maps/layers.json`, auditoría `403` y flasheo USB-C con MD5 y autodetección *merged*.
- **Mensajería:** deduplicación entrante `(peer, msgId, text)` (`10 min`), bots y persistencia atómica en `/msgs/history.tsv`.
