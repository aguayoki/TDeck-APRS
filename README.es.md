# TDeck-APRS — Firmware APRS Híbrido (LoRa UHF + APRS-IS)

[English](README.md) | **Español**

Firmware modular **Zero-Config** para **LilyGO T-Deck Plus** (ESP32-S3, SX1262 LoRa UHF `70 cm` / `433 MHz`, GPS, pantalla táctil, trackball y teclado QWERTY), acompañado de un **Estudio Web de 4 vistas** para asistente inicial, configuración, mapas offline (`/maps/layers.json`) y flasheo por USB-C.

* **Última pre-release publicada:** `v0.2.0-beta.4` *(anteriores: `v0.2.0-beta.3`, `v0.2.0-beta.2`, `v0.2.0-beta.1`, `v0.1.0-beta.6`)*
* **Rama `main` (`0.2.0-dev`):** preparando **`v0.2.0-beta.4`** *(`i18n` EN/ES con **`EN` por defecto**, campos de baliza configurables con presupuesto dinámico, editor de texto responsivo en Configuración con cursor en trackball/táctil, UX limpia sin SD, presets `?` para `CA2RXU-15`/`CA3EAP-12`, correcciones del log `CA3AHT-7`, Estudio Web rediseñado de 4 vistas y docs bilingües; `v0.3.0` irá en rama separada)*
* **Estudio Web (Asistente + Config + Mapas SD + USB Flash):** <https://aguayoki.github.io/TDeck-APRS/>
* **Releases y Binarios:** <https://github.com/aguayoki/TDeck-APRS/releases>
* **Seguimiento:** [`Issues`](https://github.com/aguayoki/TDeck-APRS/issues) · [`Milestones`](https://github.com/aguayoki/TDeck-APRS/milestones) · [`CHANGELOG.md`](CHANGELOG.md)
* **Licencia:** [`GPL-3.0-or-later`](LICENSE) · Avisos de terceros: [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md)

---

## Puesta en Marcha Rápida (Sin Compilar)

1. Necesitas un **LilyGO T-Deck Plus** (`433 MHz` UHF), cable **USB-C de datos** y **Chrome, Brave o Edge** *(MicroSD FAT32 opcional)*.
2. Abre [**https://aguayoki.github.io/TDeck-APRS/**](https://aguayoki.github.io/TDeck-APRS/) (inicia en **EN**, conmutable con **EN | es**). Sigue **`1. Asistente`** *(5 pasos guiados)*, o ve directo a **`4. USB Flash`**, deja **`0x0 (Imagen Merged completa)`** y flashea la última versión.
3. Opcionalmente vincula tu MicroSD FAT32 y ajusta el perfil en **`2. Configuracion`** *(7 secciones con tooltips `?` y vista previa en vivo)*: región **ITU `70 cm`** / frecuencia LoRa (`433.775 MHz` por defecto o custom `420–450 MHz`), potencia ham (`10–22 dBm`), indicativo, campos de baliza y comentario, ubicación base opcional *(Grid Maidenhead limpiable o doble clic en el mapa)*, redes Wi-Fi y API Key de Thunderforest *(recomendada)*.
4. Guarda directo en la SD con **`Guardar Config en SD`** / **`Config + Pack Mapa 5km`** *(escribe `/config/tdeck.json`, `/maps/layers.json` y teselas `RGB565`)*, o pulsa **`Descargar tdeck.json`** para copiarlo después. Administra capas y auditoría en **`3. Mapas SD`**.
5. Inserta la MicroSD en el T-Deck y enciéndelo *(sin SD, configura todo desde **Menú → Configuración**; **Idioma / Language** es la fila `0`)*.

> Guía detallada de flasheo, recuperación de bootloader y solución de problemas: **[`docs/es/INSTALL.md`](docs/es/INSTALL.md)**.

---

## Documentación

| Guía | Contenido |
| :--- | :--- |
| **[`docs/es/INSTALL.md`](docs/es/INSTALL.md)** | Requisitos, flasheo USB-C con MD5, onboarding con Estudio Web de 4 vistas, tabla `default_16MB.csv` y recuperación |
| **[`docs/es/TRANSPORTS.md`](docs/es/TRANSPORTS.md)** | 4 modos (`RF ON`, `HYB RF`, `HYB`, `IS`), barra superior, campos de baliza y presupuesto, regiones `70 cm`, ambigüedad y SOS |
| **[`docs/es/MAPS.md`](docs/es/MAPS.md)** | 7 capas PNG/RGB565, `/maps/layers.json`, filtro OSM `403`, Estudio Web de 4 vistas, CLI `fetch_tiles.py` y pines |
| **[`docs/es/CONTROLS.md`](docs/es/CONTROLS.md)** | Referencia rápida de teclado QWERTY, atajo **`G`**, presets `?` de `+ NUEVO`, editor responsivo en Configuración, trackball y toques |
| **[`docs/es/ARCHITECTURE.md`](docs/es/ARCHITECTURE.md)** | Arquitectura interna: SX1262/CAD, WX/Mic-E, GNSS+RTC, TSV 5 col., `Strings.h`, manejo sin SD, anti-drift y batería |
| **[`docs/es/ROADMAP.md`](docs/es/ROADMAP.md)** | Hoja de ruta macro (`v0.2.0` → `v0.3.0` → `v0.4.0` → `v0.5.0+`) |
| **[`CONTRIBUTING.es.md`](CONTRIBUTING.es.md)** | Cómo reportar pruebas de terreno (`field-report.yml`), ramas, Milestones y licencia |

---

## Compilación desde el Código Fuente (PlatformIO)

```bash
git clone https://github.com/aguayoki/TDeck-APRS.git
cd TDeck-APRS

# Opción A: última pre-release publicada
git checkout v0.2.0-beta.4

# Opción B: desarrollo en main (0.2.0-dev.*)
# git checkout main

pio run
```

* `scripts/set_version.py` resuelve `FW_VERSION` y `ENABLE_AUTO_DEBUG_LOG`: **`ON`** en `-dev` / `-beta`, **`OFF`** en tags estables o RC.
* En árboles sin `.git` (ZIP/tarball), usa el valor de `include/defaults.h` (validado contra el tag por `.github/workflows/release.yml`). Para sobrescribir en local: `TDECK_FW_VERSION` o `TDECK_AUTO_DEBUG_LOG=0|1`.
* Al terminar, `scripts/merge_bin.py` genera `.pio/build/<entorno>/CA3EAP-TDeck-merged.bin` (flasheable en `0x0`).

---

## Estructura del Repositorio

```text
├── .github/
│   ├── ISSUE_TEMPLATE/     # field-report-en.yml y field-report.yml
│   └── workflows/          # pages.yml (Estudio Web + latest.json) y release.yml (guard de tag)
├── docs/
│   ├── en/                 # Documentación en inglés (predeterminada)
│   └── es/                 # Documentación en español
├── include/                # defaults.h (neutro, EN por defecto), pin_config.h, custom_characters.h, types.h
├── scripts/                # set_version.py y merge_bin.py
├── src/
│   ├── main.cpp            # Arranque, FreeRTOS (Core 0/1), filtro GNSS, RTC GPS, velocidad y batería
│   ├── core/               # ConfigManager (presupuesto baliza), MessageStore (TSV 5 col.), AudioManager, DebugLog
│   ├── maps/               # MapManager (layers.json, RGB565 atómico, anti-403 OSM)
│   ├── radio/              # TransportManager (SX1262, s_netMutex, máscara baliza, ambigüedad, WX/Mic-E)
│   └── ui/                 # Strings.h (EN/ES en flash, 17999 B), UIManager (presets + NUEVO y caché 3x2), UIInput, Vistas
├── tools/                  # sd_preparer.html (Estudio Web 4 vistas EN/ES, 170101 B) y fetch_tiles.py (CLI)
├── CHANGELOG.md
├── CONTRIBUTING.es.md      # ES (+ CONTRIBUTING.md en EN)
├── LICENSE                 # GNU GPL-3.0-or-later
├── README.md
└── THIRD_PARTY_NOTICES.md
```

---

## Aviso Legal, Mapas y Regulación RF

* **Licencia de código:** distribuido bajo **GNU GPL-3.0-or-later** ([`LICENSE`](LICENSE)). Detalle de dependencias y agradecimientos en [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).
* **Uso de radiofrecuencia:** destinado a **radioaficionados con licencia vigente**. Cada operador es responsable de seleccionar la frecuencia, sub-banda y potencia permitidas por su regulación local dentro de los límites de hardware.
* **Datos cartográficos:** los mapas no están cubiertos por la GPL del firmware (`© OpenStreetMap contributors`, `OpenTopoMap`, `Thunderforest`).

## Créditos y Agradecimientos

* **Alonso (`CA3AHT`)** – *Beta Tester*: reportes y logs reales (`CA3AHT-7`) que permitieron validar y pulir el carácter **`@`** (`Sym+P`), calibración de batería USB-C, indicador **TX/ACK**, **SSID por modo**, spots **`APSPOT`**, UX del chat, estabilidad Wi-Fi y, en `v0.2.0-beta.4`, detectar la percepción de balizas "restringidas" en RF (`1/3`), el recorte del voltaje en `comment[48]`, el envío de mensajes vacíos de espacios, velocidades fantasma/ráfagas en reposo y las caídas de batería bajo TX RF.
* Comunidad LoRa APRS, en especial los aprendizajes e inspiración del ecosistema de **Ricardo Guzmán (`CE2RXU`)** *(bot APRS activo como `CA2RXU-15`, junto a `CA3EAP-12`)*.
