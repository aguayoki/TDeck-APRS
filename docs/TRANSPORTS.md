# Modos de Transporte, Política TX y SOS — TDeck-APRS

[← Volver al `README.md`](../README.md)

La barra superior mantiene la **hora local centrada** y agrupa el indicador GPS (punto + satélites) junto a la **cápsula táctil de transporte**. **Toca la cápsula desde cualquier vista** (o pulsa **`W`** fuera del chat) para ciclar entre los cuatro modos con guardado automático en NVS/SD:

`RF ON/RF SL` → **`HYB RF/HYB!`** *(manual, Wi-Fi solo mapas)* → `HYB` *(híbrido auto)* → `IS` → vuelve a `RF ON`.

## Comparativa de los 4 Modos

| Modo | Gestión de energía | Balizas periódicas | Mensajes y ACKs |
| :--- | :--- | :--- | :--- |
| **SOLO RF** (`LORA_ONLY`) | Despierta LoRa y **apaga Wi-Fi** (mínimo ruido y mayor autonomía). | Solo LoRa UHF con el path configurado (`WIDE1-1` por defecto). | Solo LoRa UHF (`ack` por RF con cola anticolisión `1,5 s` y path configurado). |
| **HYB RF (MAP)** (`RF_WIFI_MAP = 3`) | LoRa activo + **Wi-Fi encendido solo para mapas y NTP** (APRS-IS apagado). | Solo LoRa UHF (`WIDE1-1` por defecto). | Solo LoRa UHF (`ack` por RF con cola anticolisión `1,5 s` y path configurado). |
| **HÍBRIDO** (`AUTO_HYBRID`) | LoRa activo en escucha + Wi-Fi encendido. | Solo **APRS-IS** si hay conexión; respaldo automático por **RF** si cae internet o falla el socket IS. | Bots/internet solo por **IS**; vecinos escuchados por RF (o que enviaron mensaje por RF en los últimos **60 min**) por **RF + IS**, con respaldo automático por RF si falla IS. `ack` siempre por el canal de entrada *(omite ACK RF redundante ante eco `TCPIP` si IS está activo)*. |
| **APRS-IS** (`WIFI_IS`) | Wi-Fi encendido. Respeta si dejas LoRa en `SLEEP` manualmente (útil sin antena UHF). | Solo TCP/APRS-IS (`,TCPIP*`). | Solo TCP/APRS-IS (`,TCPIP*`). |

---

## Colores e Indicadores de la Cápsula de Transporte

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

* **Barras Wi-Fi** (en `HYB` e `IS`): `3` si `RSSI > -60 dBm`, `2` si `> -75 dBm`, `1` en caso contrario.
* **Animación TX/ACK:** durante cualquier transmisión APRS, la cápsula destella ~`1,6 s` —mostrando **`HRF`** en `HYB RF` manual— y reemplaza las barras Wi-Fi o `ON` por una flecha animada: **`↑`** en balizas/mensajes, **`↓`** invertida en ACKs salientes y **`×`** roja si falla *(RF en verde, IS en cian, RF+IS en amarillo)*.
* **SOS activo:** el reloj alterna con la insignia roja **`!SOS!`** y el borde inferior de la barra superior pulsa en rojo/amarillo.

---

## Política Contextual de Posición y Balizas Automáticas (`v0.2.0-beta.2+`)

El mapa, las distancias y el filtro `r/` de APRS-IS siguen usando `hasValidPosition` desde el arranque, pero la **baliza automática** depende de la intención declarada por modo:

| Combinación | Prioridad de posición | Baliza automática |
| :--- | :--- | :--- |
| **`MANUAL_FIXED`** *(cualquier modo)* | `MANUAL > GPS_LIVE > GPS_LAST` | Emite tras `8 s` (`25 s` de gracia Wi-Fi en `AUTO_HYBRID`) con etiqueta `[MAN]`. |
| **`LAST_GPS`** *(móvil)* | `GPS_LIVE > GPS_LAST` | Espera **`GPS_LIVE`** validado. |
| **`LAST_GPS`** *(`EST. FIJA`)* | `GPS_LIVE > GPS_LAST` | Polling GPS **`60 s`**; luego degrada con etiqueta `[LGPS]`. |
| **`AUTO_PRIO`** *(móvil)* | `GPS_LIVE > GPS_LAST > MANUAL` | Espera **`GPS_LIVE`** validado (evita publicar la casa al salir). |
| **`AUTO_PRIO`** *(`EST. FIJA`)* | `GPS_LIVE > MANUAL > GPS_LAST` | Si hay fix emite `GPS_LIVE` limpio; sin fix hace polling **`60 s`** y degrada a `[MAN]` *(o `[LGPS]` si falta base manual)*. |

* **Gracia inicial Wi-Fi (`25 s`):** en `AUTO_HYBRID` con Wi-Fi encendido y sin sesión APRS-IS todavía, la primera baliza espera hasta `25 s` para dar margen a que conecte internet antes de quemar una trama LoRa `SF12`. En `SOLO RF`, `HYB RF (MAP)` y `SOS` se mantiene en `8 s`.
* **Envío manual (`T` / Menú):** siempre permitido incluso sin `GPS_LIVE`, mostrando toast explícito (`Baliza TX (MANUAL)`, `Baliza TX (ULT.GPS)` o `Baliza TX enviada`).
* **Etiquetas de origen en comentarios:** `[MAN]`, `[LGPS]` o `[NO-FIX]` se agregan **únicamente** cuando la baliza no sale con `GPS_LIVE` validado.

---

## Path RF, Guard de Vuelo y Emergencia SOS

* **Rutas RF simplificadas:** `WIDE1-1 (Std)` *(por defecto en UHF `433.775 MHz`)* y `1-1, 2-1 (Rural)` (`WIDE1-1,WIDE2-1` para montaña o zonas sin iGate cercano). Solo aplica a LoRa; APRS-IS siempre usa `,TCPIP*`.
* **Guard de vuelo:** con `GPS_LIVE` validado, si `velocidad > 200 km/h` o `altitud > 9000 m`, se omite `WIDE1-1` / `WIDE2-1` en RF para no saturar digipeaters.
* **Emergencia SOS:** desde **Menú → `5. EMERGENCIA SOS`**, emite cada `60 s` forzando `WIDE1-1,WIDE2-1` en RF (más APRS-IS si está disponible), omitiendo `CAD`, la espera GPS y la gracia Wi-Fi de `25 s`.
* **Aviso de radio dormida:** si LoRa queda en `SLEEP` en `SOLO RF`, `HYB RF (MAP)` o `HÍBRIDO`, el menú muestra **`LORA SLEEP`** en naranja y al intentar transmitir informa el motivo real (`LoRa en SLEEP`, `APRS-IS desconectado`, etc.).
