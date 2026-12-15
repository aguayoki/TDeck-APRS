# CA3EAP T-Deck — Firmware Híbrido APRS (LoRa + APRS-IS)

Firmware experimental autónomo para **LilyGO T-Deck Plus** (ESP32-S3) orientado a operación portátil, móvil y estación base en **APRS**, integrando radio **LoRa SX1262 UHF**, pasarela **APRS-IS vía Wi-Fi**, navegación táctica con mapas offline multicapa, mensajería bidireccional persistente y configuración **Zero-Config** respaldada en NVS y MicroSD.

## Características Principales

### 1. Arquitectura Zero-Config y Sincronización Bidireccional
* **Compilación lista para usar:** Prescinde de archivos privados de cabecera (`config.h`). El firmware compila directamente con valores neutros (`include/defaults.h`) y protege la transmisión RF/IS hasta que se configure un indicativo válido.
* **Respaldo híbrido (`NVS ↔ /config/tdeck.json`):** Todos los ajustes realizados en el dispositivo se almacenan en la memoria NVS del ESP32-S3 y se respaldan automáticamente en `/config/tdeck.json` dentro de la MicroSD para sobrevivir reflasheos o migraciones de equipo.
* **Configuración completa en el dispositivo:**
  * **Dualidad Maidenhead ↔ Coordenadas:** Ingreso de ubicación manual tanto por *Grid Locator* (6 caracteres, p. ej. `FF46qn`) como por coordenadas decimales, con conversión bidireccional instantánea.
  * **Selectores estrictos de radio UHF:** Frecuencias válidas para el módulo SX1262 del T-Deck (`433.775 MHz Chile/EU`, `433.900 MHz`, `432.500 MHz`, `434.855 MHz`), potencia TX escalonada (`10 dBm Eco` por defecto hasta `22 dBm`), *Path* APRS y servidor APRS-IS.
  * **Escáner Wi-Fi integrado:** Búsqueda de redes cercanas desde **Menú → Configuración** con asignación directa a los 3 perfiles disponibles.

### 2. Transporte Híbrido y Modos Operativos
* **Tres modos de transporte:** `HÍBRIDO` (LoRa + APRS-IS simultáneo), `SOLO RF` (LoRa UHF, BW 125 kHz, SF12) y `APRS-IS` (TCP con cálculo automático de passcode).
* **Cuatro perfiles operativos:**
  * **Caminar (`-7`):** Compás táctico + *SmartBeaconing* peatonal.
  * **Bicicleta (`-8`):** Alternancia entre compás y velocímetro + *SmartBeaconing* ciclista.
  * **Conducir (`-9`):** Velocímetro digital de alta visibilidad, rumbo cardinal y *SmartBeaconing* vehicular.
  * **Estación Fija (`-10`):** Pantalla de *shack* con reloj UTC/Local, registro rápido de inicio de QSO y decodificación de balizas meteorológicas **APRS Weather (WX)** cercanas.
* **Emergencia APRS SOS:** Activación con confirmación que cambia el símbolo a emergencia (`!`), emite alarma sonora I2S y transmite balizas cada 60 segundos por RF y APRS-IS.

### 3. Mensajería Bidireccional con Bandeja de Entrada
* **Acceso directo global:** Tocar el indicador **`MSG` / `M:n`** en la barra superior abre la bandeja de conversaciones desde cualquier pantalla.
* **Hilos persistentes en SD:** Agrupación por destinatario con contador de no leídos, almacenamiento en `/msgs/history.tsv`, borrado individual de conversaciones, gestión de reintentos y confirmación `ACK`.
* **Acceso rápido a servicios y bots:** Selector integrado para **`CA2RXU-15`**, **`CA3EAP-12`**, **`SMSGTE`**, **`WXBOT`**, **`WHO-IS`**, **`ANSRVR`** o ingreso libre de indicativos.

### 4. Visor Táctico y Asistente Web Todo-en-Uno (`sd_preparer.html`)
* **Tres capas offline en MicroSD:** Soporte para **OpenStreetMap** (`/maps/osm`), **OpenTopoMap** (`/maps/topo`) y **Thunderforest Outdoors** (`/maps/custom` mediante API Key).
* **Indicadores vectoriales en mapa:** Flecha **azul** de rumbo junto a la posición propia, flecha **roja** de dirección hacia el *Target* activo y pines interactivos de estaciones RX con acceso directo a *Chat* o *Target*.
* **Estudio Web (`tools/sd_preparer.html`):** Herramienta autocontenida para Chrome, Brave y Edge con tres módulos:
  1. **Equipo (`/config/tdeck.json` + `localStorage`):** Edición completa de parámetros, conversión Maidenhead/Mapa y botón de *Onboarding Rápido* (configuración + descarga inicial de 5 km).
  2. **Mapas SD (`/maps/...`):** Auditoría por capa y zoom, vista previa `.rgb565` (`256×256` Big-Endian), borrado selectivo y descarga de teselas faltantes.
  3. **USB Flash (Web Serial):** Flasheo directo de firmware `.bin` por USB-C (desde archivo local o *Releases* de GitHub) sin instalar PlatformIO.

### 5. Ergonomía, Bloqueo Físico y Capturas de Pantalla
* **Bloqueo de seguridad por Trackball:** Mantener presionado el clic central del trackball durante **1,5 segundos** bloquea la pantalla táctil, el trackball y el teclado QWERTY, mostrando un **candado naranja** junto al indicador `MSG` sin ocultar la hora local.
* **Capturas de pantalla BMP:** Pulsar la tecla **`P`** (fuera de redacción de texto) guarda una captura en 24 bits dentro de `/screenshots/scr_XXXX.bmp` en la MicroSD.
* **Iluminación del teclado:** Controlada localmente por el coprocesador del teclado mediante **`Alt + B`**.

## Estructura de Carpetas en MicroSD

```text
/
├── config/
│   └── tdeck.json                 # Respaldo y sincronización de configuración del equipo
├── maps/
│   ├── apikey.txt                 # (Opcional) API Key de Thunderforest
│   ├── osm/{z}/{x}/{y}.rgb565     # Capa OpenStreetMap / Calles (256x256 RGB565 Big-Endian)
│   ├── topo/{z}/{x}/{y}.rgb565    # Capa Topográfica / Relieve
│   └── custom/{z}/{x}/{y}.rgb565  # Capa Thunderforest Outdoors
├── msgs/
│   └── history.tsv                # Historial persistente de mensajería APRS
└── screenshots/
    └── scr_0001.bmp               # Capturas de pantalla del dispositivo (tecla P)
```

## Controles y Atajos Rápidos

* **Trackball Hall (`GPIO 0`):**
  * **Clic mantenido `1,5 s`:** Bloquear / Desbloquear pantalla y entradas.
  * **Desplazamiento / Clic corto:** Navegar listas, mover el mapa táctico o abrir opciones de estación.
* **Barra de Estado Superior (Táctil):**
  * **Izquierda (`Indicativo + Símbolo`):** Regresar a la portada principal.
  * **Indicador (`MSG` / `M:n`):** Abrir directamente la Bandeja de Mensajes.
  * **Centro (`Hora Local`):** Registrar hora de inicio de QSO.
* **Teclado Físico (en vistas de navegación):**
  * `1` / `H`: Portada Principal | `2` / `L`: Lista de Estaciones | `3` / `C`: Bandeja de Chats | `4` / `M`: Mapa Táctico | `5` / `S`: Menú.
  * `T`: Transmitir baliza inmediata | `W`: Alternar transporte (RF / IS / Híbrido) | `Q`: Marcar inicio QSO | `P`: Captura de pantalla BMP | `Z`: Apagar pantalla | `Alt + B`: Luz de teclado.
  * En **Mapa Táctico**: `I`/`+` (Zoom In), `O`/`-` (Zoom Out), `L` (Cambiar capa OSM/Topo/Thunderforest), `Espacio` (Centrar en posición).

## Instalación y Uso

1. **Opción rápida (sin compilar):** Abre **`tools/sd_preparer.html`** en Chrome, Brave o Edge para flashear el binario `.bin` por USB-C y preparar tu MicroSD con configuración y mapas iniciales.
2. **Compilación desde código fuente (PlatformIO):**
   ```bash
   git clone https://github.com/ca3eap/TDeck-APRS.git
   cd TDeck-APRS
   pio run --target upload
   ```
3. Al encender el equipo, configura tu indicativo y preferencias desde **Menú → 4. Configuración** o inserta la MicroSD preparada desde `sd_preparer.html`.

## Roadmap

* [x] Arquitectura dual-core FreeRTOS con exclusión mutua SPI (TFT + LoRa SX1262 + MicroSD).
* [x] Modos operativos (Caminar, Bicicleta, Conducir, Estación Fija con clima APRS Wx y registro QSO).
* [x] Bandeja de entrada de mensajería con historial en SD, borrado de hilos y acceso rápido a bots (`CA2RXU-15`, `CA3EAP-12`, `SMSGTE`, `WXBOT`, `WHO-IS`, `ANSRVR`).
* [x] Arquitectura Zero-Config con respaldo `/config/tdeck.json`, dualidad Maidenhead/Coordenadas, escáner Wi-Fi y selectores UHF estrictos.
* [x] Bloqueo físico por presión larga de trackball, flechas direccionales de rumbo/target en mapa, capturas BMP (`P`) y estudio web todo-en-uno (`tools/sd_preparer.html`).
* [ ] **Grabación y exportación de rutas en vivo (`/routes/`):** Registro de tracks durante caminatas o conducción con exportación GPX/CSV hacia la MicroSD y visualización/descarga de teselas sobre el recorrido en `sd_preparer.html`.
* [ ] **Cliente de correo Winlink (`WLNK-1`) sobre APRS:** Integración en la bandeja de mensajería con respaldo en `/winlink/` en MicroSD para listar, leer y redactar correos de emergencia sin conexión a Internet.
* [ ] **Modo Digipeater / iGate portátil:** Repetición configurable `WIDE1-1` y pasarela bidireccional RF ↔ APRS-IS.