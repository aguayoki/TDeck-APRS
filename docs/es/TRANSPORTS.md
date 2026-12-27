# Transportes, Barra Superior, Balizas Configurables y SOS — TDeck-APRS

[← Volver al `README.es.md`](../../README.es.md) · [English](../en/TRANSPORTS.md)

La barra superior (`320 px`) mantiene el **reloj centrado** (`139..180`) y alinea a la derecha la **minicápsula GPS**, la **cápsula táctil de transporte** y la **batería/USB**. **Toca la cápsula de transporte desde cualquier vista** (o pulsa **`W`** fuera del chat) para ciclar los 4 modos, guardando en la memoria interna del equipo (y en MicroSD si está insertada):

`RF ON/RF SL` → **`HYB RF/HYB!`** *(manual, Wi-Fi solo mapas)* → `HYB` *(híbrido auto)* → `IS` → vuelve a `RF ON`.

## Distribución de la Barra Superior (`320 px`)

| Bloque | Coordenadas `x` | Ancho | Detalle |
| :--- | :--- | :---: | :--- |
| **Indicativo + Símbolo + MSG + Candado** | `3..118` *(máx.)* | variable | Mín. `20 px` libres antes del reloj. |
| **Reloj local / `!SOS!`** *(centro `160`)* | `139..180` | `42 px` | Tocar congela hora QSO **solo en portada de `EST. FIJA`**. |
| **Hueco Reloj → GPS** | `181..197` / `181..203` | `17–23 px` | Separación clara incluso con `!SOS!`. |
| **Minicápsula GPS** *(dinámica)* | `198..228` / `204..228` | `31` / `25 px` | Punto fix + satélites (`0..99`) + **`A`/`M`/`L`** (márgenes `2 px`). |
| **Cápsula Transporte** *(touch `231..284`)* | `233..282` | `50 px` | `4 px` desde GPS, `3 px` desde batería. |
| **Batería / USB** *(+ borne `2 px`)* | `286..317` | `30 + 2 px` | En USB-C muestra **`USB`** blanco sobre petróleo **`0x02F3`** (`6.88:1`). |

* **Minicápsula GPS (`● <sats> <A|M|L>`):** punto verde (`GPS_LIVE`), cian (fallback válido), amarillo (`NMEA` sin fix), rojo (sin `NMEA`). Modo **`A`** (`AUTO_PRIO`), **`M`** (`MANUAL_FIXED`, ámbar/naranja), **`L`** (`LAST_GPS`, azul/cian). Alterna **`A ↔ M`** con **`G`**.
* **Por qué `USB` en vez de `100%+`:** conectado a USB-C, `BAT_ADC_PIN` mide el riel de carga (`~4.7–4.9 V`), no la celda Li-Po (`0x03E0` verde `> 25%`, `TFT_RED` `<= 25%` desconectado).

---

## Comparativa de los 4 Modos

| Modo | Gestión de energía | Balizas periódicas | Mensajes y ACKs |
| :--- | :--- | :--- | :--- |
| **SOLO RF** (`LORA_ONLY`) | Despierta LoRa y **apaga Wi-Fi**. | Solo LoRa UHF (`WIDE1-1` por defecto). | Solo LoRa UHF (cola ACK `1,5 s`). |
| **HYB RF (MAP)** (`RF_WIFI_MAP = 3`) | LoRa activo + **Wi-Fi solo mapas/NTP** (APRS-IS OFF). | Solo LoRa UHF (`WIDE1-1` por defecto). | Solo LoRa UHF (cola ACK `1,5 s`). |
| **HÍBRIDO** (`AUTO_HYBRID`) | LoRa RX activo + Wi-Fi ON. | **APRS-IS** si hay sesión; respaldo automático **RF** si cae. | Bots/internet por **IS**; vecinos RF (últimos **60 min**) por **RF + IS**, respaldo RF si falla IS *(omite ACK RF redundante ante eco `TCPIP` si IS está arriba)*. |
| **APRS-IS** (`WIFI_IS`) | Wi-Fi ON. Respeta si dejas LoRa en `SLEEP`. | Solo TCP/APRS-IS (`,TCPIP*`). | Solo TCP/APRS-IS (`,TCPIP*`). |

---

## Colores de la Cápsula de Transporte (`pw = 50 px`)

| Etiqueta | Color de recuadro / borde | Significado |
| :--- | :--- | :--- |
| **`RF ON`** | Verde oscuro / borde y punto verdes | **SOLO RF**, LoRa RX ON (Wi-Fi OFF). |
| **`RF SL`** | Naranja oscuro / borde naranja, punto rojo | **SOLO RF**, LoRa dormido (`SLEEP`). |
| **`HYB RF`** *(manual)* | **Violeta (`0x4012`) / lavanda (`0xE3BF`), punto cian** | **HYB RF (MAP)** con **Wi-Fi conectado** (TX/ACK solo RF). |
| **`HYB RF`** *(manual)* | **Ciruela (`0x280B`) / amarillo o rojo** | **HYB RF (MAP)** buscando Wi-Fi (amarillo) o Wi-Fi OFF (rojo). |
| **`HYB!`** *(manual)* | **Magenta (`0x6006`) / borde magenta** | **HYB RF (MAP)** con LoRa en `SLEEP`. |
| **`HYB`** + barras cian | Petróleo / cian | **HÍBRIDO** con Wi-Fi + **APRS-IS OK**. |
| **`HYB`** + barras amarillas | Verde oscuro / amarillo | **HÍBRIDO** con Wi-Fi OK, sin sesión APRS-IS. |
| **`HYB RF`** *(auto)* | Verde oscuro / verde | **HÍBRIDO** en **respaldo automático LoRa RF**. |
| **`HYB!`** *(auto)* | Naranja oscuro / naranja | **HÍBRIDO** sin Wi-Fi y LoRa en `SLEEP`. |
| **`IS`** + barras cian | **Azul / cian** | **APRS-IS** conectado y operativo. |
| **`IS`** + barras amarillas | Gris oscuro / amarillo | **APRS-IS** conectando/reintentando. |
| **`IS...`** | Gris oscuro / amarillo | **APRS-IS** buscando Wi-Fi. |
| **`IS OFF`** | Rojo oscuro / rojo | **APRS-IS** con Wi-Fi OFF. |

* **Barras Wi-Fi** (`barsX0 = px + 33`): `3` si `> -60 dBm`, `2` si `> -75 dBm`, `1` en otro caso.
* **Animación TX/ACK** (`arrowCx = px + 38`): `~1,6 s` (`HRF` en `HYB RF` manual), **`↑`** baliza/msg, **`↓`** ACK, **`×`** roja en error.

---

## Campos de Baliza Configurables y Presupuesto Dinámico (`v0.2.0-beta.4`)

Las pruebas de terreno en LoRa `SF12` (log `CA3AHT-7` de Alonso **`CA3AHT`**) detectaron dos problemas de UX del formato fijo anterior:
1. Enviar el comentario completo solo **1 de cada 3 balizas RF** (`65,2%` compactas en `CA3AHT-7` frente a `100%` completas en `APRS-IS`) se percibía demasiado restrictivo.
2. Un comentario de `38–42` caracteres sumado a velocidad/altitud superaba los `47` caracteres útiles del antiguo `StationInfo::comment[48]`, recortando el voltaje/`USB` al final en otros T-Deck.

En `v0.2.0-beta.4` ambos se resuelven con **`beaconFieldsMask`** + **`beaconCommentEveryN`**, presupuesto dinámico (`infoFull <= 94 B`) y **`StationInfo::comment[80]`** (`79` car. visibles, `2` líneas en la tarjeta del mapa):

| Ajuste (`beaconFieldsMask`) | Bit | Overhead | Nota |
| :--- | :---: | :---: | :--- |
| **`Baliza: Rumbo/Vel`** (`ccc/sss`) | `0x01` | `7 B` | Campo acoplado APRS 1.0.1; requiere GPS en vivo, `>= 5,5 km/h` y `>= 20 m` (o `>= 15 km/h`) y `posAmbiguity == 0`. |
| **`Baliza: Altitud`** (`/A=xxxxxx`) | `0x02` | `9 B` | Se omite si `posAmbiguity >= 2`. |
| **`Baliza: [MAN/LGPS]`** (`[MAN]`/`[LGPS]`/`[NO-FIX]`) | `0x04` | máx. `9 B` | Recomendado ON para distinguir posiciones manuales del GPS real en otros equipos. |
| **`Baliza: Bat/USB`** (`4.05V` / `4.05V 96%` / `USB`) | `0x08` | `6–10 B` | Telemetría de batería (`V` en baliza completa, `V %` en compacta RF). |

| Perfil activo | Overhead opcional | Máx. comentario | Máx. `infoFull` |
| :--- | :---: | :---: | :---: |
| **Todo ON** *(default `0x0F`)* | `31 B` | **`42` car.** | `94 B` |
| **Sin batería** (`0x07`) | `25 B` | **`48` car.** | `94 B` |
| **Sin batería ni etiqueta** (`0x03`) | `16 B` | **`57` car.** | `94 B` |
| **Solo altitud** (`0x02`) | `9 B` | **`64` car.** | `94 B` |
| **Solo comentario** (`0x00`) | `0 B` | **`67` car.** | `88 B` |

* **`Texto RF cada` (`beaconCommentEveryN`, `1..3`, default `3`):** **`Todas (1)`** envía comentario completo en **cada** baliza RF (más tiempo en aire `SF12`); **`Cada 2`** cada dos; **`Cada 3`** cada tres (default). **`APRS-IS` y `SOS` envían siempre comentario completo; `SOS` fuerza todos los campos ON (`0x0F`) y coordenadas exactas (`posAmbiguity = 0`).**

---

## Política Contextual de Posición y Ambigüedad APRS

| Combinación | Prioridad | Baliza automática |
| :--- | :--- | :--- |
| **`MANUAL_FIXED`** *(cualquier modo)* | `MANUAL > GPS_LIVE > GPS_LAST` | Emite tras `8 s` (`25 s` gracia Wi-Fi en `AUTO_HYBRID`) con `[MAN]` *(si ON)*. |
| **`LAST_GPS`** *(móvil)* | `GPS_LIVE > GPS_LAST` | Espera **`GPS_LIVE`**. |
| **`LAST_GPS`** *(`EST. FIJA`)* | `GPS_LIVE > GPS_LAST` | Polling GPS **`60 s`**; luego `[LGPS]`. |
| **`AUTO_PRIO`** *(móvil)* | `GPS_LIVE > GPS_LAST > MANUAL` | Espera **`GPS_LIVE`**. |
| **`AUTO_PRIO`** *(`EST. FIJA`)* | `GPS_LIVE > MANUAL > GPS_LAST` | `GPS_LIVE` si hay fix; polling **`60 s`**, luego `[MAN]` *(o `[LGPS]`)*. |

* **Ambigüedad APRS (`posAmbiguity` `0..3`):** `0` = exacta, `1` = `~185 m`, `2` = `~1.8 km`, `3` = `~18.5 km`. Suprime `ccc/sss` si `> 0` y `/A=` si `>= 2`.
* **Envío manual (`T` / Menú):** permitido siempre sin `GPS_LIVE` (`2000 ms` de enfriamiento anti-doble disparo).

---

## Regiones `70 cm`, Path RF, Guard de Vuelo y Emergencia SOS

* **Región LoRa `70 cm` (`ITU R1` / `R2` / `R3` / `CUSTOM`):** presets `433.775`, `433.900`, `432.500`, `434.855 MHz`, o custom **`420.000–450.000 MHz`** (bloquea `868/915 MHz`, advierte fuera de `430–440 MHz`). Potencias ham **`10 / 14 / 17 / 22 dBm`** habilitadas en todas las regiones (`10–14 dBm` recomendadas; evitar TX en `435–438 MHz`).
* **Rutas RF:** `WIDE1-1 (Std)` y `1-1, 2-1 (Rural)`. APRS-IS usa `,TCPIP*`.
* **Guard de vuelo:** omite `WIDE1-1`/`WIDE2-1` en RF si `velocidad > 200 km/h` o `altitud > 9000 m`.
* **SOS:** **Menú → `5. EMERGENCIA SOS`** prioriza **`GPS_LIVE`**, fuerza **posición exacta (`0`)** y **todos los campos (`0x0F`)**, emitiendo cada `60 s` por `WIDE1-1,WIDE2-1` + APRS-IS sin `CAD`.
