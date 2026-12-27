# Contributing & Field-Test Reporting — TDeck-APRS

**English** | [Español](CONTRIBUTING.es.md)

Thank you for helping improve **TDeck-APRS**. Project tracking lives in GitHub **Issues and Milestones**, and all code is licensed under **GNU GPL-3.0-or-later** ([`LICENSE`](LICENSE)).

## 1. Branches & Versioning

* **`main` (`0.2.0-dev`):** closing and stabilizing the **`v0.2.0`** series (`beta.4` (incl. 4-view Web Studio, No-SD UX, `?` bot presets, responsive Settings editor) → browser QA + screenshots → `v0.2.0` stable).
* **`0.3.0-dev` *(separate branch)*:** **Agnostic Activator Mode**, SD firmware updater, and Web Portal.
* **Tags (`vX.Y.Z`, `vX.Y.Z-beta.N`):** `include/defaults.h` must match the tag exactly (enforced by `.github/workflows/release.yml`).
* **`AutoLog` SD + RTC:** automatically enabled in `-dev` and `-beta` builds; disabled in stable and RC builds.

## 2. Reporting Bugs or Field Results

Use the [**Field Test Report (EN)**](https://github.com/aguayoki/TDeck-APRS/issues/new?template=field-report-en.yml) or [**Reporte en terreno (ES)**](https://github.com/aguayoki/TDeck-APRS/issues/new?template=field-report.yml) template and attach the right Milestone (`v0.2.0`, `v0.3.0`, etc.):

1. **Firmware version (`FW`):** exact string from splash or **Debug Log** *(e.g. `v0.2.0-beta.4` or `0.2.0-dev.YYYYMMDD.g...`)*.
2. **Modes & language:** `WALK`/`BIKE`/`DRIVE`/`FIXED`, `RF ONLY`/`HYB RF`/`HYB`/`IS`, `AUTO_PRIO (A)`/`MANUAL_FIXED (M)`/`LAST_GPS (L)`, `uiLang` (`EN`/`ES`), and `beaconFieldsMask`/`EveryN` if beacon-related.
3. **Power & hardware:** battery (`mV` / `%`) or USB-C *(top bar shows `USB` because the ADC reads the charge rail)*, GPS baud (`9600`/`38400`), and MicroSD status.
4. **Logs:** serial capture (`115200 bps`), `/debug/auto_XXXX.log`, `/debug/dbg_XXXX.txt`, or `/debug/crash_last.txt` after unexpected resets.
5. **Privacy:** strip Wi-Fi passwords and Thunderforest API keys before posting.

## 3. Pull Request Workflow

1. Fork or branch descriptively (`fix/...`, `feat/...`, `docs/...`, `i18n/...`).
2. Keep PRs focused and update **both** `docs/en/` and `docs/es/` when behavior changes.
3. Verify `pio run` builds cleanly without new warnings/errors.
4. Submitting a PR agrees to license your contributions under **GNU GPL-3.0-or-later**; document any new third-party dependencies in [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md).
