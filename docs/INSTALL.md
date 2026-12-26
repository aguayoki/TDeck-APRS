# Instalación y Puesta en Marcha — TDeck-APRS

[← Volver al `README.md`](../README.md)

## Requisitos

* **LilyGO T-Deck Plus** (versión UHF `433 MHz` / `70 cm`, flash `16 MB` con tabla estándar dual-OTA `default_16MB.csv`) y cable **USB-C de datos**.
* **Navegador compatible:** Google Chrome, Brave o Microsoft Edge *(requeridos para Web Serial API y acceso directo a carpetas en la MicroSD)*.
* **Tarjeta MicroSD** formateada en **FAT32** *(opcional; el equipo también opera sin SD guardando ajustes en NVS)*.

---

## Paso 1: Flashear el Firmware por USB-C

1. Abre el **Estudio Web** en [**https://aguayoki.github.io/TDeck-APRS/**](https://aguayoki.github.io/TDeck-APRS/) y entra en la pestaña **3. USB Flash** *(selector de idioma **`ES | EN`** en la esquina superior derecha)*.
2. Deja seleccionado **"Descargar último Release desde GitHub"** (`aguayoki/TDeck-APRS`) y la dirección **`0x0 (Imagen Merged Completa)`** *(el binario se sirve directamente desde GitHub Pages vía `firmware/latest.json` para evitar bloqueos CORS del navegador)*.
   * Si subes un `.bin` local, el flasheador autodetecta por cabecera (`0xE9` / `0xE9`) si es una imagen *merged* completa y valida su **MD5** tras la escritura.
   * Opciones de seguridad disponibles: **Borrar flash completa (`eraseAll`)** y **Compresión zlib** *(desactivada por defecto en ESP32-S3 USB-C)*, con `flashSize`, `flashMode` y `flashFreq` fijados en `keep`.
3. Conecta el T-Deck por USB-C y pulsa **Conectar USB-C y Flashear Firmware**.
4. Selecciona el puerto serie del ESP32-S3 (`USB JTAG/serial debug unit`) y espera a que finalice la escritura y el reinicio.

> **Recuperación / modo programación:** si el puerto no entra automáticamente en modo *flash*, apaga el T-Deck, mantén presionado el botón central del **Trackball** mientras lo enciendes, y vuelve a pulsar flashear. Si al terminar la pantalla sigue apagada, apaga y vuelve a encender el interruptor físico.
>
> **Sobre el botón lateral `RESET`:** en carcasas que exponen este pulsador físico, está cableado directamente al pin `EN` (`CHIP_PU`) del ESP32-S3 y **no puede remapearse por software**. Para evitar reinicios involuntarios en terreno, considera rebajar/retirar el capuchón plástico o usar una carcasa con orificio empotrado; siempre puedes reiniciar ciclando el interruptor `ON/OFF`.

---

## Paso 2: Configurar el Equipo y Preparar Mapas Offline en la MicroSD

1. Inserta la tarjeta MicroSD (FAT32) en tu computador.
2. En [**https://aguayoki.github.io/TDeck-APRS/**](https://aguayoki.github.io/TDeck-APRS/), pulsa **Seleccionar Carpeta Raiz MicroSD** y otorga permisos de lectura/escritura.
3. En la pestaña **1. Equipo**, completa:
   * **Indicativo / SSID Base** *(ej. `N0CALL-7` viene sin configurar y bloquea TX hasta ingresar tu indicativo; el Passcode APRS-IS se calcula automáticamente)*.
   * **Región LoRa `70 cm` (ITU) y Frecuencia:** elige `ITU R1`, `ITU R2`, `ITU R3` o `Custom (420–450 MHz)` *(aviso automático fuera de `430–440 MHz` por plan de bandas y ROE)*. **Potencia TX ham:** `10 dBm` (`Eco`) por defecto hasta `22 dBm` (según `SX1262` y licencia vigente).
   * **Idioma (`uiLang`):** `ES` o `EN` independiente de la región RF *(traducción completa del firmware pendiente para `v0.2.0` estable)*.
   * **Ubicación Base:** por defecto inicia neutra (`0.0, 0.0`, sin fijar); ingresa tu **Grid Maidenhead** (`4` o `6` caracteres) o haz doble clic sobre el mapa interactivo.
   * **Ambigüedad APRS:** `Exacta (0)`, `~185 m (1)`, `~1.8 km (2)` o `~18.5 km (3)` *(en `SOS` siempre envía posición exacta)*.
   * **Huso Horario (`UTC -12..+14`)**, **Baudrate GPS** (`Auto 9600/38400`), **Redes Wi-Fi** (hasta 3 perfiles) y **API Key gratuita de Thunderforest** *(recomendada como motor principal para mapas offline)*.
4. En la pestaña **2. Mapas SD**, elige qué capas estarán activas en el ciclo del T-Deck (`/maps/layers.json`, con autoguardado) y, si lo deseas, activa el **cambio automático según modo operativo**.
5. Pulsa **Onboarding Rapido: Config + Pack Mapa 5km (Z10-Z13)** para guardar `/config/tdeck.json`, `/maps/layers.json` (y `/maps/apikey.txt`) y bajar el pack inicial en `RGB565`. **`/maps/osm` solo se descarga automáticamente desde el T-Deck por Wi-Fi.**
6. Inserta la MicroSD en el T-Deck y enciéndelo: importará `/config/tdeck.json` a NVS y cargará `/maps/layers.json`.

*(Sin MicroSD, puedes configurar todo directamente desde **Menú → Configuración**).*

---

## Compilación Local (Desarrolladores)

```bash
git clone https://github.com/aguayoki/TDeck-APRS.git
cd TDeck-APRS
git checkout v0.2.0-beta.3   # o 'main' para desarrollo activo (0.2.0-dev.*)
pio run
pio run --target upload && pio device monitor -b 115200
```

| Origen del código | `FW_VERSION` compilada | `AutoLog` SD + RTC |
| :--- | :--- | :---: |
| Tag exacto limpio (`v0.2.0-beta.2` / `beta.3`) | `0.2.0-beta.2` / `0.2.0-beta.3` | `ON` (`-beta`) |
| Tag estable o RC limpio (`v0.2.0`, `v1.0.0-rc.1`) | `0.2.0` / `1.0.0-rc.1` | `OFF` *(excluido)* |
| Commit limpio en `main` sin tag | `<core>-dev.YYYYMMDD.g<hash>` | `ON` (`-dev`) |
| Árbol con cambios sin commitear | `<core>-dev.YYYYMMDD.g<hash>.d<HHMM>` | `ON` (`-dev`) |
| ZIP/tarball sin `.git` | Valor literal de `include/defaults.h` | Según `-dev` / `-beta` |

* Para sobrescribir en pruebas locales, exporta `TDECK_FW_VERSION` o `TDECK_AUTO_DEBUG_LOG=0|1` antes de `pio run`.
* Post-build automático (`scripts/merge_bin.py`): `.pio/build/<entorno>/CA3EAP-TDeck-merged.bin` (dirección `0x0`).
* **Tabla de particiones (`platformio.ini`):** `default_16MB.csv` ya incluye dos particiones de aplicación dual-OTA, dejando listo el equipo para el futuro actualizador `/firmware/update.bin` (`v0.3.0`) y OTA Wi-Fi (`v0.4.0`).
