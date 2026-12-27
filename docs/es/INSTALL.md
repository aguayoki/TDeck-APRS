# Instalación y Puesta en Marcha — TDeck-APRS

[← Volver al `README.es.md`](../../README.es.md) · [English](../en/INSTALL.md)

## Requisitos

* **LilyGO T-Deck Plus** (`433 MHz` / `70 cm` UHF, flash `16 MB` con tabla estándar dual-OTA `default_16MB.csv`) y cable **USB-C de datos**.
* **Navegador compatible:** Google Chrome, Brave o Microsoft Edge *(Web Serial API y acceso directo a carpetas MicroSD)*.
* **Tarjeta MicroSD** formateada en **FAT32** *(opcional; sin SD, los ajustes se guardan en la memoria interna del equipo y los chats quedan solo en `RAM` durante la sesión)*.

---

## Paso 1: Flashear el Firmware por USB-C

1. Abre el **Estudio Web de 4 vistas** en [**https://aguayoki.github.io/TDeck-APRS/**](https://aguayoki.github.io/TDeck-APRS/) y entra en **`4. USB Flash`** *(inicia en **EN**; conmuta **EN | es** arriba a la derecha)*.
2. Deja seleccionado **"Ultima version publicada (GitHub Pages)"** (`aguayoki/TDeck-APRS`) y **`0x0 (Imagen Merged completa)`** *(servido desde GitHub Pages vía `firmware/latest.json` sin bloqueos CORS)*.
   * Los `.bin` locales autodetectan imágenes *merged* (`0xE9` / `0xE9`) y validan su **MD5** tras la escritura (`esptool-js@0.4.5`).
   * Opciones de seguridad: **Borrado total** *(elimina ajustes guardados en el equipo)* y **Usar compresion** *(mantener OFF en USB-C si falla)*, dejando `flashSize`, `flashMode` y `flashFreq` en `keep`.
3. Conecta el T-Deck por USB-C y pulsa **`Conectar USB-C y Flashear`**.
4. Selecciona el puerto serie del ESP32-S3 (`USB JTAG/serial debug unit`) y espera el reinicio.

> **Recuperación:** si no entra solo en modo *flash*, apaga el T-Deck, mantén pulsado el clic central del **Trackball** mientras lo enciendes y reintenta. Si la pantalla queda apagada al terminar, cicla el interruptor físico `ON/OFF`.
>
> **Botón lateral `RESET`:** está cableado directamente al pin `EN` (`CHIP_PU`) del ESP32-S3 y **no puede remapearse por software**. Para evitar reinicios accidentales en terreno, rebaja/retira el capuchón plástico o usa una carcasa con orificio empotrado.

---

## Paso 2: Configurar el Equipo y Preparar Mapas Offline

Usa **`1. Asistente`** *(5 pasos integrados: Bienvenida → Firmware → Tarjeta SD → Radio y Baliza → Ubicación y Fin)* o ve directo a **`2. Configuracion`** *(7 secciones con índice lateral fijo y tooltips `?` al pasar el cursor o enfocar)*:

1. **Con MicroSD:** inserta tu tarjeta FAT32 en el computador, pulsa **`Abrir carpeta SD`** en la barra superior y otorga lectura/escritura.
2. En **`1. Asistente`** o **`2. Configuracion`**:
   * **Indicativo / SSID Base:** `N0CALL-7` viene sin configurar y bloquea TX hasta ingresar tu indicativo; el Passcode APRS-IS se calcula solo.
   * **Región LoRa `70 cm` (ITU) y Frecuencia:** elige `ITU R1`, `ITU R2`, `ITU R3` o `Custom (420–450 MHz)` *(aviso fuera de `430–440 MHz`)*. **Potencia TX ham:** `10 dBm` (`Eco`) hasta `22 dBm`.
   * **Idioma equipo y estudio:** **`EN` (`1`, por defecto)** o `ES` (`0`), independiente de la región RF *(también en la fila `0` de Configuración en el equipo)*.
   * **Campos de Baliza y Texto RF cada:** activa/desactiva Rumbo/Vel., Altitud, etiqueta `[MAN]/[LGPS]` y Batería/USB (`beaconFieldsMask`), y elige cada cuántas balizas RF sale el comentario completo (`Todas (1)`, `Cada 2` o `Cada 3`). El largo máximo se ajusta dinámicamente entre `42` y `67` caracteres, con vista previa neutra `0000.00N/00000.00E` si no has fijado base.
   * **Ubicación Base:** inicia sin fijar (`0.0, 0.0`); ingresa tu **Grid Maidenhead** (`4` o `6` car.), usa **`Limpiar Grid`** para quitarla o haz doble clic en el mapa de **`3. Mapas SD`**.
   * **Ambigüedad APRS:** `Exacta (0)`, `~185 m (1)`, `~1.8 km (2)` o `~18.5 km (3)` *(`SOS` siempre envía posición exacta)*.
   * **Huso Horario (`UTC -12..+14`)**, **Velocidad GPS** (`Auto 9600/38400`), **Wi-Fi** (hasta 3 perfiles) y **API Key gratuita de Thunderforest** *(recomendada)*.
3. En **`3. Mapas SD`**, elige capas activas (`/maps/layers.json`) y cambio opcional automático por modo operativo.
4. Pulsa **`Guardar Config en SD`** o **`Config + Pack Mapa 5km`** para escribir `/config/tdeck.json`, `/maps/layers.json` (y `/maps/apikey.txt`) y bajar teselas iniciales `RGB565`. **`/maps/osm` solo se descarga automáticamente desde el T-Deck por Wi-Fi.**
5. Inserta la MicroSD en el T-Deck y enciéndelo: importará `/config/tdeck.json` a la memoria interna del equipo y cargará `/maps/layers.json`.

*(Sin vincular SD, pulsa **`Descargar tdeck.json`** para copiarlo luego a `/config/tdeck.json`, o configura todo desde el T-Deck en **Menú → Configuración**.)*

---

## Compilación Local (Desarrolladores)

```bash
git clone https://github.com/aguayoki/TDeck-APRS.git
cd TDeck-APRS
git checkout v0.2.0-beta.4   # o 'main' para desarrollo activo (0.2.0-dev.*)
pio run
pio run --target upload && pio device monitor -b 115200
```

| Origen del código | `FW_VERSION` compilada | `AutoLog` SD + RTC |
| :--- | :--- | :---: |
| Tag exacto limpio (`v0.2.0-beta.3` / `beta.4`) | `0.2.0-beta.3` / `0.2.0-beta.4` | `ON` (`-beta`) |
| Tag estable o RC limpio (`v0.2.0`, `v1.0.0-rc.1`) | `0.2.0` / `1.0.0-rc.1` | `OFF` *(excluido)* |
| Commit limpio en `main` | `<core>-dev.YYYYMMDD.g<hash>` | `ON` (`-dev`) |
| Árbol con cambios locales | `<core>-dev.YYYYMMDD.g<hash>.d<HHMM>` | `ON` (`-dev`) |
| ZIP/tarball sin `.git` | Valor literal de `include/defaults.h` | Según `-dev` / `-beta` |

* Sobrescribe en local con `TDECK_FW_VERSION` o `TDECK_AUTO_DEBUG_LOG=0|1` antes de `pio run`.
* Imagen *merged* (`scripts/merge_bin.py`): `.pio/build/<entorno>/CA3EAP-TDeck-merged.bin` (`0x0`).
* **Tabla de particiones (`platformio.ini`):** `default_16MB.csv` (dual-OTA lista para `/firmware/update.bin` en `v0.3.0` y OTA Wi-Fi en `v0.4.0`).
