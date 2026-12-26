# CA3EAP T-Deck — Firmware APRS Híbrido (LoRa UHF + APRS-IS)

Firmware modular **Zero-Config** para **LilyGO T-Deck Plus** (ESP32-S3, SX1262 LoRa UHF, GPS, pantalla táctil, trackball y teclado QWERTY) acompañado de un **Estudio Web todo-en-uno** para flasheo por USB-C, configuración del equipo, gestión de capas (`/maps/layers.json`) y precarga/auditoría de mapas offline.

* **Último release publicado:** `v0.2.0-beta.2` *(anterior: `v0.2.0-beta.1`; desarrollo en `main`: `0.2.0-dev` hacia `v0.2.0-beta.3`)*

* **Cambios y Hoja de Ruta:** [`CHANGELOG.md`](CHANGELOG.md) · [`docs/ROADMAP.md`](docs/ROADMAP.md)

* **Estudio Web (Flasheo USB-C + Config + Mapas SD):** <https://aguayoki.github.io/TDeck-APRS/>

* **Releases y Binarios Unificados:** <https://github.com/aguayoki/TDeck-APRS/releases>

## Instalación y Puesta en Marcha Rápida (Sin Compilar)

### Requisitos

* **LilyGO T-Deck Plus** (versión UHF 433 MHz) y cable **USB-C de datos**.

* **Navegador compatible:** Google Chrome, Brave o Microsoft Edge (requeridos para Web Serial API y acceso directo a MicroSD).

* **Tarjeta MicroSD** formateada en **FAT32** *(opcional; el equipo también opera sin SD guardando ajustes en NVS)*.

### Paso 1: Flashear el Firmware por USB-C

1. Abre [**https://aguayoki.github.io/TDeck-APRS/**](https://aguayoki.github.io/TDeck-APRS/) y entra en la pestaña **3. USB Flash**.

2. Deja seleccionado **"Descargar último Release desde GitHub"** (`aguayoki/TDeck-APRS`) y la dirección **`0x0 (Imagen Merged Completa)`** *(el binario se sirve directamente desde GitHub Pages vía `firmware/latest.json` para evitar bloqueos CORS del navegador)*. Si subes un `.bin` local, el flasheador autodetecta por cabecera (`0xE9` / `0xE9`) si es una imagen *merged* completa y valida su **MD5** tras la escritura.

   * Opciones de seguridad disponibles: **Borrar flash completa (`eraseAll`)** y **Compresión zlib** *(desactivada por defecto en ESP32-S3 USB-C)*, con `flashSize`, `flashMode` y `flashFreq` fijados en `keep`.

3. Conecta el T-Deck por USB-C y pulsa **Conectar USB-C y Flashear Firmware**.

4. Selecciona el puerto serie del ESP32-S3 (`USB JTAG/serial debug unit`) y espera a que finalice la escritura y el reinicio.

   > **Nota:** Si el puerto no entra en modo programación automáticamente, apaga el T-Deck, mantén presionado el botón central del **Trackball** mientras lo enciendes, y vuelve a pulsar flashear. Si al terminar la pantalla sigue apagada, apaga y vuelve a encender el interruptor físico.

### Paso 2: Configurar el Equipo y Preparar Mapas Offline en la MicroSD

1. Inserta la tarjeta MicroSD (FAT32) en tu computador.

2. En [**https://aguayoki.github.io/TDeck-APRS/**](https://aguayoki.github.io/TDeck-APRS/), pulsa **Seleccionar Carpeta Raiz MicroSD** y otorga permisos de lectura/escritura.

3. En la pestaña **1. Equipo**, completa:

   * **Indicativo / SSID Base** (ej. `CA3EAP-7`; el *Passcode* APRS-IS se calcula automáticamente).

   * **Frecuencia LoRa UHF** (`433.775 MHz Chile/EU` por defecto) y **Potencia TX** (`10 dBm Eco` recomendada para ahorrar batería).

   * **Ubicación Base:** ingresa tu **Grid Maidenhead** de 6 caracteres (ej. `FF46qn`) o haz doble clic sobre tu punto en el mapa interactivo.

   * **Baudrate GPS:** `Auto (9600 / 38400)` por defecto, o fijo si deseas saltar la detección inicial.

   * **Redes Wi-Fi** (hasta 3 perfiles) y **API Key gratuita de Thunderforest** *(recomendada como motor principal para precargar mapas offline especializados en la MicroSD)*.

4. En la pestaña **2. Mapas SD**, elige qué capas estarán activas en el ciclo del T-Deck (`/maps/layers.json`, con autoguardado al marcar cada casilla) y, si lo deseas, activa el **cambio automático según modo operativo** (ej. `CAMINAR → OUTD`, `BICICLETA → CYCL`, `CONDUCIR → TRNS`, `EST. FIJA → OSM`).

5. Pulsa **Onboarding Rapido: Config + Pack Mapa 5km (Z10-Z13)** *(en `1. Equipo`)* para guardar `/config/tdeck.json`, `/maps/layers.json` (y `/maps/apikey.txt` si ingresaste clave) y bajar el pack inicial de 5 km en formato nativo `RGB565` usando **Thunderforest Atlas** (o tu primera capa Thunderforest habilitada) si tienes API Key, o **OpenTopoMap** (`topo`) si no la ingresaste. **`/maps/osm` solo se descarga automáticamente desde el T-Deck por Wi-Fi.**

6. Inserta la MicroSD en el T-Deck y enciéndelo: el firmware importará `/config/tdeck.json` a su memoria NVS y cargará `/maps/layers.json` automáticamente.

*(Si enciendes el T-Deck sin MicroSD, puedes configurar indicativo, ubicación, frecuencia, baudrate GPS y escanear redes Wi-Fi directamente desde **Menú → Configuración**).*

## Modos de Transporte y Enrutamiento

La barra superior mantiene la **hora local centrada** y agrupa el indicador GPS (punto + satélites) junto a la **cápsula táctil de transporte**. **Toca la cápsula desde cualquier vista** (o pulsa **`W`** fuera del chat) para ciclar entre los cuatro modos con guardado automático en NVS/SD:

`RF ON/RF SL` → **`HYB RF/HYB!`** *(manual, Wi-Fi solo mapas)* → `HYB` *(híbrido auto)* → `IS` → vuelve a `RF ON`.

| Modo | Gestión de energía | Balizas periódicas | Mensajes y ACKs | 
| ----- | ----- | ----- | ----- | 
| **SOLO RF** (`LORA_ONLY`) | Despierta LoRa y **apaga Wi-Fi** (mínimo ruido y mayor autonomía). | Solo LoRa UHF con el path configurado (`WIDE1-1` por defecto). | Solo LoRa UHF (`ack` por RF con cola anticolisión `1,5 s` y path configurado). | 
| **HYB RF (MAP)** (`RF_WIFI_MAP = 3`) | LoRa activo + **Wi-Fi encendido solo para mapas y NTP** (APRS-IS apagado). | Solo LoRa UHF con el path configurado (`WIDE1-1` por defecto). | Solo LoRa UHF (`ack` por RF con cola anticolisión `1,5 s` y path configurado). | 
| **HÍBRIDO** (`AUTO_HYBRID`) | LoRa activo en escucha + Wi-Fi encendido. | Solo **APRS-IS** si hay conexión; respaldo automático por **RF** si cae internet o falla el socket IS. | Bots/internet solo por **IS**; vecinos escuchados por RF (o que enviaron mensaje por RF en los últimos **60 min**) por **RF + IS**, con respaldo automático por RF si falla IS. `ack` siempre por el canal de entrada. | 
| **APRS-IS** (`WIFI_IS`) | Wi-Fi encendido. Respeta si dejas LoRa en `SLEEP` manualmente (útil sin antena UHF). | Solo TCP/APRS-IS (`,TCPIP*`). | Solo TCP/APRS-IS (`,TCPIP*`). | 

### Colores e Indicadores de la Cápsula de Transporte

| Etiqueta | Color de recuadro / borde | Significado | 
| ----- | ----- | ----- | 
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

*(En `HYB` e `IS`, las **3 barras** reflejan la intensidad Wi-Fi: 3 si `RSSI > -60 dBm`, 2 si `> -75 dBm`, 1 en caso contrario. Durante **cualquier transmisión APRS**, la cápsula destella \~1,6 s —mostrando **`HRF`** en el modo manual `HYB RF`— y reemplaza las barras Wi-Fi o `ON` por una flecha animada: **`↑`** en balizas/mensajes, **`↓`** invertida en ACKs salientes y **`×`** roja si falla; el color distingue RF en verde, IS en cian y RF+IS en amarillo. En **SOS activo**, el reloj alterna con la insignia roja **`!SOS!`** y el borde inferior de la barra superior pulsa en rojo/amarillo).*

### Path RF y Emergencia SOS

* **Rutas RF simplificadas:** `WIDE1-1 (Std)` *(valor por defecto recomendado para LoRa UHF 433,775 MHz)* y `1-1, 2-1 (Rural)` (`WIDE1-1,WIDE2-1` para montaña o zonas sin iGate cercano). La opción de path aplica únicamente a transmisiones LoRa; todo lo enviado por APRS-IS usa `,TCPIP*`.

* **Emergencia SOS:** Al activar SOS desde **Menú → `5. EMERGENCIA SOS`**, las balizas salen cada 60 s forzando **`WIDE1-1,WIDE2-1`** en RF (y también por APRS-IS si está disponible).

* **Aviso de radio dormida:** Si LoRa queda en `SLEEP` estando en `SOLO RF`, `HYB RF (MAP)` o `HÍBRIDO`, el menú muestra la insignia **`LORA SLEEP`** en naranja y al intentar transmitir se informa el motivo real (`LoRa en SLEEP`, `APRS-IS desconectado`, etc.).

## Mapa Táctico Offline y Capas (`/maps/layers.json`)

Renderizado acelerado desde PSRAM (`320×240`) con **caché `3×2`** (`6` slots en PSRAM; cubre los `320×180 px` útiles sin franjas laterales en cualquier desplazamiento) y un vocabulario controlado de **7 capas PNG `256×256`**, cada una en su propia carpeta dentro de la MicroSD:

| ID (`layers.json`) | HUD | Carpeta SD | Proveedor | API Key | Precarga offline recomendada | 
| ----- | ----- | ----- | ----- | ----- | ----- | 
| `osm` | `OSM` | `/maps/osm` | OpenStreetMap clásico | No | **Solo descarga automática desde el T-Deck por Wi-Fi** | 
| `topo` | `TOPO` | `/maps/topo` | OpenTopoMap | No | T-Deck, Estudio Web o CLI (`1` hilo, pausa `>= 0.5 s`) | 
| `tf_outdoors` | `OUTD` | `/maps/tf_outdoors` | Thunderforest Outdoors | Sí | **Recomendada** (senderos / curvas, ideal Caminar) | 
| `tf_atlas` | `ATLS` | `/maps/tf_atlas` | Thunderforest Atlas | Sí | **Recomendada** (urbano / calles, alternativa a OSM) | 
| `tf_cycle` | `CYCL` | `/maps/tf_cycle` | Thunderforest OpenCycleMap | Sí | **Recomendada** (ciclovías / rutas, ideal Bicicleta) | 
| `tf_transport` | `TRNS` | `/maps/tf_transport` | Thunderforest Transport | Sí | **Recomendada** (vial / transporte, ideal Conducir) | 
| `tf_landscape` | `LAND` | `/maps/tf_landscape` | Thunderforest Landscape | Sí | **Recomendada** (relieve limpio) | 

> **Recomendación para mapas descargados en SD:** usa **Thunderforest** como motor principal (API Key gratuita de `thunderforest.com`, guardada en `/config/tdeck.json` y `/maps/apikey.txt`). Además de permitir descargas rápidas y consistentes desde el Estudio Web o el script CLI, ofrece estilos especializados según el modo operativo (`autoByMode` en `/maps/layers.json`).
>
> **Sobre OpenStreetMap clásico (`/maps/osm`):** por la política de uso de los servidores voluntarios de `tile.openstreetmap.org`, las descargas offline desde navegador y scripts externos están bloqueadas y devuelven la imagen `"403 Access blocked"` incluso con código HTTP `200`. Por eso, `/maps/osm` **solo se descarga automáticamente desde el T-Deck por Wi-Fi** (con verificación de cabecera `X-Blocked`, detección visual anti-403 sobre `RGB565` y enfriamiento de `10 min` en `MapManager.cpp`).

*(Si no existe `/maps/layers.json`, el firmware usa por defecto `osm`, `topo` y `tf_outdoors` para mantener compatibilidad con instalaciones previas).*

### Estudio Web (`tools/sd_preparer.html`)

Abre `tools/sd_preparer.html` en **Google Chrome, Brave o Edge** para:

* Configurar `/config/tdeck.json` (incluyendo el modo `HYB RF (MAP)` en `cfgTransport`) y gestionar las capas activas del T-Deck en `/maps/layers.json` (con autoguardado al modificar casillas, estado de sincronización y asignación opcional por modo operativo).

* Flashear por USB-C con verificación **MD5** integrada sin dependencias externas, autodetección de imágenes *merged* por cabecera (`0xE9` / `0xE9`), rechazo de binarios inválidos y controles para `eraseAll` y compresión zlib.

* Precargar en lote teselas faltantes de **Thunderforest** y **OpenTopoMap** (`Bajar Capa Actual` / `Bajar Faltantes de Todas las Capas Activas`), con corte automático ante `HTTP 403`, `429`, `X-Blocked` o 5 errores consecutivos.

* Visualizar y vaciar carpetas *legacy* (`/maps/custom`) si existen de versiones anteriores.

* Omitir descargas web hacia `/maps/osm` (con casilla opcional de **vista previa referencial** para evitar carteles `403` al navegar el mapa desde archivos locales `file://`).

* Ejecutar **`Auditar 403/Corruptas`** desde el inventario MicroSD para detectar y eliminar avisos `"403 Access blocked"` en `/maps/osm`, archivos `.rgb565` truncados (`!= 131072 B`) y temporales `.tmp` huérfanos.

### Utilidad CLI Avanzada (`tools/fetch_tiles.py`)

Herramienta opcional de línea de comandos para usuarios avanzados que prefieren descargas más rápidas o automatizadas por Grid Maidenhead/coordenadas sin depender del navegador (solo requiere `pip install pillow`):

* **Descargas soportadas:** únicamente capas **Thunderforest** (`--workers 1..4` para mayor velocidad; lee automáticamente `<SD>/maps/apikey.txt`, `--api-key` o `THUNDERFOREST_API_KEY`) y **OpenTopoMap** (`topo`, forzada a `1` hilo y pausa mínima de `0.5 s`, `1.0 s` por defecto). **No descarga `osm`.**

* **Auditoría y limpieza de `/maps/osm`:** detecta y elimina teselas `"403 Access blocked"`, archivos `.rgb565` truncados y temporales `.tmp`. Incluye `--probe` para inspeccionar cabeceras y `SHA-256` de una sola tesela sin escribir en disco.

```
# Auditar y limpiar teselas OSM 403, corruptas o .tmp ya guardadas en la MicroSD
python3 tools/fetch_tiles.py --sd /Volumes/TDECK --layer osm --scan-blocked
python3 tools/fetch_tiles.py --sd /Volumes/TDECK --layer osm --clean-blocked

# Descarga rápida multicapa Thunderforest (hasta 4 hilos)
python3 tools/fetch_tiles.py --sd /Volumes/TDECK --layer tf_atlas,tf_outdoors,tf_cycle \
  --grid FF46qn --radius 10 --zmin 10 --zmax 14 --workers 4

# Precarga OpenTopoMap (forzada a 1 hilo, pausa 1.0 s)
python3 tools/fetch_tiles.py --sd /Volumes/TDECK --layer topo \
  --grid FF46qn --radius 5 --zmin 10 --zmax 13


```

### Colores de Puntos en el Mapa

| Elemento | Relleno | Borde / detalle | Etiqueta | Significado | 
| ----- | ----- | ----- | ----- | ----- | 
| **Tu posición** | Rojo | Blanco + flecha azul celeste | — | Tu ubicación actual (GPS o manual) y rumbo. | 
| **Target activo** | Rojo | Rojo (tamaño mayor) | Texto blanco en fondo rojo | Estación fijada como destino (flecha roja superior; **siempre visible y tocable** aunque el filtro global esté activo). | 
| **Objeto APRS** | Magenta | Blanco *(amarillo si seleccionado)* | Negro en fondo blanco/amarillo | Objeto APRS (`;`). | 
| **Con mensajería** | Verde | Blanco *(amarillo si seleccionado)* | Negro en fondo blanco/amarillo | Estación que admite mensajes APRS (`=` / `@`). | 
| **Otras estaciones** | Azul | Blanco *(amarillo si seleccionado)* | Negro en fondo blanco/amarillo | Balizas estándar, WX sin mensajería, etc. | 
| **Selección activa** | Conserva el relleno | Amarillo (tamaño mayor) | Negro en fondo amarillo | Estación seleccionada (abre tarjeta inferior con `CHAT` o `SIN MSG` deshabilitado si `!canMessage`, `TARGET`, `CERRAR`). | 

* **Prioridad de color del punto:** `Target (rojo) → Objeto (magenta) → Mensajería (verde) → Otras (azul)`.

* **Origen `[RF]` / `[IS]` y tipo `WX`:** el color del pin no distingue `RF` vs `IS` ni `WX`; al tocar un punto, la tarjeta inferior muestra `[IS]` o `[RF]`, `/OBJ` si aplica, distancia, rumbo y el comentario decodificado.

## Características Principales

* **4 Modos Operativos** *(con selector de **SSID por Modo** en 2 opciones: `FIJO` o `POR MODO` personalizable `0..15` por modo, y capa de mapa automática opcional vía `autoByMode`)*:

  * `CAMINAR`: Compás magnético/GPS y balizas peatonales.

  * `BICICLETA`: Alternancia entre compás y velocímetro.

  * `CONDUCIR`: Velocímetro digital de alto contraste y rumbo cardinal.

  * `EST. FIJA`: Reloj UTC/Local, registro rápido de inicio de QSO y telemetría meteorológica local (`APRS Wx`, independiente del filtro global de estaciones).

* **Filtro Global de Estaciones (`TODAS`, `RF`, `IS`, `MSG`, `OBJ`, `WX`):**

  * Estado único compartido entre **Portada**, **Lista de Estaciones** y **Mapa Táctico** (tecla **`F`**, cápsula `F:...` o botón `FILTRO`).

  * Muestra aviso claro cuando un filtro devuelve `0` estaciones, mantiene el **`Target`** siempre visible y tocable en el mapa y no afecta la tarjeta **Clima APRS (`WX`)** en `EST. FIJA`.

* **Radio LoRa SX1262 Optimizada (`433.775 MHz`, `BW 125 kHz`, `SF12`, `CR 4/5`, `SW 0x12`):**

  * Activación de `RxBoostedGainMode`, switch de antena `DIO2`, límite de corriente `140 mA`, **CAD (`Listen-Before-Talk`)** para `SF12` (`4` intentos × `700–1200 ms`, *bypass* en SOS) y protección contra carreras Core 0/1 en `loopRadio()`.

  * Balizas TX con **DTI `=`** (anuncian soporte de mensajería), política contextual (**`SOS`/`MANUAL_FIXED`** emiten siempre; modos móviles exigen **`GPS_LIVE`**; **`EST. FIJA`** hace polling GPS `60 s` antes de degradar), gracia Wi-Fi de `25 s` en `AUTO_HYBRID`, rumbo/velocidad (`ccc/sss` con GPS en vivo y `>= 4 km/h`), **guard de vuelo** (omite `WIDE1-1`/`WIDE2-1` sobre `200 km/h` o `9000 m`), comentario completo cada `3` balizas RF, etiqueta `[MAN]`/`[LGPS]`/`[NO-FIX]` solo sin `GPS_LIVE` y `USB` o voltaje/`%`.

  * Decodificación de posiciones **sin compresión**, **comprimidas Base-91**, **Mic-E en RX** (`'`, `` ` ``, `0x1C`, `0x1D`, altitud `XXX}`, `[EMERG]` y estados cortos), **objetos** (`;`), estaciones **`WX`** y **tráfico de terceros (`DTI '}'`)** con filtro **anti-eco `TCPIP`** (protege `s_rfHeard` y omite `ACK` RF redundante cuando APRS-IS está activo). Silencia en `DebugLog` los DTIs válidos sin posición (`>`, `<`, `T`, `?`, `#`, `*`).

* **Comentarios Legibles en Estaciones, Mapa y Portada:**

  * **Estaciones WX (`_`):** parser secuencial estricto que convierte temperatura (incl. negativas, `C`), humedad (`%`, `h00 → 100%`), presión (`hPa`, 5 dígitos), viento (`V:..k`), ráfaga (`R:..k`), lluvia (`L1`/`L24`/`Ll`), nieve 24 h (`N:..cm`) y marcadores faltantes (`.` / `_`), incluso en tramas **Base-91** con prefijo `.../...`. Omite códigos de equipo pegados (`eMB50`, `X1d`) conservando comentarios humanos como `LoRa` o `iGate`.

  * **Móviles, fijas y limpieza:** convierte altitud `/A=`, Base-91 y Mic-E (`XXX}`) a metros, rumbo/velocidad (`ccc/sss` en nudos, Base-91 y Mic-E) a `km/h` + cardinal, `PHG`/`RNG` a formato compacto, pliega **caracteres latinos** (UTF-8 / ISO-8859-1 / Windows-1252 → ASCII 7 bits vía `foldLatinToAscii()`), elimina extensiones DAO (`!wXX!`/`!Wdd!`) y sustituye bloques de telemetría Base-91 (`|...|`) aislados por `[TLM]`.

  * **Debug Log intacto:** las tramas crudas originales se siguen registrando sin alterar en `DebugLog`.

* **GPS Multi-Revisión (`9600` / `38400 bps`) y Filtro GNSS:** Auto-detección con ventana extendida de **6 segundos** por velocidad y limpieza de búfer RX (compatible con T-Deck Plus de `9600` y `38400 bps`). Filtra fixes degradados exigiendo `location.isUpdated() && isValid()`, **`S >= 4`**, **`0.0 < HDOP <= 5.0`**, frescura (`<= 2000/3000 ms`), altitud `[-500, 50000] m`, confirmación en `3` épocas (`700–5000 ms`) y guard anti-salto cinemático (`> 1,0 km` a `> 350 km/h`, o `> 300 m` en `<= 10 s`) con re-anclaje en `3` épocas desde `lastGps*`. En `EST. FIJA + AUTO_PRIO` prioriza `GPS_LIVE > MANUAL > GPS_LAST`.

* **Mensajería APRS Estándar con Confirmación (`ACK`/`REJ`), Backoff Diferenciado y Soporte de Bots:** Tramas con doble dos puntos (`::DEST     :texto{seq`), validación estricta de `ACK`/`REJ` y `msgId`, **deduplicación entrante de `10 min` por `(peer, msgId, text)`** (omitiendo `ACK` RF redundante en ecos `TCPIP` si APRS-IS está activo), **backoff dinámico diferenciado** (`35/70/120 s` con gap `2 s` en APRS-IS puro; **`60/120/180 s` con gap `8 s`** en rutas RF/iGate), **cola anticolisión para ACKs por RF (`1,5 s`)**, avance de secuencia coprimo (`+17` en `MessageStore.cpp`), filtro `g/<activo>[/<base>][/<raíz>]` en APRS-IS y coincidencia por raíz/prefijos (incl. `WHO-IS-`), bandeja persistente en MicroSD (`/msgs/history.tsv` con escritura atómica `.tmp` + `rename` y guard `gotSnap`), acceso directo a bots (`CA2RXU-15`, `CA3EAP-12`, `SMSGTE`, `WXBOT`, `WHO-IS`, `ANSRVR`, `APSPOT` y prefijos `WXBOT-`, `SMSGTE-`, `ANSRVR-`, `WHO-IS-`, `APSPOT-`), presets rápidos (**`APRSThursday`** y **`APSPOT`** `! POTA REF 146.520 FM APTEST`), **cursor vertical navegable** con trackball (`75 ms`) o toque directo en la caja de texto (y en cabecera de destinatario), **borradores por chat (`8` slots LRU en RAM, marca `Borr:` en bandeja)**, **salto de línea por palabras (*word-wrap*)** en globos (`46` car./línea) e input (`50` car./línea), **tipografía dinámica** (`size 2` hasta `25` car. / `size 1` hasta `65` car., *en evaluación UX*), contador/bloqueo de `65 car.` sin fuga a atajos globales, plegado latino a ASCII limpio, aprendizaje dinámico de `canMessage` y bloqueo contextual **`SIN MSG`** para estaciones con `!canMessage`.

* **Roaming Wi-Fi y Escaneo Mejorado (Hotspot iPhone):**

  * Roaming *round-robin* real entre los 3 slots (`offset = 1..3`) con `WiFi.disconnect(false)` al cambiar de red, traza `WiFi try R<n> <ssid>` y compresión de spam sin red (`12 s` × `6` intentos, luego `25 s` y resumen cada `5 min`).

  * Pausa de Core 0 durante el escaneo (`wifiScanInProgress`), ventana de `300 ms/canal`, ordenación por **RSSI descendente** (muestra siempre las **6 redes más fuertes**) y log `WiFi scan: n=<x> (<y> unicas)`.

* **Estabilidad de Red y MicroSD Multi-Núcleo:** Acceso a `aprsClient` serializado entre Core 0 y Core 1 con `s_netMutex`, **watchdog de lectura APRS-IS (`90 s`)** para reconectar sockets mudos, reconexión automática al cambiar de indicativo/SSID, atención a `loopNetwork()` entre teselas de mapa, lectura byte a byte no bloqueante (`256 B`), guard de heap interno libre (`45 KB`) antes de TLS, cooldowns anti-tormenta HTTPS, escrituras atómicas `.tmp` en `MapManager`/`ConfigManager`/`MessageStore`, exportación bufferizada (`512 B`) en `ViewDebug` y guards `SD.exists()` antes de operaciones `SD.remove()`/`SD.open(..., FILE_READ)`.

* **Lectura de Batería Calibrada y Protección (Li-Po 1S):** Promedio recortado de **16 muestras** (descarta mínimo y máximo), filtro exponencial **EMA** (`13/20` + `7/20`), histéresis en detección de alimentación externa (`>= 4160 mV` al conectar, `>= 4120 mV` al mantener), curva Li-Po 1S por tramos (`3300 mV = 0%` a `4090 mV = 100%` bajo carga típica), protección en dos umbrales (**`3450 mV` Wi-Fi OFF / `3300 mV` *deep sleep***) y registro periódico `BAT <raw>mV(f:<ema>) <pct>% ext:<0|1>` en `DebugLog` (etiqueta `USB` en balizas cuando `ext:1`).

* **Debug Log Integrado, AutoLog SD y Captura RTC (`Menú → 6. Debug Log` o tecla `D`):**

  * Cápsula con versión **`v<FW_VERSION>`** en el splash de arranque y encabezado **`DEBUG LOG` + `v<FW_VERSION>`** en la consola.

  * Terminal en pantalla con log de arranque **`RST:<motivo> RAMi:<KB> PS:<KB>`** (alerta en `PANIC`, `WDT`, `TASK_WDT`, `INT_WDT` y `BROWNOUT`), códigos de inicialización SX1262 (`L:` / `B:`), último `RSSI`/`SNR` válido (y detalle de `dBm`/`SNR` en errores CRC `ERR -7`), contadores `RX`/`E`/`TX`/`IS`/`G`/`N`, filtros (`TODO`, `RF`, `IS`, `GPS`, `ERR`), pausa y espejo por USB-C Serial (`115200 bps`).

  * Exportación manual instantánea a **`/debug/dbg_XXXX.txt`** (`LOG -> SD` o tecla `S`), incluyendo `# FW=v<FW_VERSION>`.

  * **AutoLog y captura de crashes *(solo builds `-dev` / `-beta`)*:** volcado por lotes en Core 0 hacia **`/debug/auto_XXXX.log`** (rotación a `128 KB`, máx. `5` archivos, pausa sin USB si batería `<= 15%`) y ring-buffer circular de `3 KB` en `RTC_NOINIT_ATTR` con CRC32 que guarda sesiones previas en `/debug/crash_last.txt` (resets anómalos) o `/debug/prev_rst.txt` (`SW`).

* **Configuración Segura (Anti-cambios Accidentales):** En **Menú → `4. Configuracion`**, deslizar el trackball izquierda/derecha no altera valores mientras recorres la lista. Para modificar un texto, selector o ejecutar una acción, pulsa **`Click`**, **`Enter`** o **`EDITAR`**; los selectores se bloquean en cian oscuro (`< valor >`), se ajustan con `<`/`>`, trackball izquierda/derecha o teclas `-`/`+`, y se guardan una sola vez con **`OK`/`Click`/`Enter`**. `SET_CALLSIGN` restringe la entrada a `[A-Za-z0-9-]` en mayúsculas y `ConfigManager` sanea indicativos, comentarios, Grid y API key al cargar o sincronizar desde SD.

* **Despertar Instantáneo y Bloqueo Robustos:** El reposo y encendido de pantalla se controlan **exclusivamente por backlight PWM** (`ledcWrite` en `TFT_BL_PIN`), completamente **desacoplados de `_spiMutex`** para responder en `0 ms` incluso mientras Core 0 descarga teselas a la MicroSD. Incluye drenaje del FIFO I2C del teclado (`drainKeyboardQueue()`), guarda anti-rebote al apagar (`_sleepGuardUntilMs`, `300 ms`) y ventana de gracia post-wake (`_wakeGraceUntilMs`, `400 ms`), evitando que se cuele la tecla `'Z'`, toques sostenidos o acciones acumuladas en Mensajería sin afectar el bloqueo por pulsación larga del trackball (`1.5 s`).

* **Sincronización Bidireccional (`NVS ↔ /config/tdeck.json`):** Cualquier ajuste realizado en el T-Deck se respalda en la SD y puede editarse nuevamente desde la web. Al usar **`Sincronizar SD`** en Configuración también se recarga `/maps/layers.json`.

* **Compatibilidad Táctil GT911 Multi-Revisión:** Autodetección de dirección I2C (`0x5D` / `0x14`), reintento automático si el controlador tarda en responder, limpieza condicional del registro `0x814E` y escaneo diagnóstico I2C + `TOUCH_INT` (lectura pasiva) en el Debug Log.

## Controles Físicos y Atajos de Teclado

| Acción | Control / Tecla | Descripción | 
| ----- | ----- | ----- | 
| **Cambiar Transporte** | **Tocar cápsula superior** / **`W`** | Cicla `SOLO RF` → `HYB RF (MAP)` → `HIBRIDO` → `APRS-IS` (fuera del chat). | 
| **Filtro Global de Estaciones** | **`F`** / **Cápsula `F:...`** / **`FILTRO`** | Cicla `TODAS`, `RF`, `IS`, `MSG`, `OBJ`, `WX` en Portada, Lista y Mapa (en Lista también con TB Izq/Der). | 
| **Bloquear / Desbloquear** | **Clic Trackball (`1.5 s`)** | Bloquea pantalla táctil, teclado y trackball; muestra candado naranja arriba. | 
| **Debug Log** | **`D`** / **Menú → `6. Debug Log`** | Abre terminal de radio/IS/GPS/SYS (fuera del chat). | 
| **Capturar Pantalla** | **`P`** | Guarda captura `320×240` en `/screenshots/scr_XXXX.bmp` en la MicroSD. | 
| **Luz del Teclado** | **`Alt + B`** | Control nativo por hardware del coprocesador del teclado QWERTY. | 
| **Transmitir Baliza** | **`T`** | Envía inmediatamente una baliza de posición por los canales activos *(indica `(MANUAL)` o `(ULT.GPS)` si no hay `GPS_LIVE`)*. | 
| **Registrar Inicio QSO** | **`Q`** / **tocar reloj superior** *(solo portada `EST. FIJA`)* | Marca la hora UTC/Local de inicio de contacto en portada. | 
| **Cancelar Target** | **`X`** o tocar etiqueta `TGT` | Detiene el seguimiento activo hacia una estación objetivo. | 
| **Apagar Pantalla** | **`Z`** | Pone el panel TFT en reposo (backlight PWM `0`) manteniendo activas las radios *(fuera del chat; en Mensajería sal con `ESC` → `Z` o espera el timeout)*. | 
| **Despertar Pantalla** | **Clic Trackball** / toque / cualquier tecla | Enciende el backlight al instante desde reposo sin escribir ni accionar botones en la vista activa *(ideal dentro de Mensajería)*. | 
| **Navegación Rápida** | **`1`–`5`** / **`H` `L` `C` `M` `S`** | Cambia entre Portada, Estaciones, Chats, Mapa Táctico y Menú *(en chat, `1`–`5` solo con borrador vacío)*. | 
| **Controles en Chat** | **TB Izq/Der** / toque caja, **`TB Arr/Abj`**, **`Tab`** / cabecera, **`Enter`**, **`ESC`** | Mover cursor en mensaje o destinatario (también tocando directo en la caja de escritura), scroll del historial, editar destinatario *(`@` via `Sym+P` libre)*, enviar y volver guardando el borrador *(bloqueo seguro de atajos al llegar a `65` car.)*. | 
| **Controles en Mapa** | **`I`/`O`** o **`+`/`-`**, **`L`**, **`F`**, **`Espacio`/`0`** | Zoom in/out, ciclar capas habilitadas en `/maps/layers.json`, ciclar filtro global y recentrar en GPS. | 
| **Controles en Config.** | **`Click`/`EDITAR`**, **`<`/`>`** o **`-`/`+`**, **`OK`** | Desbloquea un selector o campo para editarlo sin cambios accidentales al navegar. | 
| **Controles en Debug Log** | **TB Arr/Abj**, **`F`/Izq-Der**, **`Espacio`**, **`C`**, **`S`**, **`ESC`/`D`** | Scroll, cambiar filtro, pausar/reanudar, limpiar, guardar log en SD y salir. | 

## Estructura del Repositorio

```
├── .github/workflows/
│   ├── pages.yml               # Despliegue del Estudio Web + firmware/latest.json en Pages
│   └── release.yml             # Guard de versión (defaults.h == tag) y publicación en Releases
├── docs/
│   └── ROADMAP.md              # Hoja de ruta pública (beta.6 -> beta.1 -> beta.2 -> beta.3 -> Modo Activador -> /refs/)
├── include/
│   ├── defaults.h              # Versión base (FW_VERSION), LoRa SF12 y paths RF por defecto
│   ├── pin_config.h            # Mapa de pines hardware LilyGO T-Deck Plus
│   ├── custom_characters.h     # Iconografía de símbolos APRS 16x14
│   └── types.h                 # Estructuras globales de estado, capas (MapLayer), estaciones y mensajes
├── scripts/
│   ├── set_version.py          # Resolución automática de FW_VERSION y ENABLE_AUTO_DEBUG_LOG
│   └── merge_bin.py            # Script post-build PlatformIO para generar imagen 0x0
├── CHANGELOG.md                # Historial de cambios por versión
├── src/
│   ├── main.cpp                # Inicialización, log RST, tareas FreeRTOS (Core 0/1) y filtro GNSS
│   ├── core/                   # ConfigManager, MessageStore (/msgs/history.tsv), AudioManager y DebugLog (AutoLog+RTC)
│   ├── maps/                   # MapManager (layers.json, escritura atómica RGB565 y filtro anti-403 OSM)
│   ├── radio/                  # TransportManager (SX1262 RadioLib, s_netMutex APRS-IS y parser WX/APRS)
│   └── ui/                     # Interfaz modular (UIManager caché 3x2, UIInput y 6 vistas incl. ViewDebug)
└── tools/
    ├── sd_preparer.html        # Estudio Web (Config + Capas + Mapas + Auditor 403 + Web Serial MD5)
    └── fetch_tiles.py          # CLI avanzada opcional (TF paralelo, topo 1 hilo y limpieza OSM 403/corruptas)


```

## Compilación desde el Código Fuente (Desarrolladores)

Si deseas compilar el firmware localmente con **PlatformIO**, elige entre un **release etiquetado** o la rama de **desarrollo activo (`main`)**:

```
git clone https://github.com/aguayoki/TDeck-APRS.git
cd TDeck-APRS

# Opción A: compilar la última pre-release publicada (recomendado para uso normal)
git checkout v0.2.0-beta.2

# Opción B: compilar el último estado de desarrollo en main
# git checkout main

pio run


```

El script pre-build `scripts/set_version.py` asigna automáticamente `FW_VERSION` y `ENABLE_AUTO_DEBUG_LOG`:

| Origen del código | `FW_VERSION` compilada | `AutoLog` SD + RTC | 
| ----- | ----- | ----- | 
| Tag exacto limpio (`git checkout v0.2.0-beta.2`) | `0.2.0-beta.2` | `ON` (`-beta`) | 
| Tag estable o RC limpio (`v0.2.0`, `v1.0.0-rc.1`) | `0.2.0` / `1.0.0-rc.1` | `OFF` *(excluido)* | 
| Commit limpio en `main` sin tag | `<core>-dev.YYYYMMDD.g<hash>` | `ON` (`-dev`) | 
| Árbol con cambios sin commitear | `<core>-dev.YYYYMMDD.g<hash>.d<HHMM>` | `ON` (`-dev`) | 
| ZIP/tarball sin `.git` | Valor de `include/defaults.h` | Según `-dev`/`-beta` | 

*(Los ZIP de **Releases** llevan `include/defaults.h` idéntico al tag —validado automáticamente por `.github/workflows/release.yml`—; si `main` avanza sin tag tras una pre-release, `set_version.py` identifica los builds como `<core>-dev.YYYYMMDD.g<hash>`. Para sobrescribir manualmente en pruebas locales, exporta `TDECK_FW_VERSION` o `TDECK_AUTO_DEBUG_LOG=0|1` antes de `pio run`.)*

Al finalizar, PlatformIO ejecutará automáticamente `scripts/merge_bin.py` y dejará el binario listo para flashear en `0x0` dentro de `.pio/build/<entorno>/CA3EAP-TDeck-merged.bin`.

## Roadmap

La hoja de ruta completa está disponible en [`docs/ROADMAP.md`](docs/ROADMAP.md). Los próximos hitos principales son:

* **`v0.2.0-beta.2` *(publicada)* → `v0.2.0-beta.3` *(en desarrollo en `main` como `0.2.0-dev`)*:** Cierra los últimos detalles de UX antes de `v0.2.0` estable: fecha/hora en globos del chat (`epochUtc` offline por GPS/NTP), cápsula GPS (`● 12 A/M/L`) con atajo `G` (`AUTO_PRIO ↔ MANUAL_FIXED`), selector de **ambigüedad GPS/APRS**, eliminación de `APTEST` en la plantilla `APSPOT`, auto-retorno `30 s` en menús estáticos, refinamiento visual TX/ACK, **localización al inglés** (firmware y Estudio Web) y **saneamiento de datos de ejemplo** (`defaults.h` y `sd_preparer.html`).

* **`v0.3.0` *(en rama dedicada `0.3.0-dev`)*:** **Modo Activador Agnóstico** en terreno (perfil temporal con programa, referencia opcional, `QRG`/modo, símbolo y bloqueo de SSID; constructor de baliza `CHECK-IN`/`QRT`; Mini-Log QSO en `/logs/` `.adi`/`.csv`; formulario guiado `APSPOT`) y **Portal Web explicativo + Estudio Web *stand-alone***.

* **`v0.4.0`:** **Catálogo offline opcional (`/refs/`)** de esquema genérico (`ref` opcional) para programas `*OTA` y cumbres locales (compatible con CSV propio, p. ej. **`VENTURAK`**) con búsqueda por cercanía y `Target` directo.

* **`v0.5.0+`:** Grabación y exportación de rutas **`.gpx`** (útiles para expediciones `VENTURAK`), gestión de logs en Estudio Web, modo **`iGate RX`** en `EST. FIJA` y cliente **Winlink (`WLNK-1`)**.

## Créditos y Agradecimientos

Un agradecimiento especial a nuestra comunidad de pruebas por ayudar a pulir el proyecto:

* **Alonso (`CA3AHT`)** – *Beta Tester*: Por sus valiosos reportes y pruebas en terreno que permitieron identificar y resolver los problemas relacionados con el carácter **`@`** (`Sym+P`) en mensajería, la lectura y calibración de **batería** al desconectar USB-C, el indicador visual de **TX/ACK** en la barra de estado, la configuración independiente del **SSID por modo** (`0..15`) y el diagnóstico de estabilidad Wi-Fi y reinicios.