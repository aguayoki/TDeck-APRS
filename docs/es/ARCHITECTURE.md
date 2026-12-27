# Arquitectura y Detalles Técnicos — TDeck-APRS

[← Volver al `README.es.md`](../../README.es.md) · [English](../en/ARCHITECTURE.md)

Referencia técnica interna de los subsistemas en `src/`.

## Modos Operativos y Filtro Global

* **4 modos** *(con **SSID por Modo**: `FIJO` / `POR MODO` `0..15` y capa automática opcional `autoByMode`)*: `CAMINAR`, `BICICLETA`, `CONDUCIR`, `EST. FIJA` (reloj UTC/Local, QSO y `APRS Wx`).
* **Filtro global (`TODAS`, `RF`, `IS`, `MSG`, `OBJ`, `WX`):** compartido entre Portada, Lista y Mapa; `Target` siempre visible y tocable; tarjeta `WX` de `EST. FIJA` independiente.

---

## Radio LoRa SX1262 y Codec APRS (`src/radio/TransportManager.cpp`)

* **Frecuencia y región (`resolveEffectiveLoRaFreqMhz()`):** `433.775 MHz` por defecto (`BW 125 kHz`, `SF12`, `CR 4/5`, `SW 0x12`, `RxBoostedGainMode`, `DIO2`, `140 mA`); ITU `R1/R2/R3/CUSTOM` (`420.000–450.000 MHz`) y potencias ham `10/14/17/22 dBm`.
* **CAD (LBT):** `4` intentos × `700–1200 ms` (`SF12`, bypass en SOS); re-verificación de `loraRxFlag` dentro de `_spiMutex`.
* **Balizas TX configurables (`beaconFieldsMask` + `beaconCommentEveryN`):**
  * DTI **`=`**, presupuesto dinámico `ConfigManager::getMaxCommentLen()` manteniendo `infoFull <= 94 B` (`42..67` car.; `cmtBuf[88]`, `infoFull[176]`, `infoCompact[96]`).
  * `SOS` fuerza `effMask = 0x0F`, `effAmbig = 0`, `WIDE1-1,WIDE2-1` y omite `CAD`.
  * **Guard anti-drift:** `ccc/sss` solo con `speedKmh >= 5.5` y `>= 20 m` recorridos (o `>= 15 km/h`); `WALK` rápido y `turnTrigger` (`>= 6 km/h`, `>= 20 s`) exigen `>= 30 m` (`beaconDistKm()`).
  * Ambigüedad (`applyAprsAmbiguity()`), guard de vuelo (`> 200 km/h` o `> 9000 m`), omite `r/0/0` en APRS-IS sin posición.
* **RX:** sin compresión, Base-91, **Mic-E** (`'`, `` ` ``, `0x1C`, `0x1D`, alt Base-91, `[EMERG]`), objetos (`;`), `WX`, terceros `}` con **anti-eco `TCPIP`**. **`StationInfo::comment[80]`** (`79` car. visibles) evita cortar `V`/`USB`/`[MAN]`. `isKnownMessagingBot()` incluye `CA2RXU-15`, `CA3EAP-12`, `SMSGTE`, `WXBOT`, `WHO-IS`, `ANSRVR` y `APSPOT`.
* **Comentarios legibles:** parser `WX` estricto, `PHG`/`RNG`, `foldLatinToAscii()`, limpieza DAO y `[TLM]` para telemetría Base-91 aislada.

---

## GNSS Multi-Revisión, Velocidad Anti-Drift y RTC Offline (`src/main.cpp`)

* **Auto-baud `9600` / `38400 bps`:** ventana `6 s` + limpieza de búfer RX.
* **Filtro GNSS:** `location.isUpdated() && isValid()`, `S >= 4`, `0.0 < HDOP <= 5.0`, frescura `<= 2000/3000 ms`, altitud `[-500, 50000] m`, confirmación `3` épocas (`700–5000 ms`, `<= 250 m`, `|dAlt| <= 300 m`), anti-salto (`> 1,0 km` a `> 350 km/h` o `> 300 m` en `<= 10 s`) con re-anclaje `3` épocas desde `lastGps*`.
* **Confirmación de velocidad (`2` épocas):** descarta picos de multitrayecto estando detenido (`2` épocas `>= 4 km/h` o paso `>= 18 m`; `< 2.0 km/h` → `0`).
* **RTC UTC offline (`gpsCivilToUtcEpoch()` + `settimeofday()`):** conversión civil→UTC pura que sincroniza el sistema al fijar y cada `300 s` si la deriva supera `±2 s`.
* **Prioridad (`resolveActivePosition()`):** `SOS` fuerza `GPS_LIVE`; `EST. FIJA + AUTO_PRIO` usa `GPS_LIVE > MANUAL > GPS_LAST`. Omite precarga de mapas en `0,0`.

---

## Mensajería APRS (`src/core/MessageStore.cpp`, `src/ui/ViewMessaging.cpp`, `src/ui/UIInput.cpp`)

* `::DEST     :texto{seq`, `ACK`/`REJ` estricto, dedup `10 min` `(peer, msgId, text)`, backoff diferenciado (`35/70/120 s` IS / `60/120/180 s` RF/iGate), cola ACK RF `1,5 s`, avance coprimo `+17`, filtro `g/`.
* **TSV 5 columnas retrocompatible (`/msgs/history.tsv`):** `O|I\tpeer\tstatus\tepochUtc\ttext\n` (`row[128]`, `lineBuf[160]`, `.tmp` + `rename`, `gotSnap`). Filas *legacy* de 4 col. cargan con `epochUtc = 0`.
* **Modal `+ NUEVO` (`UIManager::activateNewChatItem(int)`):** `kQuickBots[4]` (`SMSGTE`, `WXBOT`, `WHO-IS`, `ANSRVR`, en blanco), presets cian con `?` **`kCa2rxuPresetIdx = 4`** (`CA2RXU-15`) y **`kCa3eapPresetIdx = 5`** (`CA3EAP-12`) (`_composeText = "?"`, `_composeCursor = 1`, sin TX auto), `kAprsThursdayPresetIdx = 6` (`ANSRVR`), `kApSpotPresetIdx = 7` (`APSPOT`, sin `APTEST`) y `kNewChatCustomIdx = 8`. Trackball y táctil comparten el mismo camino.
* **UX:** `_composeText.trim()` antes de enviar (bloquea mensajes de puros espacios), `"DD/MM HH:MM"` local (`0x9CD3`), `8` borradores LRU (`704 B`), *word-wrap* (`46`/`50`), `size 2/1` dinámico y tope `65` car.

---

## Localización (`src/ui/Strings.h`), Editor Responsivo y UX Sin SD

* **`i18n` sin RAM:** `struct UiStrings` con `kStrEs`/`kStrEn` en flash (**`17999 B`**, ASCII 7 bits, **`DEFAULT_UI_LANG = 1` EN**). Fila `0` (`SET_UI_LANG`) conmuta en vivo; botones inferiores `<= 8` car.; etiquetas de usuario sin jerga `NVS`/`PSRAM`/`I2S`/`SX1262` (`bootAllocRam`, `loraSleepBadge`). `DebugLog` permanece en un idioma.
* **Editor de texto responsivo en Configuración (`ViewSettings.cpp`, `UIInput.cpp`, `UIManager.h`):** `getEditableTextMaxLen(int)` unificado (`9 / 6 / getMaxCommentLen(mask) / 46 / 7 / 11 / 32`), `_settingEditCursor`, caja `312×48 px` reutilizando `computeComposeSpans()` (`size 2 <= 25`, `size 1` `1` línea `26..50`, *wrap* `2` líneas `51..67`), cursor vertical `TFT_CYAN`, cápsula contadora (`msgCntFmt`, alerta amarilla `<= 10` solo si `maxLen >= 20`, doble borde rojo en `0`, `%u/%u (+%u)` si excede tope), `%.18s..` en reposo, toast `setEditLimitFmt` (`1,5 s`), trackball `Izq/Der` (`75 ms`), `moveSettingCursorVertical(int)` (`Arr/Abj`) y toque directo (`ty = 170..203`).
* **Comportamiento limpio sin SD:** `ViewMap` sale sin activar `mapNeedsFetch` (`mapNoSd`); `ViewMessaging` aclara historial solo en RAM (`inboxEmpty1NoSd` / `msgEmpty1NoSd`); `ViewDebug` atenúa botón `NO SD`/`SIN SD`; `ViewSettings` atenúa `SET_SD_SYNC` como `[NO SD]`/`[SIN SD]` con `setSavedNoSd`/`setFooterNoSdFmt` (y corrige `ON R%u` a `activeWifiSlot + 1`, `R1..R3`); `main.cpp` y `MapManager::loadLayersConfig(false)` registran ausencia de SD con `isError = false`.

---

## Barra Superior, Red, Energía y Persistencia

* **Barra superior:** reloj `139..180` (`touch` solo en portada `EST. FIJA`), GPS Propuesta A (`25/31 px`, anclado `x = 228`), transporte `pw = 50` (`233..282`, touch `231..284`), batería `bw = 30` (`286..317`, **`USB`** blanco sobre `0x02F3`, `6.88:1`).
* **FreeRTOS / SD / Mapas:** `s_netMutex`, watchdog APRS-IS `90 s`, guard `45 KB` RAM interna pre-TLS, `.tmp` atómico, cabecera `# TDeck-APRS Debug Log`, `User-Agent: TDeck-APRS/2.0 (...)` y `ViewMap` con `2` líneas de comentario (`48 + 48`).
* **Batería Li-Po 1S:** media recortada de **`24 × 1000 µs` (~`24 ms`)** descartando `4` menores y `4` mayores, omite actualización EMA durante y `1 s` tras TX (`txAnimUntilMs`), EMA `16/20 + 4/20`, caída máx. `-40 mV / 3 s`, histéresis USB (`4160/4120 mV`) y corte `3450 / 3300 mV`.
* **Persistencia:** NVS (`3eap_deck` / `3eap_msg`, `APZEAP` intacto), `buf[72]` en `syncWithSd()` para comentarios de `67` car., auto-retorno `30 s` y enfriamiento `2000 ms` en baliza manual (`_lastManualBeaconMs`).
