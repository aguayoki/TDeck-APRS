# Cómo Contribuir y Reportar Pruebas — TDeck-APRS

Gracias por ayudar a mejorar **TDeck-APRS**. Este proyecto se gestiona con **Issues y Milestones** en GitHub y se publica bajo **GNU GPL-3.0-or-later** ([`LICENSE`](LICENSE)).

## 1. Ramas y Versionado

* **`main` (`0.2.0-dev`):** cierre y estabilización de la serie **`v0.2.0`** (`beta.3` → `i18n` EN/ES → `v0.2.0` estable).
* **Rama `0.3.0-dev` *(separada)*:** nuevas funcionalidades del **Modo Activador Agnóstico** y actualizador SD sin interferir con el testeo de `0.2.0`.
* **Tags (`vX.Y.Z`, `vX.Y.Z-beta.N`):** `include/defaults.h` debe coincidir exactamente con el tag (validado por `.github/workflows/release.yml`).
* **`AutoLog` SD + RTC:** activo automáticamente en `-dev` y `-beta`; desactivado en estables y RC.

## 2. Cómo Reportar un Bug o Resultado de Terreno

Usa la plantilla [**Reporte de prueba en terreno**](https://github.com/aguayoki/TDeck-APRS/issues/new?template=field-report.yml) (`.github/ISSUE_TEMPLATE/field-report.yml`) indicando el Milestone correspondiente (`v0.2.0`, `v0.3.0`, etc.):

1. **Versión `FW`:** exacta como aparece en el splash o en **Debug Log** *(ej. `v0.2.0-beta.3` o `0.2.0-dev.YYYYMMDD.g...`)*.
2. **Modo operativo, transporte y posición:** `CAMINAR`/`BICICLETA`/`CONDUCIR`/`EST. FIJA`, `SOLO RF`/`HYB RF`/`HYB`/`IS`, y `AUTO_PRIO (A)`/`MANUAL_FIXED (M)`/`LAST_GPS (L)`.
3. **Alimentación y hardware:** batería (`mV` / `%`) o USB-C *(la barra superior muestra `USB` porque el ADC lee el riel de carga)*, velocidad GPS (`9600`/`38400`) y estado de MicroSD.
4. **Logs adjuntos:** captura serial (`115200 bps`), `/debug/auto_XXXX.log`, `/debug/dbg_XXXX.txt` o `/debug/crash_last.txt` si hubo reset anómalo.
5. **Pasos para reproducir:** verifica no exponer contraseñas Wi-Fi ni tu API Key de Thunderforest.

## 3. Flujo para Pull Requests

1. Haz *fork* o crea una rama descriptiva (`fix/...`, `feat/...`, `docs/...`, `i18n/...`) desde `main` (o `0.3.0-dev` según el hito).
2. Mantén los cambios acotados y actualiza la documentación correspondiente en **`docs/`** en el mismo PR (`docs/` es la fuente de verdad).
3. Verifica que `pio run` compile sin errores nuevos.
4. Al enviar un PR, aceptas que tus aportes se licencien bajo **GNU GPL-3.0-or-later**.
5. Si agregas una librería o recurso externo, documenta su licencia en [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).
