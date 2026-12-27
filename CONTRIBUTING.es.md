# Cómo Contribuir y Reportar Pruebas — TDeck-APRS

[English](CONTRIBUTING.md) | **Español**

Gracias por ayudar a mejorar **TDeck-APRS**. Este proyecto se gestiona con **Issues y Milestones** en GitHub y se publica bajo **GNU GPL-3.0-or-later** ([`LICENSE`](LICENSE)).

## 1. Ramas y Versionado

* **`main` (`0.2.0-dev`):** cierre y estabilización de la serie **`v0.2.0`** (`beta.4` (incl. Estudio Web 4 vistas, UX sin SD, presets `?`, editor responsivo en Config) → QA navegador + capturas → `v0.2.0` estable).
* **Rama `0.3.0-dev` *(separada)*:** **Modo Activador Agnóstico**, actualizador SD y Portal Web.
* **Tags (`vX.Y.Z`, `vX.Y.Z-beta.N`):** `include/defaults.h` debe coincidir exactamente con el tag (validado por `.github/workflows/release.yml`).
* **`AutoLog` SD + RTC:** activo automáticamente en `-dev` y `-beta`; desactivado en estables y RC.

## 2. Cómo Reportar un Bug o Resultado de Terreno

Usa la plantilla [**Reporte de prueba en terreno (ES)**](https://github.com/aguayoki/TDeck-APRS/issues/new?template=field-report.yml) o [**Field Test Report (EN)**](https://github.com/aguayoki/TDeck-APRS/issues/new?template=field-report-en.yml) indicando el Milestone (`v0.2.0`, `v0.3.0`, etc.):

1. **Versión `FW`:** exacta como aparece en el splash o en **Debug Log** *(ej. `v0.2.0-beta.4` o `0.2.0-dev.YYYYMMDD.g...`)*.
2. **Modos e idioma:** `CAMINAR`/`BICICLETA`/`CONDUCIR`/`EST. FIJA`, `SOLO RF`/`HYB RF`/`HYB`/`IS`, `AUTO_PRIO (A)`/`MANUAL_FIXED (M)`/`LAST_GPS (L)`, idioma (`EN`/`ES`) y `beaconFieldsMask`/`EveryN` si aplica.
3. **Alimentación y hardware:** batería (`mV` / `%`) o USB-C *(la barra muestra `USB` porque el ADC lee el riel de carga)*, velocidad GPS (`9600`/`38400`) y estado de MicroSD.
4. **Logs:** captura serial (`115200 bps`), `/debug/auto_XXXX.log`, `/debug/dbg_XXXX.txt` o `/debug/crash_last.txt` tras reinicios anómalos.
5. **Privacidad:** verifica no exponer contraseñas Wi-Fi ni tu API Key de Thunderforest.

## 3. Flujo para Pull Requests

1. Haz *fork* o crea una rama descriptiva (`fix/...`, `feat/...`, `docs/...`, `i18n/...`).
2. Mantén los cambios acotados y actualiza **tanto** `docs/es/` como `docs/en/` cuando cambie el comportamiento.
3. Verifica que `pio run` compile sin errores nuevos.
4. Al enviar un PR aceptas licenciar tus aportes bajo **GNU GPL-3.0-or-later**; documenta librerías nuevas en [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).
