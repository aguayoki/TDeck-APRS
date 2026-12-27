# Mapa Táctico Offline y Capas — TDeck-APRS

[← Volver al `README.es.md`](../../README.es.md) · [English](../en/MAPS.md)

Renderizado acelerado desde PSRAM (`320×240`) con **caché `3×2`** (`6` slots en PSRAM) y **7 capas PNG `256×256`** convertidas a **`RGB565`** (`131072 B` por tesela) en carpetas separadas de la MicroSD:

| ID (`layers.json`) | HUD | Carpeta SD | Proveedor | API Key | Precarga offline recomendada |
| :--- | :--- | :--- | :--- | :---: | :--- |
| `osm` | `OSM` | `/maps/osm` | OpenStreetMap clásico | No | **Solo descarga automática desde el T-Deck por Wi-Fi** |
| `topo` | `TOPO` | `/maps/topo` | OpenTopoMap | No | T-Deck, Estudio Web o CLI (`1` hilo, pausa `>= 0.5 s`) |
| `tf_outdoors` | `OUTD` | `/maps/tf_outdoors` | Thunderforest Outdoors | Sí | **Recomendada** (senderos, Caminar) |
| `tf_atlas` | `ATLS` | `/maps/tf_atlas` | Thunderforest Atlas | Sí | **Recomendada** (urbano, alternativa OSM) |
| `tf_cycle` | `CYCL` | `/maps/tf_cycle` | Thunderforest OpenCycleMap | Sí | **Recomendada** (ciclovías, Bicicleta) |
| `tf_transport` | `TRNS` | `/maps/tf_transport` | Thunderforest Transport | Sí | **Recomendada** (vial, Conducir) |
| `tf_landscape` | `LAND` | `/maps/tf_landscape` | Thunderforest Landscape | Sí | **Recomendada** (relieve limpio) |

> **Recomendación:** usa **Thunderforest** como motor principal (API Key gratuita de `thunderforest.com`, guardada en `/config/tdeck.json` y `/maps/apikey.txt`) para descargas rápidas y estilos por modo (`autoByMode`).
>
> **OpenStreetMap (`/maps/osm`):** por la política de uso de `tile.openstreetmap.org`, las descargas masivas desde navegador/scripts devuelven `"403 Access blocked"` incluso con HTTP `200`. Por eso `/maps/osm` **solo se descarga automáticamente desde el T-Deck por Wi-Fi** (`X-Blocked`, filtro visual `RGB565`, cooldown `10 min` y `User-Agent: TDeck-APRS/2.0 (Amateur Radio APRS Tracker; github.com/aguayoki/TDeck-APRS)`).

*(Sin `/maps/layers.json`, usa `osm`, `topo` y `tf_outdoors`. Sin MicroSD, el visor muestra **`Mapa requiere SD (FAT32)`** y omite descargas. También omite precarga automática en `0,0`.)*

---

## Estudio Web de 4 Vistas (`tools/sd_preparer.html`)

Abre en **Google Chrome, Brave o Edge** *(interfaz 100% bilingüe **EN/ES**, inicia en **EN**; conmutable con **EN | es** arriba a la derecha)*:

* **`1. Asistente`:** asistente integrado de 5 pasos *(sin modal emergente)* que explica uso sin SD vs. MicroSD FAT32, enlaza al flasheo USB-C, vista previa de radio y baliza, Grid Maidenhead opcional limpiable y guardado directo o **`Descargar tdeck.json`**.
* **`2. Configuracion`:** formulario en 2 columnas con índice lateral fijo (`7` secciones), tooltips `?` en ajustes técnicos, vista previa neutra `0000.00N/00000.00E` si no hay base fijada, preview triple en vivo (**RF Comp.**, **RF Corta**, **APRS-IS**, **Pantalla otro T-Deck**, bytes y aire `SF12`) y barra inferior fija (`Descargar tdeck.json`, `Guardar Config en SD`, `Config + Pack Mapa 5km`). Usa claves neutras en el navegador (`tdeck_aprs_cfg`, `tdeck_aprs_layers`, `tdeck_aprs_lang`, con migración automática desde `3eap_tdeck_*`).
* **`3. Mapas SD`** *(única vista dividida con Leaflet, reajuste automático `map.invalidateSize()`)*: gestión de `/maps/layers.json` (autoguardado y capas por modo), selector base con doble clic, visor de teselas `RGB565`, descarga en lote para **Thunderforest** y **OpenTopoMap** *(corte automático ante `403`, `429`, `X-Blocked` o 5 errores)* y botón **`Auditar 403/Corruptas`**.
* **`4. USB Flash`:** flasheador independiente Web Serial + `esptool-js@0.4.5` con verificación **MD5**, autodetección *merged* (`0xE9` / `0xE9`), borrado total y control de compresión.
* **Registro inferior colapsable:** permanece oculto durante el uso normal y se abre automáticamente al flashear, bajar mapas o auditar la SD.

---

## Utilidad CLI Avanzada (`tools/fetch_tiles.py`)

Requiere `pip install pillow`. Soporta descargas de **Thunderforest** (`--workers 1..4`) y **OpenTopoMap** (`1` hilo, pausa `1.0 s`) — nunca `osm`:

```bash
# Auditar y limpiar teselas OSM 403, corruptas o .tmp en MicroSD
python3 tools/fetch_tiles.py --sd /Volumes/TDECK --layer osm --scan-blocked
python3 tools/fetch_tiles.py --sd /Volumes/TDECK --layer osm --clean-blocked

# Descarga multicapa Thunderforest (reemplaza JJ00aa por tu Grid Maidenhead)
python3 tools/fetch_tiles.py --sd /Volumes/TDECK --layer tf_atlas,tf_outdoors,tf_cycle \
  --grid JJ00aa --radius 10 --zmin 10 --zmax 14 --workers 4

# Precarga OpenTopoMap (1 hilo, pausa 1.0 s)
python3 tools/fetch_tiles.py --sd /Volumes/TDECK --layer topo \
  --grid JJ00aa --radius 5 --zmin 10 --zmax 13
```

---

## Colores de Puntos y Tarjeta de Detalle

| Elemento | Relleno | Borde / detalle | Etiqueta | Significado |
| :--- | :--- | :--- | :--- | :--- |
| **Tu posición** | Rojo | Blanco + flecha celeste | — | Ubicación GPS/manual y rumbo. |
| **Target activo** | Rojo | Rojo (mayor) | Blanco sobre rojo | Destino fijado *(siempre visible aunque haya filtro)*. |
| **Objeto APRS** | Magenta | Blanco *(amarillo si sel.)* | Negro sobre blanco/amarillo | Objeto APRS (`;`). |
| **Con mensajería** | Verde | Blanco *(amarillo si sel.)* | Negro sobre blanco/amarillo | Admite mensajes (`=` / `@`). |
| **Otras** | Azul | Blanco *(amarillo si sel.)* | Negro sobre blanco/amarillo | Balizas estándar, WX sin msg, etc. |
| **Selección activa** | Conserva relleno | Amarillo (mayor) | Negro sobre amarillo | Tarjeta inferior con `CHAT`/`SIN MSG`, `TARGET`, `CERRAR` y hasta **`2` líneas de comentario** (`48 + 48`, sin cortar `V`/`USB`/`[MAN]`). |

## Atribución Cartográfica

* OpenStreetMap: `© OpenStreetMap contributors`
* OpenTopoMap: `© OpenStreetMap contributors, SRTM | © OpenTopoMap`
* Thunderforest: `Maps © Thunderforest, Data © OpenStreetMap contributors`
