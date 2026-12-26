# CA3EAP T-Deck — Firmware APRS Híbrido (LoRa UHF + APRS-IS)

Firmware modular **Zero-Config** para **LilyGO T-Deck Plus** (ESP32-S3, SX1262 LoRa UHF, GPS, pantalla táctil, trackball y teclado QWERTY), acompañado de un **Estudio Web todo-en-uno** para flasheo por USB-C, configuración del equipo, capas de mapas (`/maps/layers.json`) y precarga/auditoría offline.

* **Última pre-release publicada:** `v0.2.0-beta.2` *(anterior: `v0.2.0-beta.1`)*
* **Rama `main` (`0.2.0-dev`):** cerrando detalles hacia **`v0.2.0-beta.3`** y **`v0.2.0`** estable *(el desarrollo de `v0.3.0` irá en rama separada)*
* **Estudio Web (USB Flash + Config + Mapas SD):** <https://aguayoki.github.io/TDeck-APRS/>
* **Releases y Binarios:** <https://github.com/aguayoki/TDeck-APRS/releases>
* **Issues y Seguimiento:** [`Issues`](https://github.com/aguayoki/TDeck-APRS/issues) · [`Milestones`](https://github.com/aguayoki/TDeck-APRS/milestones) · [`CHANGELOG.md`](CHANGELOG.md)
* **Licencia:** [`GPL-3.0-or-later`](LICENSE) · Avisos de terceros: [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md)

---

## Puesta en Marcha Rápida (Sin Compilar)

1. Necesitas un **LilyGO T-Deck Plus** (`433 MHz` UHF), cable **USB-C de datos** y **Chrome, Brave o Edge** *(MicroSD FAT32 opcional)*.
2. Abre [**https://aguayoki.github.io/TDeck-APRS/**](https://aguayoki.github.io/TDeck-APRS/) → pestaña **3. USB Flash**, deja **`0x0 (Imagen Merged Completa)`** y flashea el último release.
3. Conecta tu MicroSD FAT32 en el Estudio Web → pestaña **1. Equipo** y configura indicativo, frecuencia LoRa (`433.775 MHz` por defecto), Grid Maidenhead, redes Wi-Fi y API Key de Thunderforest *(recomendada)*.
4. Pulsa **Onboarding Rapido: Config + Pack Mapa 5km (Z10-Z13)** para guardar `/config/tdeck.json`, `/maps/layers.json` y mapas iniciales en `RGB565`.
5. Inserta la MicroSD en el T-Deck y enciéndelo *(sin SD, configura todo desde **Menú → Configuración**)*.

> Guía detallada de flasheo, recuperación de bootloader y solución de problemas: **[`docs/INSTALL.md`](docs/INSTALL.md)**.

---

## Documentación

| Guía | Contenido |
| :--- | :--- |
| **[`docs/INSTALL.md`](docs/INSTALL.md)** | Requisitos, flasheo USB-C con MD5, onboarding MicroSD y recuperación |
| **[`docs/TRANSPORTS.md`](docs/TRANSPORTS.md)** | 4 modos (`RF ON`, `HYB RF`, `HYB`, `IS`), colores de cápsula, Path RF, SOS y política TX |
| **[`docs/MAPS.md`](docs/MAPS.md)** | 7 capas PNG/RGB565, `/maps/layers.json`, filtro OSM `403`, Estudio Web, CLI `fetch_tiles.py` y pines |
| **[`docs/CONTROLS.md`](docs/CONTROLS.md)** | Referencia rápida de teclado QWERTY, trackball y toques por vista |
| **[`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md)** | Arquitectura interna: SX1262/CAD, parsers WX/Mic-E, GNSS, mensajería, batería, `AutoLog`+RTC y GT911 |
| **[`docs/ROADMAP.md`](docs/ROADMAP.md)** | Hoja de ruta macro (`v0.2.0` → `v0.3.0` → `v0.4.0` → `v0.5.0+`) |
| **[`CONTRIBUTING.md`](CONTRIBUTING.md)** | Cómo reportar pruebas de terreno (`auto_*.log`), ramas, Milestones y licencia |

---

## Compilación desde el Código Fuente (PlatformIO)

```bash
git clone https://github.com/aguayoki/TDeck-APRS.git
cd TDeck-APRS

# Opción A: última pre-release publicada
git checkout v0.2.0-beta.2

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
├── .github/workflows/      # pages.yml (Estudio Web + latest.json) y release.yml (guard de tag)
├── docs/                   # Manual versionado y ROADMAP.md
├── include/                # defaults.h, pin_config.h, custom_characters.h y types.h
├── scripts/                # set_version.py y merge_bin.py
├── src/
│   ├── main.cpp            # Arranque, FreeRTOS (Core 0/1), filtro GNSS y batería
│   ├── core/               # ConfigManager, MessageStore, AudioManager y DebugLog
│   ├── maps/               # MapManager (layers.json, RGB565 atómico, anti-403 OSM)
│   ├── radio/              # TransportManager (SX1262, s_netMutex, WX/Mic-E/APRS)
│   └── ui/                 # UIManager (caché 3x2), UIInput y vistas modulares
├── tools/                  # sd_preparer.html (Estudio Web) y fetch_tiles.py (CLI)
├── CHANGELOG.md
├── CONTRIBUTING.md
├── LICENSE                 # GNU GPL-3.0-or-later
└── THIRD_PARTY_NOTICES.md  # Licencias de librerías y atribución cartográfica
```

---

## Aviso Legal, Mapas y Regulación RF

* **Licencia de código:** distribuido bajo **GNU GPL-3.0-or-later** ([`LICENSE`](LICENSE)). Detalle de dependencias y agradecimientos a proyectos de referencia en [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).
* **Uso de radiofrecuencia:** este firmware está destinado a **radioaficionados con licencia vigente**. Cada operador es responsable de seleccionar la frecuencia, sub-banda y potencia permitidas por la regulación de su país y dentro de los límites de hardware de su equipo.
* **Datos cartográficos:** los mapas no están cubiertos por la GPL del firmware (`© OpenStreetMap contributors`, `OpenTopoMap`, `Thunderforest`).

## Créditos y Agradecimientos

* **Alonso (`CA3AHT`)** – *Beta Tester*: reportes y pruebas en terreno que permitieron validar y pulir el carácter **`@`** (`Sym+P`), la calibración de batería al desconectar USB-C, el indicador **TX/ACK** en barra superior, el **SSID por modo**, el flujo de **mensajería/`APSPOT`** y la estabilidad Wi-Fi/reinicios.
* Comunidad LoRa APRS, en especial los aprendizajes e inspiración del ecosistema de **Ricardo Guzmán (`CA2RXU`)**.
