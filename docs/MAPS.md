# Mapa Táctico Offline y Capas — TDeck-APRS

[← Volver al `README.md`](../README.md)

Renderizado acelerado desde PSRAM (`320×240`) con **caché `3×2`** (`6` slots en PSRAM; cubre los `320×180 px` útiles sin franjas laterales en cualquier desplazamiento) y un vocabulario controlado de **7 capas PNG `256×256`**, convertidas a formato nativo **`RGB565`** (`131072 B` por tesela) en carpetas separadas dentro de la MicroSD:

| ID (`layers.json`) | HUD | Carpeta SD | Proveedor | API Key | Precarga offline recomendada |
| :--- | :--- | :--- | :--- | :---: | :--- |
| `osm` | `OSM` | `/maps/osm` | OpenStreetMap clásico | No | **Solo descarga automática desde el T-Deck por Wi-Fi** |
| `topo` | `TOPO` | `/maps/topo` | OpenTopoMap | No | T-Deck, Estudio Web o CLI (`1` hilo, pausa `>= 0.5 s`) |
| `tf_outdoors` | `OUTD` | `/maps/tf_outdoors` | Thunderforest Outdoors | Sí | **Recomendada** (senderos / curvas, ideal Caminar) |
| `tf_atlas` | `ATLS` | `/maps/tf_atlas` | Thunderforest Atlas | Sí | **Recomendada** (urbano / calles, alternativa a OSM) |
| `tf_cycle` | `CYCL` | `/maps/tf_cycle` | Thunderforest OpenCycleMap | Sí | **Recomendada** (ciclovías / rutas, ideal Bicicleta) |
| `tf_transport` | `TRNS` | `/maps/tf_transport` | Thunderforest Transport | Sí | **Recomendada** (vial / transporte, ideal Conducir) |
| `tf_landscape` | `LAND` | `/maps/tf_landscape` | Thunderforest Landscape | Sí | **Recomendada** (relieve limpio) |

> **Recomendación para mapas en MicroSD:** usa **Thunderforest** como motor principal (API Key gratuita de `thunderforest.com`, guardada en `/config/tdeck.json` y `/maps/apikey.txt`). Permite descargas rápidas y consistentes desde el Estudio Web o el script CLI, y estilos especializados por modo operativo (`autoByMode` en `/maps/layers.json`).
>
> **Sobre OpenStreetMap clásico (`/maps/osm`):** por la política de uso de los servidores voluntarios de `tile.openstreetmap.org`, las descargas offline desde navegador y scripts externos están bloqueadas y devuelven la imagen `"403 Access blocked"` incluso con código HTTP `200`. Por eso, `/maps/osm` **solo se descarga automáticamente desde el T-Deck por Wi-Fi** (con verificación de cabecera `X-Blocked`, detección visual anti-403 sobre `RGB565` y enfriamiento de `10 min` en `MapManager.cpp`).

*(Si no existe `/maps/layers.json`, el firmware usa por defecto `osm`, `topo` y `tf_outdoors` para mantener compatibilidad con instalaciones previas).*

---

## Estudio Web (`tools/sd_preparer.html`)

Abre `tools/sd_preparer.html` en **Google Chrome, Brave o Edge** *(archivo autocontenido, usable online en GitHub Pages o en local)* para:

* Configurar `/config/tdeck.json` (incluyendo `HYB RF (MAP)`) y gestionar las capas activas del T-Deck en `/maps/layers.json` (con autoguardado al marcar casillas, estado de sincronización y asignación opcional por modo operativo).
* Flashear por USB-C con verificación **MD5** integrada sin dependencias externas, autodetección de imágenes *merged* (`0xE9` / `0xE9`), rechazo de binarios inválidos y controles para `eraseAll` y compresión zlib.
* Precargar en lote teselas faltantes de **Thunderforest** y **OpenTopoMap** (`Bajar Capa Actual` / `Bajar Faltantes de Todas las Capas Activas`), con corte automático ante `HTTP 403`, `429`, `X-Blocked` o 5 errores consecutivos.
* Visualizar y vaciar carpetas *legacy* (`/maps/custom`) si existen de versiones anteriores.
* Omitir descargas web hacia `/maps/osm` (con casilla opcional de **vista previa referencial** para evitar carteles `403` al navegar desde `file://`).
* Ejecutar **`Auditar 403/Corruptas`** desde el inventario MicroSD para detectar y eliminar avisos `"403 Access blocked"` en `/maps/osm`, archivos `.rgb565` truncados (`!= 131072 B`) y temporales `.tmp` huérfanos.

---

## Utilidad CLI Avanzada (`tools/fetch_tiles.py`)

Herramienta opcional de línea de comandos para descargas rápidas o automatizadas por Grid Maidenhead/coordenadas (requiere `pip install pillow`):

* **Descargas soportadas:** únicamente capas **Thunderforest** (`--workers 1..4`; lee automáticamente `<SD>/maps/apikey.txt`, `--api-key` o `THUNDERFOREST_API_KEY`) y **OpenTopoMap** (`topo`, forzada a `1` hilo y pausa mínima `0.5 s`, `1.0 s` por defecto). **No descarga `osm`.**
* **Auditoría y limpieza de `/maps/osm`:** detecta y elimina teselas `"403 Access blocked"`, archivos `.rgb565` truncados y temporales `.tmp`. Incluye `--probe` para inspeccionar cabeceras y `SHA-256` de una sola tesela sin escribir en disco.

```bash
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

---

## Colores de Puntos en el Mapa

| Elemento | Relleno | Borde / detalle | Etiqueta | Significado |
| :--- | :--- | :--- | :--- | :--- |
| **Tu posición** | Rojo | Blanco + flecha azul celeste | — | Tu ubicación actual (GPS o manual) y rumbo. |
| **Target activo** | Rojo | Rojo (tamaño mayor) | Texto blanco en fondo rojo | Estación fijada como destino (flecha roja superior; **siempre visible y tocable** aunque el filtro global esté activo). |
| **Objeto APRS** | Magenta | Blanco *(amarillo si seleccionado)* | Negro en fondo blanco/amarillo | Objeto APRS (`;`). |
| **Con mensajería** | Verde | Blanco *(amarillo si seleccionado)* | Negro en fondo blanco/amarillo | Estación que admite mensajes APRS (`=` / `@`). |
| **Otras estaciones** | Azul | Blanco *(amarillo si seleccionado)* | Negro en fondo blanco/amarillo | Balizas estándar, WX sin mensajería, etc. |
| **Selección activa** | Conserva el relleno | Amarillo (tamaño mayor) | Negro en fondo amarillo | Estación seleccionada (abre tarjeta inferior con `CHAT` o `SIN MSG` deshabilitado si `!canMessage`, `TARGET`, `CERRAR`). |

* **Prioridad de color:** `Target (rojo) → Objeto (magenta) → Mensajería (verde) → Otras (azul)`.
* **Origen `[RF]` / `[IS]` y tipo `WX`:** el color del pin no distingue `RF` vs `IS` ni `WX`; al tocar un punto, la tarjeta inferior muestra `[IS]` o `[RF]`, `/OBJ` si aplica, distancia, rumbo y el comentario decodificado.

## Atribución Cartográfica

* OpenStreetMap: `© OpenStreetMap contributors`
* OpenTopoMap: `Kartendaten: © OpenStreetMap contributors, SRTM | Kartendarstellung: © OpenTopoMap`
* Thunderforest: `Maps © Thunderforest, Data © OpenStreetMap contributors`
