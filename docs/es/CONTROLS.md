# Controles Físicos y Atajos de Teclado — TDeck-APRS

[← Volver al `README.es.md`](../../README.es.md) · [English](../en/CONTROLS.md)

| Acción | Control / Tecla | Descripción |
| :--- | :--- | :--- |
| **Cambiar Transporte** | **Tocar cápsula superior (`tx = 231..284`)** / **`W`** | Cicla `SOLO RF` → `HYB RF (MAP)` → `HIBRIDO` → `APRS-IS` *(fuera del chat)*. |
| **Alternar GPS / Manual** | **`G`** | Alterna **`AUTO_PRIO (A)` ↔ `MANUAL_FIXED (M)`** (avisa si falta pos. manual; `LAST_GPS (L)` se elige en Ajustes). |
| **Filtro Global** | **`F`** / **Cápsula `F:...`** / **`FILTRO`** | Cicla `TODAS`, `RF`, `IS`, `MSG`, `OBJ`, `WX` en Portada, Lista y Mapa *(TB Izq/Der en Lista)*. |
| **Bloquear / Desbloquear** | **Clic Trackball (`1.5 s`)** | Bloquea táctil, teclado y trackball; muestra candado naranja. |
| **Debug Log** | **`D`** / **Menú → `6. Debug Log`** | Terminal RF/IS/GPS/SYS *(fuera del chat; botón de exportar atenuado `SIN SD` si falta MicroSD)*. |
| **Capturar Pantalla** | **`P`** | Guarda `320×240` BMP en `/screenshots/scr_XXXX.bmp`. |
| **Luz del Teclado** | **`Alt + B`** | Control nativo por hardware del teclado QWERTY. |
| **Transmitir Baliza** | **`T`** | Baliza inmediata (**`2 s`** de enfriamiento anti-doble disparo; toast `[MANUAL]`/`[ULT.GPS]` si falta `GPS_LIVE`). |
| **Inicio QSO** | **Tocar reloj superior** *(solo portada `EST. FIJA`)* o **`Q`** | Registra hora UTC/Local *(ignorado en otras vistas, modos móviles, DebugView y modales)*. |
| **Cancelar Target** | **`X`** o tocar `TGT` | Detiene navegación activa. |
| **Apagar Pantalla** | **`Z`** | Apaga backlight (PWM `0`) manteniendo radios activas *(fuera del chat)*. |
| **Despertar Pantalla** | **Clic Trackball** / toque / tecla | Enciende backlight al instante sin accionar la vista activa. |
| **Auto-retorno Menús** | *(auto, `30 s`)* | Vuelve a portada tras `30 s` en `Menú` o `Configuración` en reposo *(inhibido en edición, modales, Mapa, Lista, Chat y Debug)*. |
| **Navegación Rápida** | **`1`–`5`** / **`H` `L` `C` `M` `S`** | Cambia vistas *(en chat, `1`–`5` solo con borrador vacío)*. |
| **Nuevo Chat / Presets Bot** | **`+ NUEVO`** *(Bandeja)* | Muestra `4` bots rápidos en blanco (`SMSGTE`, `WXBOT`, `WHO-IS`, `ANSRVR`), presets cian con `?` precargado **`CA2RXU-15`** y **`CA3EAP-12`** *(cursor `1`, toast `listo (Enter=TX)`, sin TX auto)*, **`APRSThursday`**, **`APSPOT`** e indicativo libre. |
| **Chat** | **TB Izq/Der** / toque caja, **TB Arr/Abj**, **`Tab`** / cabecera, **`Enter`**, **`ESC`** | Cursor (`size 2 <= 25`, `size 1` *word-wrap* `> 25`), scroll (`DD/MM HH:MM`), editar destino *(`@` vía `Sym+P`)*, enviar *(recorta espacios y bloquea mensajes vacíos)*, guardar borrador (`8` slots LRU). Tope `65` car. |
| **Mapa** | **`I`/`O`** o **`+`/`-`**, **`L`**, **`F`**, **`Espacio`/`0`** | Zoom, ciclar capas (`/maps/layers.json`), filtro global y recentrar. Sin SD muestra `Mapa requiere SD (FAT32)`. |
| **Configuración (Filas)** | **`Click`/`EDITAR`**, **`<`/`>`** o **`-`/`+`**, **`OK`** | Desbloquea selectores/campos *(fila `0`: `Idioma / Language`; incluye `Texto RF cada` (`Todas (1)` / `Cada 2` / `Cada 3`), `Baliza: Rumbo/Vel`, `Baliza: Altitud`, `Baliza: [MAN/LGPS]`, `Baliza: Bat/USB`, `Ambiguedad APRS`, `Region LoRa 70cm`, `Freq Custom MHz`, `Velocidad GPS` y `Sincronizar SD` / `[SIN SD]`)*. |
| **Editor de Texto (Config)** | **TB Izq/Der** (`75 ms`), **TB Arr/Abj**, **Toque (`ty = 170..203`)**, **`Enter`/`GUARDAR`**, **`ESC`/`CANCEL`** | Caja responsiva `312×48` para `Comentario APRS` (`42..67` car.) y todos los campos de texto: `size 2` (`<= 25`) / `size 1` (`26..50` `1` línea, `51..67` `2` líneas *wrap*), cursor vertical cian, **Arr/Abj** salta entre líneas, cápsula contadora (`amarillo <= 10` si `maxLen >= 20`, rojo en `0`, `(+N)` si excede tope) y toast de límite (`1,5 s`). |
| **Debug Log** | **TB Arr/Abj**, **`F`/Izq-Der**, **`Espacio`**, **`C`**, **`S`**, **`ESC`/`D`** | Scroll, filtro, pausa/vivo, limpiar, exportar SD *(muestra `SIN SD` si no hay tarjeta)* y salir. |
