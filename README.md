# CA3EAP T-Deck — Firmware APRS Híbrido (LoRa UHF + APRS-IS)

Firmware modular **Zero-Config** para **LilyGO T-Deck Plus** (ESP32-S3, SX1262 LoRa UHF, GPS, pantalla táctil, trackball y teclado QWERTY) acompañado de un **Estudio Web todo-en-uno** para flasheo por USB-C, configuración del equipo y descarga de mapas offline.

- **Estudio Web (Flasheo USB-C + Config + Mapas SD):** [https://aguayoki.github.io/TDeck-APRS/](https://aguayoki.github.io/TDeck-APRS/)
- **Releases y Binarios Unificados:** [https://github.com/aguayoki/TDeck-APRS/releases](https://github.com/aguayoki/TDeck-APRS/releases)

---

## Instalación y Puesta en Marcha Rápida (Sin Compilar)

### Requisitos
- **LilyGO T-Deck Plus** (versión UHF 433 MHz) y cable **USB-C de datos**.
- **Navegador compatible:** Google Chrome, Brave o Microsoft Edge (requeridos para Web Serial API y acceso directo a MicroSD).
- **Tarjeta MicroSD** formateada en **FAT32** *(opcional; el equipo también opera sin SD guardando ajustes en NVS)*.

### Paso 1: Flashear el Firmware por USB-C
1. Abre **[https://aguayoki.github.io/TDeck-APRS/](https://aguayoki.github.io/TDeck-APRS/)** y entra en la pestaña **3. USB Flash**.
2. Deja seleccionado **"Descargar último Release desde GitHub"** (`aguayoki/TDeck-APRS`) y la dirección **`0x0 (Imagen Merged Completa)`**.
3. Conecta el T-Deck por USB-C y pulsa **Conectar USB-C y Flashear Firmware**.
4. Selecciona el puerto serie del ESP32-S3 (`USB JTAG/serial debug unit`) y espera a que finalice la escritura y el reinicio automático.
   > **Nota:** Si el puerto no entra en modo programación automáticamente, apaga el T-Deck, mantén presionado el botón central del **Trackball** mientras lo enciendes, y vuelve a pulsar flashear.

### Paso 2: Configurar el Equipo y Preparar Mapas Offline en la MicroSD
1. Inserta la tarjeta MicroSD (FAT32) en tu computador.
2. En **[https://aguayoki.github.io/TDeck-APRS/](https://aguayoki.github.io/TDeck-APRS/)**, pulsa **Seleccionar Carpeta Raíz MicroSD** y otorga permisos de lectura/escritura.
3. En la pestaña **1. Equipo**, completa:
   - **Indicativo / SSID Base** (ej. `CA3EAP-7`; el *Passcode* APRS-IS se calcula automáticamente).
   - **Frecuencia LoRa UHF** (`433.775 MHz Chile/EU` por defecto) y **Potencia TX** (`10 dBm Eco` recomendada para ahorrar batería).
   - **Ubicación Base:** ingresa tu **Grid Maidenhead** de 6 caracteres (ej. `FF46qn`) o haz doble clic sobre tu punto en el mapa interactivo.
   - **Redes Wi-Fi** (hasta 3 perfiles) y **API Key de Thunderforest** *(opcional, habilita Thunderforest Atlas en OSM y variantes Outdoors/Cycle/Transport en Custom)*.
4. Pulsa **Onboarding Rápido: Config + Pack Mapa 5km (Z10-Z13)**. Esto guarda `/config/tdeck.json` y descarga las teselas iniciales en formato nativo `RGB565` para usar el mapa sin depender de Wi-Fi.
5. Inserta la MicroSD en el T-Deck y enciéndelo: el firmware importará `/config/tdeck.json` a su memoria NVS automáticamente.

*(Si enciendes el T-Deck sin MicroSD, puedes configurar indicativo, ubicación, frecuencia y escanear redes Wi-Fi directamente desde **Menú → Configuración**).*

---

## Características Principales

- **Transporte Híbrido Inteligente:** Opera en modo **Solo RF (LoRa UHF)**, **Solo Internet (APRS-IS vía Wi-Fi)** o **Híbrido** con *SmartBeaconing* adaptable según velocidad y rumbo.
- **4 Modos Operativos:**
  - `CAMINAR`: Compás magnético/GPS y balizas peatonales.
  - `BICICLETA`: Alternancia entre compás y velocímetro.
  - `CONDUCIR`: Velocímetro digital de alto contraste y rumbo cardinal.
  - `EST. FIJA`: Reloj UTC/Local, registro rápido de inicio de QSO y telemetría meteorológica local (`APRS Wx`).
- **Mapa Táctico Offline (`320×240`):** Renderizado acelerado desde PSRAM con soporte para capas `/maps/osm`, `/maps/topo` y `/maps/custom`, descarga automática bajo demanda por Wi-Fi, flecha azul de rumbo propio y flecha roja direccional hacia el *Target* seleccionado.
- **Mensajería APRS con Confirmación (ACK/REJ):** Bandeja de conversaciones persistente en MicroSD (`/messages/`) y acceso directo a bots (`CA2RXU-15`, `CA3EAP-12`, `SMSGTE`, `WXBOT`, `WHO-IS`, `ANSRVR`).
- **Sincronización Bidireccional (`NVS ↔ /config/tdeck.json`):** Cualquier ajuste realizado en el T-Deck se respalda en la SD y puede editarse nuevamente desde la web.

---

## Controles Físicos y Atajos de Teclado

| Acción | Control / Tecla | Descripción |
| :--- | :--- | :--- |
| **Bloquear / Desbloquear** | **Clic Trackball (`1.5 s`)** | Bloquea pantalla táctil, teclado y trackball; muestra candado naranja arriba. |
| **Capturar Pantalla** | **`P`** | Guarda captura `320×240` en `/screenshots/scr_XXXX.bmp` en la MicroSD. |
| **Luz del Teclado** | **`Alt + B`** | Control nativo por hardware del coprocesador del teclado QWERTY. |
| **Transmitir Baliza** | **`T`** | Envía inmediatamente una baliza de posición por los canales activos. |
| **Registrar Inicio QSO** | **`Q`** o tocar reloj superior | Marca la hora UTC/Local de inicio de contacto en portada. |
| **Cancelar Target** | **`X`** o tocar etiqueta `TGT` | Detiene el seguimiento activo hacia una estación objetivo. |
| **Apagar Pantalla** | **`Z`** | Pone el panel TFT en reposo manteniendo activas las radios. |
| **Navegación Rápida** | **`1`–`5`** / **`H` `L` `C` `M` `S`** | Cambia entre Portada, Estaciones, Chats, Mapa Táctico y Menú. |
| **Controles en Mapa** | **`+`/`-`**, **`L`**, **`Espacio`** | Zoom in/out, cambiar capa (`OSM`/`TOPO`/`THUN`) y recentrar en GPS. |

---

## Estructura del Repositorio

```text
├── .github/workflows/
│   ├── pages.yml               # Despliegue automático del Estudio Web a GitHub Pages
│   └── release.yml             # Compilación y publicación de binarios merged en Releases
├── include/
│   ├── defaults.h              # Valores neutros por defecto (Zero-Config)
│   ├── pin_config.h            # Mapa de pines hardware LilyGO T-Deck Plus
│   ├── custom_characters.h     # Iconografía de símbolos APRS 16x14
│   └── types.h                 # Estructuras globales de estado, estaciones y mensajes
├── scripts/
│   └── merge_bin.py            # Script post-build PlatformIO para generar imagen 0x0
├── src/
│   ├── main.cpp                # Inicialización, tareas FreeRTOS (Core 0/1) y bucle GPS
│   ├── core/                   # ConfigManager (NVS/JSON), MessageStore y AudioManager
│   ├── maps/                   # MapManager (lectura RGB565 y descarga HTTP de teselas)
│   ├── radio/                  # TransportManager (SX1262 RadioLib + cliente APRS-IS)
│   └── ui/                     # Interfaz modular (UIManager, UIInput y 5 vistas)
└── tools/
    └── sd_preparer.html        # Estudio Web todo-en-uno (Config + Mapas + Web Serial)
```

---

## Compilación desde el Código Fuente (Desarrolladores)

Si deseas modificar el firmware localmente con **PlatformIO**:

```bash
git clone [https://github.com/aguayoki/TDeck-APRS.git](https://github.com/aguayoki/TDeck-APRS.git)
cd TDeck-APRS
pio run
```

Al finalizar, PlatformIO ejecutará automáticamente `scripts/merge_bin.py` y dejará el binario listo para flashear en `0x0` dentro de `.pio/build/<entorno>/CA3EAP-TDeck-merged.bin`.

---

## Roadmap

- [ ] **Registro de Rutas en Vivo:** Grabación de recorridos GPS en PSRAM con exportación `.gpx` a `/routes/` en la MicroSD y visualización sobre el mapa web.
- [ ] **Cliente Winlink (`WLNK-1`) sobre APRS:** Envío y recepción de correos electrónicos vía pasarela Winlink con almacenamiento local en `/winlink/`.
- [ ] **Modo Digipeater / iGate:** Retransmisión configurable de tramas LoRa hacia APRS-IS cuando el equipo opera como estación fija con Wi-Fi.