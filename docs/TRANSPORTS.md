# Modos de Transporte, Barra Superior, Política TX y SOS — TDeck-APRS

[← Volver al `README.md`](../README.md)

La barra superior (`320 px`) mantiene la **hora local centrada** (`139..180`) y alinea a la derecha la **minicápsula GPS**, la **cápsula táctil de transporte** y la **batería/USB**. **Toca la cápsula de transporte desde cualquier vista** (o pulsa **`W`** fuera del chat) para ciclar entre los cuatro modos con guardado automático en NVS/SD:

`RF ON/RF SL` → **`HYB RF/HYB!`** *(manual, Wi-Fi solo mapas)* → `HYB` *(híbrido auto)* → `IS` → vuelve a `RF ON`.

## Distribución de la Barra Superior (`v0.2.0-beta.3` / `0.2.0-dev`)

| Bloque | Coordenadas `x` | Ancho | Detalle |
| :--- | :--- | :---: | :--- |
| **Indicativo + Símbolo + MSG + Candado** | `3..118` *(máx.)* | variable | Mín. `20 px` libres antes del reloj. |
| **Reloj local / `!SOS!`** *(centro `160`)* | `139..180` | `42 px` | Tocar congela hora QSO **solo en portada de `EST. FIJA`**. |
| **Hueco Reloj → GPS** | `181..197` / `181..203` | `17–23 px` | Separación clara incluso con `!SOS!` activo. |
| **Minicápsula GPS** *(Propuesta A)* | `198..228` / `204..228` | `31` / `25 px` | Dinámica: punto de fix + satélites (`0..99`) + **`A`/`M`/`L`**. |
| **Cápsula Transporte** *(touch `231..284`)* | `233..282` | `50 px` | Separada `4 px` del GPS y `3 px` de la batería. |
| **Batería / USB** *(+ borne `2 px`)* | `286..317` | `30 + 2 px` | En USB-C muestra **`USB`** blanco sobre petróleo (`0x02F3`, contraste `6.88:1`). |

* **Minicápsula GPS (`● <sats> <A|M|L>`):**
  * **Color del punto:** verde (`GPS_LIVE`), cian (fallback con posición válida), amarillo (`NMEA` activo sin fix), rojo (sin señal `NMEA`).
  * **Modo (borde/fondo/letra):** **`A`** (`AUTO_PRIO`, borde verde si hay fix / gris sin fix), **`M`** (`MANUAL_FIXED`, fondo ámbar `0x41C0` / borde naranja / letra amarilla), **`L`** (`LAST_GPS`, fondo azul `0x0169` / borde y letra cian). Alterna **`A ↔ M`** con la tecla **`G`**.
* **Por qué muestra `USB` en vez de `100%+`:** con el cable conectado, `BAT_ADC_PIN` mide el riel de carga (`~4.7–4.9 V`) y no el voltaje real de la celda Li-Po; el porcentaje vuelve a mostrarse al operar con batería (`0x03E0` verde `> 25%`, `TFT_RED` `<= 25%`).

---

## Comparativa de los 4 Modos

| Modo | Gestión de energía | Balizas periódicas | Mensajes y ACKs |
| :--- | :--- | :--- | :--- |
| **SOLO RF** (`LORA_ONLY`) | Despierta LoRa y **apaga Wi-Fi** (mínimo ruido y mayor autonomía). | Solo LoRa UHF con el path configurado (`WIDE1-1` por defecto). | Solo LoRa UHF (`ack` por RF con cola anticolisión `1,5 s` y path configurado). |
| **HYB RF (MAP)** (`RF_WIFI_MAP = 3`) | LoRa activo + **Wi-Fi encendido solo para mapas y NTP** (APRS-IS apagado). | Solo LoRa UHF (`WIDE1-1` por defecto). | Solo LoRa UHF (`ack` por RF con cola anticolisión `1,5 s` y path configurado). |
| **HÍBRIDO** (`AUTO_HYBRID`) | LoRa activo en escucha + Wi-Fi encendido. | Solo **APRS-IS** si hay conexión; respaldo automático por **RF** si cae internet o falla el socket IS. | Bots/internet solo por **IS**; vecinos escuchados por RF (o que enviaron mensaje por RF en los últimos **60 min**) por **RF + IS**, con respaldo automático por RF si falla IS. `ack` siempre por el canal de entrada *(omite ACK RF redundante ante eco `TCPIP` si IS está activo)*. |
| **APRS-IS** (`WIFI_IS`) | Wi-Fi encendido. Respeta si dejas LoRa en `SLEEP` manualmente (útil sin antena UHF). | Solo TCP/APRS-IS (`,TCPIP*`). | Solo TCP/APRS-IS (`,TCPIP*`). |

---

## Colores e Indicadores de la Cápsula de Transporte (`pw = 50 px`)

| Etiqueta | Color de recuadro / borde | Significado |
| :--- | :--- | :--- |
| **`RF ON`** | Verde oscuro / borde y punto verdes | **SOLO RF** con radio LoRa activa en escucha (Wi-Fi apagado). |
| **`RF SL`** | Naranja oscuro / borde naranja, punto rojo | **SOLO RF** con radio LoRa dormida (`SLEEP`) manualmente. |
| **`HYB RF`** *(manual)* | **Violeta oscuro (`0x4012`) / borde lavanda (`0xE3BF`), punto cian** | **HYB RF (MAP)** manual con **Wi-Fi conectado** (mapas/NTP activos, APRS-IS apagado, todo TX/ACK por RF). |
| **`HYB RF`** *(manual)* | **Ciruela (`0x280B`) / borde y punto amarillos/rojos** | **HYB RF (MAP)** manual **buscando Wi-Fi** (amarillo) o con **Wi-Fi OFF** (rojo). |
| **`HYB!`** *(manual)* | **Magenta oscuro (`0x6006`) / borde magenta y punto de estado Wi-Fi** | **HYB RF (MAP)** manual con **LoRa en `SLEEP`**. |
| **`HYB`** + barras cian | Azul petróleo / borde y barras cian | **HÍBRIDO** con Wi-Fi y sesión **APRS-IS conectados** (balizas por IS; respaldo RF listo). |
| **`HYB`** + barras amarillas | Verde oscuro / borde y barras amarillas | **HÍBRIDO** con Wi-Fi conectado, **sin sesión APRS-IS** todavía. |
| **`HYB RF`** *(auto)* | Verde oscuro / borde verde | **HÍBRIDO** sin Wi-Fi, operando en **respaldo automático por LoRa RF**. |
| **`HYB!`** *(auto)* | Naranja oscuro / borde naranja | **HÍBRIDO** sin Wi-Fi y con LoRa en `SLEEP` (sin canal de salida). |
| **`IS`** + barras cian | **Azul / borde y barras cian** | **APRS-IS** con Wi-Fi y servidor **APRS-IS conectados y operativos**. |
| **`IS`** + barras amarillas | Gris oscuro / borde, texto y barras amarillas | **APRS-IS** con Wi-Fi conectado, **conectando o sin sesión en APRS-IS**. |
| **`IS...`** | Gris oscuro / borde y texto amarillos | **APRS-IS** con Wi-Fi encendido, **buscando red**. |
| **`IS OFF`** | Rojo oscuro / borde rojo | **APRS-IS** con **Wi-Fi apagado**. |

* **Barras Wi-Fi** (`barsX0 = px + 33`): `3` si `RSSI > -60 dBm`, `2` si `> -75 dBm`, `1` en caso contrario.
* **Animación TX/ACK** (`arrowCx = px + 38`): destella ~`1,6 s` —mostrando **`HRF`** en `HYB RF` manual— con **`↑`** en balizas/mensajes, **`↓`** invertida en ACKs y **`×`** roja si falla *(RF verde, IS cian, RF+IS amarillo)*.

---

## Política Contextual de Posición, Ambigüedad y Balizas Automáticas

El mapa, las distancias y el filtro `r/` de APRS-IS (omitido si la posición sigue en `0,0`) usan `hasValidPosition`, mientras que la **baliza automática** depende de la intención declarada por modo:

| Combinación | Prioridad de posición | Baliza automática |
| :--- | :--- | :--- |
| **`MANUAL_FIXED`** *(cualquier modo)* | `MANUAL > GPS_LIVE > GPS_LAST` | Emite tras `8 s` (`25 s` de gracia Wi-Fi en `AUTO_HYBRID`) con etiqueta `[MAN]`. |
| **`LAST_GPS`** *(móvil)* | `GPS_LIVE > GPS_LAST` | Espera **`GPS_LIVE`** validado. |
| **`LAST_GPS`** *(`EST. FIJA`)* | `GPS_LIVE > GPS_LAST` | Polling GPS **`60 s`**; luego degrada con etiqueta `[LGPS]`. |
| **`AUTO_PRIO`** *(móvil)* | `GPS_LIVE > GPS_LAST > MANUAL` | Espera **`GPS_LIVE`** validado (evita publicar la casa al salir). |
| **`AUTO_PRIO`** *(`EST. FIJA`)* | `GPS_LIVE > MANUAL > GPS_LAST` | Si hay fix emite `GPS_LIVE` limpio; sin fix hace polling **`60 s`** y degrada a `[MAN]` *(o `[LGPS]` si falta base manual)*. |

* **Ambigüedad de posición APRS (`posAmbiguity` `0..3`):** `0` = exacta, `1` = `~185 m` (`0.1'`), `2` = `~1.8 km` (`1'`), `3` = `~18.5 km` (`10'`). Cuando `> 0` omite rumbo/velocidad (`ccc/sss`); cuando `>= 2` omite `/A=`. Permite proteger tu ubicación exacta sin necesidad de ingresar coordenadas falsas.
* **Gracia inicial Wi-Fi (`25 s`):** en `AUTO_HYBRID` con Wi-Fi encendido y sin sesión APRS-IS todavía, la primera baliza espera hasta `25 s` antes de quemar una trama LoRa `SF12`. En `SOLO RF`, `HYB RF (MAP)` y `SOS` se mantiene en `8 s`.
* **Envío manual (`T` / Menú):** siempre permitido incluso sin `GPS_LIVE`, mostrando toast explícito (`Baliza TX (MANUAL)`, `Baliza TX (ULT.GPS)` o `Baliza TX enviada`).

---

## Regiones `70 cm`, Path RF, Guard de Vuelo y Emergencia SOS

* **Región LoRa `70 cm` (`ITU R1` / `R2` / `R3` / `CUSTOM`):** presets `433.775`, `433.900`, `432.500` y `434.855 MHz`, o frecuencia personalizada entre **`420.000` y `450.000 MHz`** (bloquea `868/915 MHz` y advierte fuera de `430–440 MHz`). Potencias de radioaficionados **`10 / 14 / 17 / 22 dBm`** habilitadas en todas las regiones (`10–14 dBm` recomendadas para autonomía; verificar sub-bandas locales y evitar TX en `435–438 MHz` satelital).
* **Rutas RF:** `WIDE1-1 (Std)` y `1-1, 2-1 (Rural)` (`WIDE1-1,WIDE2-1`). APRS-IS siempre usa `,TCPIP*`.
* **Guard de vuelo:** con `GPS_LIVE` validado, si `velocidad > 200 km/h` o `altitud > 9000 m`, se omite `WIDE1-1` / `WIDE2-1` en RF.
* **Emergencia SOS:** desde **Menú → `5. EMERGENCIA SOS`**, prioriza **`GPS_LIVE` real aunque estés en `MANUAL_FIXED`**, fuerza **coordenadas exactas (`posAmbiguity = 0`)**, emite cada `60 s` por `WIDE1-1,WIDE2-1` + APRS-IS y omite `CAD`, espera GPS y gracia Wi-Fi de `25 s`.
* **Aviso de radio dormida:** si LoRa queda en `SLEEP` en `SOLO RF`, `HYB RF (MAP)` o `HÍBRIDO`, el menú muestra **`LORA SLEEP`** en naranja y al intentar transmitir informa el motivo real.
