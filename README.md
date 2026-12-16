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
   - **Redes Wi-Fi** (hasta 3 perfiles) y **API Key de Thunderforest** *(opcional, habilita variantes adicionales de mapa)*.
4. Pulsa **Onboarding Rápido: Config + Pack Mapa 5km (Z10-Z13)**. Esto guarda `/config/tdeck.json` y descarga las teselas iniciales en formato nativo `RGB565` para usar el mapa sin depender de Wi-Fi.
5. Inserta la MicroSD en el T-Deck y enciéndelo: el firmware importará `/config/tdeck.json` a su memoria NVS automáticamente.

*(Si enciendes el T-Deck sin MicroSD, puedes configurar indicativo, ubicación, frecuencia, baudrate GPS y escanear redes Wi-Fi directamente desde **Menú → Configuración**).*

---

## Modos de Transporte y Enrutamiento

El modo de transporte se muestra de forma permanente en una **cápsula táctil en la barra superior** (entre el GPS y la batería). **Tócala desde cualquier vista** (o pulsa **`W`** fuera del chat) para ciclar entre los tres modos con guardado automático en NVS/SD:

| Modo | Indicador superior | Gestión de energía | Balizas periódicas | Mensajes y ACKs |
| :--- | :--- | :--- | :--- | :--- |
| **SOLO RF** | `RF ON` (verde) / `RF SL` (naranja) | Despierta LoRa y **apaga Wi-Fi** (mínimo ruido y mayor autonomía). | Solo LoRa UHF con el path configurado (`WIDE1-1` por defecto). | Solo LoRa UHF (`ack` por RF con `WIDE1-1`). |
| **HÍBRIDO** *(Enrutamiento Asimétrico)* | `HYB` + barras cian/amarillas / `HYB RF` (verde) | LoRa activo en escucha + Wi-Fi encendido. | Solo **APRS-IS** si hay conexión; respaldo automático por **RF** si cae internet. | Bots/internet solo por **IS**; vecinos escuchados por RF (o que enviaron mensaje por RF en los últimos **60 min**) por **RF + IS**. `ack` siempre por el canal de entrada. |
| **APRS-IS** | `IS` + barras / `IS...` / `IS OFF` (rojo) | Wi-Fi encendido. Respeta si dejas LoRa en `SLEEP` manualmente (útil sin antena UHF). | Solo TCP/APRS-IS (`,TCPIP*`). | Solo TCP/APRS-IS (`,TCPIP*`). |

### Path RF y Emergencia SOS
- **Rutas RF simplificadas:** `WIDE1-1 (Std)` *(valor por defecto recomendado para LoRa UHF 433,775 MHz)* y `1-1, 2-1 (Rural)` (`WIDE1-1,WIDE2-1` para montaña o zonas sin iGate cercano). La opción de path aplica únicamente a transmisiones LoRa; todo lo enviado por APRS-IS usa `,TCPIP*`.
- **Emergencia SOS:** Al activar SOS desde **Menú → `5. EMERGENCIA SOS`**, las balizas salen cada 60 s forzando **`WIDE1-1,WIDE2-1`** en RF (y también por APRS-IS si está disponible).
- **Aviso de radio dormida:** Si LoRa queda en `SLEEP` estando en `SOLO RF` o `HÍBRIDO`, el menú muestra la insignia **`LORA SLEEP`** en naranja y al intentar transmitir se informa el motivo real (`LoRa en SLEEP`, `APRS-IS desconectado`, etc.).

---

## Características Principales

- **4 Modos Operativos** *(con opción de **SSID automático** `-7` a `-10` por modo)*:
  - `CAMINAR`: Compás magnético/GPS y balizas peatonales.
  - `BICICLETA`: Alternancia entre compás y velocímetro.
  - `CONDUCIR`: Velocímetro digital de alto contraste y rumbo cardinal.
  - `EST. FIJA`: Reloj UTC/Local, registro rápido de inicio de QSO y telemetría meteorológica local (`APRS Wx`).
- **Radio LoRa SX1262 Optimizada (`433.775 MHz`, `BW 125 kHz`, `SF12`, `CR 4/5`, `SW 0x12`):**
  - Activación de `RxBoostedGainMode`, switch de antena `DIO2`, límite de corriente `140 mA` y gestión segura de interrupciones `DIO1` sobre el bus SPI compartido.
  - Decodificación de posiciones **sin compresión**, **comprimidas Base-91**, **objetos** (`;`), estaciones **`WX`** y **tráfico de terceros (`DTI '}'`)** retransmitido por iGates LoRa.
- **GPS Multi-Revisión (`9600` / `38400 bps`):** Auto-detección con ventana extendida de **6 segundos** por velocidad y limpieza de búfer RX (compatible tanto con lotes anteriores como con T-Deck Plus recientes que operan a `38400 bps`), además de selección fija en Configuración.
- **Mensajería APRS Estándar con Confirmación (`ACK`/`REJ`):** Tramas con doble dos puntos (`::DEST     :texto{seq`), coincidencia exacta de identificador en ACKs, bandeja persistente en MicroSD (`/messages/`) y acceso directo a bots (`CA2RXU-15`, `CA3EAP-12`, `SMSGTE`, `WXBOT`, `WHO-IS`, `ANSRVR`).
- **Monitor RF / Debug Integrado (`Menú → 6. Monitor RF` o tecla `D`):**
  - Terminal en pantalla con códigos de inicialización SX1262 (`L:` / `B:`), último `RSSI`/`SNR` válido (y detalle de `dBm`/`SNR` en errores CRC `ERR -7`), contadores `RX`/`E`/`TX`/`IS`/`G`/`N`, filtros (`TODO`, `RF`, `IS`, `GPS`, `ERR`), pausa y espejo por USB-C Serial (`115200 bps`).
  - Exportación instantánea del log a **`/debug/dbg_XXXX.txt`** en la MicroSD (`LOG -> SD` o tecla `S`).
- **Configuración Segura (Anti-cambios Accidentales):** En **Menú → `4. Configuracion`**, deslizar el trackball izquierda/derecha no altera valores mientras recorres la lista. Para modificar un texto, selector o ejecutar una acción, pulsa **`Click`**, **`Enter`** o **`EDITAR`**; los selectores se bloquean en cian oscuro (`< valor >`), se ajustan con `<`/`>`, trackball izquierda/derecha o teclas `-`/`+`, y se guardan una sola vez con **`OK`/`Click`/`Enter`**.
- **Despertar y Bloqueo Robustos:** Reintento automático del comando `DISPON` (`0x29`) si el bus SPI está ocupado (p. ej. descargando teselas), y consumo limpio de la tecla o clic de trackball usado para despertar para evitar pulsaciones o caracteres accidentales en chats.
- **Mapa Táctico Offline (`320×240`):** Renderizado acelerado desde PSRAM con soporte para capas `/maps/osm`, `/maps/topo` y `/maps/custom`, descarga bajo demanda por Wi-Fi, flecha azul de rumbo propio y flecha roja direccional hacia el *Target* seleccionado.
- **Sincronización Bidireccional (`NVS ↔ /config/tdeck.json`):** Cualquier ajuste realizado en el T-Deck se respalda en la SD y puede editarse nuevamente desde la web.

---

## Controles Físicos y Atajos de Teclado

| Acción | Control / Tecla | Descripción |
| :--- | :--- | :--- |
| **Cambiar Transporte** | **Tocar cápsula superior** / **`W`** | Cicla `SOLO RF` → `HIBRIDO` → `APRS-IS` (fuera del chat). |
| **Bloquear / Desbloquear** | **Clic Trackball (`1.5 s`)** | Bloquea pantalla táctil, teclado y trackball; muestra candado naranja arriba. |
| **Monitor RF (Debug)** | **`D`** / **Menú → `6. Monitor RF`** | Abre terminal de radio/IS/GPS (fuera del chat). |
| **Capturar Pantalla** | **`P`** | Guarda captura `320×240` en `/screenshots/scr_XXXX.bmp` en la MicroSD. |
| **Luz del Teclado** | **`Alt + B`** | Control nativo por hardware del coprocesador del teclado QWERTY. |
| **Transmitir Baliza** | **`T`** | Envía inmediatamente una baliza de posición por los canales activos. |
| **Registrar Inicio QSO** | **`Q`** o tocar reloj superior | Marca la hora UTC/Local de inicio de contacto en portada. |
| **Cancelar Target** | **`X`** o tocar etiqueta `TGT` | Detiene el seguimiento activo hacia una estación objetivo. |
| **Apagar Pantalla** | **`Z`** | Pone el panel TFT en reposo manteniendo activas las radios. |
| **Navegación Rápida** | **`1`–`5`** / **`H` `L` `C` `M` `S`** | Cambia entre Portada, Estaciones, Chats, Mapa Táctico y Menú *(en chat, `1`–`5` solo con borrador vacío)*. |
| **Controles en Chat** | **`@`/`Tab`**, **`Enter`**, **`ESC`** | Editar destinatario, enviar mensaje y volver a la bandeja. |
| **Controles en Mapa** | **`+`/`-`**, **`L`**, **`Espacio`** | Zoom in/out, cambiar capa (`OSM`/`TOPO`/`THUN`) y recentrar en GPS. |
| **Controles en Config.** | **`Click`/`EDITAR`**, **`<`/`>`** o **`-`/`+`**, **`OK`** | Desbloquea un selector o campo para editarlo sin cambios accidentales al navegar. |
| **Controles en Monitor RF** | **TB Arr/Abj**, **`F`/Izq-Der**, **`Espacio`**, **`C`**, **`S`**, **`ESC`/`D`** | Scroll, cambiar filtro, pausar/reanudar, limpiar, guardar log en SD y salir. |

---

## Estructura del Repositorio

```text
├── .github/workflows/
│   ├── pages.yml               # Despliegue automático del Estudio Web a GitHub Pages
│   └── release.yml             # Compilación y publicación de binarios merged en Releases
├── include/
│   ├── defaults.h              # Valores por defecto (Zero-Config, LoRa SF12 y paths RF)
│   ├── pin_config.h            # Mapa de pines hardware LilyGO T-Deck Plus
│   ├── custom_characters.h     # Iconografía de símbolos APRS 16x14
│   └── types.h                 # Estructuras globales de estado, estaciones y mensajes
├── scripts/
│   └── merge_bin.py            # Script post-build PlatformIO para generar imagen 0x0
├── src/
│   ├── main.cpp                # Inicialización, tareas FreeRTOS (Core 0/1) y bucle GPS
│   ├── core/                   # ConfigManager, MessageStore, AudioManager y DebugLog
│   ├── maps/                   # MapManager (lectura RGB565 y descarga HTTP de teselas)
│   ├── radio/                  # TransportManager (SX1262 RadioLib, enrutamiento y APRS-IS)
│   └── ui/                     # Interfaz modular (UIManager, UIInput y 6 vistas incl. ViewDebug)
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

- [ ] **Modo `iGate RX` (Estación Fija):** Interruptor independiente opcional para reenviar tramas LoRa válidas hacia APRS-IS únicamente en modo `EST. FIJA` con conexión a la red (sin congestión TX en RF).
- [ ] **Registro de Rutas en Vivo:** Grabación de recorridos GPS en PSRAM con exportación `.gpx` a `/routes/` en la MicroSD y visualización sobre el mapa web.
- [ ] **Cliente Winlink (`WLNK-1`) sobre APRS:** Envío y recepción de correos electrónicos vía pasarela Winlink con almacenamiento local en `/winlink/`.