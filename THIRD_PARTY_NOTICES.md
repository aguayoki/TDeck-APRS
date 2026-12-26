# Avisos de Terceros y Atribuciones — TDeck-APRS

El código propio de **TDeck-APRS** se distribuye bajo **GNU General Public License v3.0 or later (`GPL-3.0-or-later`)** — ver [`LICENSE`](LICENSE).

## Librerías de Firmware (`.pio/libdeps/`)

| Librería | Licencia detectada / conocida | Notas |
| :--- | :--- | :--- |
| **`RadioLib`** | `MIT` | Control del transceptor LoRa `SX1262`. |
| **`TFT_eSPI`** | `MIT` *(verificar aviso `LICENSE`/`FreeBSD` en la versión instalada)* | Renderizado TFT/sprites. |
| **`PNGdec`** | `Apache-2.0` | Decodificación de teselas PNG `256×256` a `RGB565` (compatible con `GPL-3.0-or-later`). |
| **`TinyGPSPlus` / `TinyGPS`** | *Sin archivo `LICENSE` en `.pio/libdeps`* | Revisar cabecera/repositorio oficial de la versión instalada antes de redistribuir binarios *(históricamente publicada bajo `LGPL-2.1`, compatible con `GPL-3.0-or-later`)*. |
| **Arduino-ESP32 / ESP-IDF** | `LGPL-2.1` / `Apache-2.0` | Plataforma base ESP32-S3 (compatibles con `GPL-3.0-or-later`). |

> *Nota de compatibilidad:* `GPL-3.0-or-later` es compatible con `MIT`, `BSD`, `LGPL-2.1` y `Apache-2.0` (a diferencia de `GPL-2.0-only`, que no es compatible con `Apache-2.0`).

## Proyectos de Referencia e Inspiración

* **`LoRa_APRS_Tracker` / `LoRa_APRS_iGate` (Ricardo Guzmán, `CE2RXU`)** (`GPL-3.0`): referencia conceptual y aprendizajes de interoperabilidad LoRa APRS (CAD en `SF12`, rumbo/velocidad, guard de vuelo, Mic-E, mensajería y compatibilidad con iGates). Adoptar **`GPL-3.0-or-later`** asegura cumplimiento pleno en caso de existir fragmentos o patrones derivados.

## Datos Cartográficos y Servicios

Los datos de mapas descargados por el usuario **no** están cubiertos por la licencia `GPL-3.0-or-later`:

* **OpenStreetMap:** `© OpenStreetMap contributors` (sujeto a política de uso de `tile.openstreetmap.org`).
* **OpenTopoMap:** `© OpenStreetMap contributors, SRTM | © OpenTopoMap`.
* **Thunderforest:** `Maps © Thunderforest, Data © OpenStreetMap contributors` (requiere API Key personal).

## Herramientas Web (`tools/sd_preparer.html`)

Si `tools/sd_preparer.html` carga librerías externas (p. ej. `esptool-js` vía CDN o empaquetadas), conserva sus respectivos avisos de licencia (`Apache-2.0` / `MIT`).
