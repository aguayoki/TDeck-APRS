# Controles Físicos y Atajos de Teclado — TDeck-APRS

[← Volver al `README.md`](../README.md)

| Acción | Control / Tecla | Descripción |
| :--- | :--- | :--- |
| **Cambiar Transporte** | **Tocar cápsula superior** / **`W`** | Cicla `SOLO RF` → `HYB RF (MAP)` → `HIBRIDO` → `APRS-IS` *(fuera del chat)*. |
| **Filtro Global de Estaciones** | **`F`** / **Cápsula `F:...`** / **`FILTRO`** | Cicla `TODAS`, `RF`, `IS`, `MSG`, `OBJ`, `WX` en Portada, Lista y Mapa *(en Lista también con TB Izq/Der)*. |
| **Bloquear / Desbloquear** | **Clic Trackball (`1.5 s`)** | Bloquea pantalla táctil, teclado y trackball; muestra candado naranja arriba. |
| **Debug Log** | **`D`** / **Menú → `6. Debug Log`** | Abre terminal de radio/IS/GPS/SYS *(fuera del chat)*. |
| **Capturar Pantalla** | **`P`** | Guarda captura `320×240` en `/screenshots/scr_XXXX.bmp` en la MicroSD. |
| **Luz del Teclado** | **`Alt + B`** | Control nativo por hardware del coprocesador del teclado QWERTY. |
| **Transmitir Baliza** | **`T`** | Envía baliza inmediata por los canales activos *(muestra toast `[MANUAL]`/`[ULT.GPS]` si no hay `GPS_LIVE`)*. |
| **Registrar Inicio QSO** | **Tocar reloj superior** *(solo portada de `EST. FIJA`)* o **`Q`** | Marca la hora UTC/Local de inicio de contacto *(el toque superior se ignora en otras vistas, modos móviles, DebugView y modales)*. |
| **Cancelar Target** | **`X`** o tocar etiqueta `TGT` | Detiene el seguimiento activo hacia una estación objetivo. |
| **Apagar Pantalla** | **`Z`** | Pone el panel TFT en reposo (backlight PWM `0`) manteniendo activas las radios *(fuera del chat; en Mensajería sal con `ESC` → `Z` o espera el timeout)*. |
| **Despertar Pantalla** | **Clic Trackball** / toque / cualquier tecla | Enciende el backlight al instante desde reposo sin escribir ni accionar botones en la vista activa. |
| **Navegación Rápida** | **`1`–`5`** / **`H` `L` `C` `M` `S`** | Cambia entre Portada, Estaciones, Chats, Mapa Táctico y Menú *(en chat, `1`–`5` solo con borrador vacío)*. |
| **Controles en Chat** | **TB Izq/Der** / toque caja, **`TB Arr/Abj`**, **`Tab`** / cabecera, **`Enter`**, **`ESC`** | Mover cursor en mensaje (`size 2 <= 25` car., `size 1` con *word-wrap* `> 25` car.) o destinatario, scroll del historial, editar destinatario *(`@` vía `Sym+P` libre)*, enviar y volver guardando el borrador (`8` slots LRU, marca `Borr:`). Bloqueo seguro de atajos al llegar a `65` car. |
| **Controles en Mapa** | **`I`/`O`** o **`+`/`-`**, **`L`**, **`F`**, **`Espacio`/`0`** | Zoom in/out, ciclar capas habilitadas en `/maps/layers.json`, ciclar filtro global y recentrar en GPS. |
| **Controles en Config.** | **`Click`/`EDITAR`**, **`<`/`>`** o **`-`/`+`**, **`OK`** | Desbloquea un selector o campo para editarlo sin cambios accidentales al navegar. |
| **Controles en Debug Log** | **TB Arr/Abj**, **`F`/Izq-Der**, **`Espacio`**, **`C`**, **`S`**, **`ESC`/`D`** | Scroll, cambiar filtro, pausar/reanudar, limpiar, guardar log en SD y salir. |

*(En `v0.2.0-beta.3` se sumará el atajo **`G`** para alternar `AUTO_PRIO ↔ MANUAL_FIXED` con minicápsula GPS `● 12 A/M/L` en barra superior).*
