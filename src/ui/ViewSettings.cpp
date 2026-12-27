#include "UIManager.h"
#include "defaults.h"
#include <WiFi.h>
#include <cmath>

static const char kAvailableSymbols[] = {
    '[', 'b', '>', '-', 'j', '<', 'k', ';', 'y', 'S',
    'v', 'R', 'U', 's', 'C', 'Y', 'O', '^', '=', 'a', 'p'
};

bool UIManager::isEditableTextSetting(int row) const {
    return (row == SET_CALLSIGN ||
            row == SET_COMMENT ||
            row == SET_MAN_GRID ||
            (row >= SET_MAN_LAT && row <= SET_MAN_ALT) ||
            row == SET_LORA_CUSTOM_FREQ ||
            (row >= SET_W1_SSID && row <= SET_W3_PASS) ||
            row == SET_MAP_API_KEY);
}

size_t UIManager::getEditableTextMaxLen(int row) const {
    if (row == SET_CALLSIGN) return 9U;
    if (row == SET_MAN_GRID) return 6U;
    if (row == SET_COMMENT) return (size_t)ConfigManager::getMaxCommentLen(_state->beaconFieldsMask);
    if (row == SET_MAP_API_KEY) return 46U;
    if (row == SET_LORA_CUSTOM_FREQ) return 7U;
    if (row >= SET_MAN_LAT && row <= SET_MAN_ALT) return 11U;
    return 32U;
}

bool UIManager::isActionSetting(int row) const {
    return (row == SET_COPY_GPS || row == SET_WIFI_SCAN || row == SET_SD_SYNC);
}

void UIManager::scanNearbyWifiNetworks() {
    if (!_state->wifiEnabled) {
        _transport->setWifiPower(true);
    }
    showToast(uiStr(_state->uiLang).wifiScanning);

    // Pausa reintentos WiFi.begin() en Core 0 durante el escaneo para evitar WIFI_SCAN_FAILED
    _state->wifiScanInProgress = true;
    if (!_state->wifiConnected) {
        WiFi.disconnect(false);
        delay(80);
    }

    // Ventana de 300 ms/canal para capturar mejor hotspots moviles (ej. iPhone)
    int n = WiFi.scanNetworks(false, false, false, 300);

    struct ScannedNet {
        char ssid[33];
        int32_t rssi;
    };
    ScannedNet found[24];
    int foundCount = 0;

    for (int i = 0; i < n; i++) {
        String s = WiFi.SSID(i);
        s.trim();
        if (s.length() == 0) continue;
        int32_t rssi = WiFi.RSSI(i);

        int existingIdx = -1;
        for (int j = 0; j < foundCount; j++) {
            if (strcmp(found[j].ssid, s.c_str()) == 0) {
                existingIdx = j;
                break;
            }
        }
        if (existingIdx >= 0) {
            if (rssi > found[existingIdx].rssi) found[existingIdx].rssi = rssi;
        } else if (foundCount < 24) {
            strncpy(found[foundCount].ssid, s.c_str(), 32);
            found[foundCount].ssid[32] = '\0';
            found[foundCount].rssi = rssi;
            foundCount++;
        }
    }
    WiFi.scanDelete();
    _state->wifiScanInProgress = false;

    // Ordenar por RSSI descendente para que siempre aparezcan las 6 redes mas fuertes
    for (int i = 0; i < foundCount - 1; i++) {
        for (int j = i + 1; j < foundCount; j++) {
            if (found[j].rssi > found[i].rssi) {
                ScannedNet tmp = found[i];
                found[i] = found[j];
                found[j] = tmp;
            }
        }
    }

    _scannedCount = 0;
    for (int i = 0; i < foundCount && _scannedCount < 6; i++) {
        strncpy(_scannedSsids[_scannedCount], found[i].ssid, 32);
        _scannedSsids[_scannedCount][32] = '\0';
        _scannedCount++;
    }

    DebugLog::logf(DebugCat::IS, (n < 0), "WiFi scan: n=%d (%d unicas)", n, foundCount);

    if (_scannedCount > 0) {
        _wifiScanModal = true;
        _wifiScanRow = 0;
        _wifiTargetSlot = 0;
    } else {
        showToast(uiStr(_state->uiLang).wifiNoneFound);
    }
    _needsFullRedraw = true;
}

void UIManager::startEditingOrActionSetting() {
    if (isEditableTextSetting(_settingsRow)) {
        startEditingSetting();
        return;
    }

    if (_settingsRow == SET_COPY_GPS) {
        if (_state->gpsValid || _state->hasLastGps) {
            _state->manualLat = _state->gpsValid ? _state->lat : _state->lastGpsLat;
            _state->manualLon = _state->gpsValid ? _state->lon : _state->lastGpsLon;
            _state->manualAltM = _state->gpsValid ? _state->altitudeM : _state->lastGpsAltM;
            _config->latLonToMaidenhead(_state->manualLat, _state->manualLon, _state->manualGrid);
            _config->save(*_state);
            showToast(uiStr(_state->uiLang).setGpsCopied);
        } else {
            showToast(uiStr(_state->uiLang).setNoGpsPrev);
        }
        return;
    }

    if (_settingsRow == SET_WIFI_SCAN) {
        scanNearbyWifiNetworks();
        return;
    }

    if (_settingsRow == SET_SD_SYNC) {
        bool imported = _config->syncWithSd(*_state, true);
        bool exported = !imported && _config->exportToSd(*_state);
        if (imported || exported) {
            _maps->loadLayersConfig(_state->sdMounted);
            if (_maps->isAutoLayerByMode()) {
                _state->mapLayer = _maps->getLayerForMode(_state->operatingMode, _state->mapLayer);
            }
            _state->mapLayer = _maps->ensureValidLayer(_state->mapLayer);
            clearTileAndMissingCache();
            showToast(imported ? uiStr(_state->uiLang).setSdImported : uiStr(_state->uiLang).setSdBackedUp);
        } else {
            showToast(uiStr(_state->uiLang).setSdUnavailable);
        }
        _needsFullRedraw = true;
        return;
    }

    _editingSelector = true;
    _needsFullRedraw = true;
}

void UIManager::confirmEditingSelector() {
    if (!_editingSelector) return;
    _editingSelector = false;

    if (_settingsRow == SET_GPS_BAUD) {
        if (_state->gpsBaudMode == 1) {
            _state->gpsBaudRate = 9600;
            Serial1.updateBaudRate(9600);
            while (Serial1.available() > 0) Serial1.read();
        } else if (_state->gpsBaudMode == 2) {
            _state->gpsBaudRate = 38400;
            Serial1.updateBaudRate(38400);
            while (Serial1.available() > 0) Serial1.read();
        }
    }

    if (_settingsRow == SET_TRANSPORT) {
        applyTransportMode(_state->transportMode);
    } else {
        _config->save(*_state);
        showToast(_state->sdMounted ? uiStr(_state->uiLang).setSaved : uiStr(_state->uiLang).setSavedNoSd);
    }
    _needsFullRedraw = true;
}

void UIManager::startEditingSetting() {
    _editingSelector = false;
    _editingSetting = true;
    switch (_settingsRow) {
        case SET_CALLSIGN:    _settingEditBuf = String(_state->baseCallsign); break;
        case SET_COMMENT:     _settingEditBuf = String(_state->aprsComment); break;
        case SET_MAN_GRID:    _settingEditBuf = String(_state->manualGrid); break;
        case SET_MAN_LAT:     _settingEditBuf = String(_state->manualLat, 5); break;
        case SET_MAN_LON:     _settingEditBuf = String(_state->manualLon, 5); break;
        case SET_MAN_ALT:          _settingEditBuf = String((int)round(_state->manualAltM)); break;
        case SET_LORA_CUSTOM_FREQ: _settingEditBuf = String(_state->loraCustomFreqMhz, 3); break;
        case SET_W1_SSID:     _settingEditBuf = String(_state->wifiSsids[0]); break;
        case SET_W1_PASS:     _settingEditBuf = String(_state->wifiPasses[0]); break;
        case SET_W2_SSID:     _settingEditBuf = String(_state->wifiSsids[1]); break;
        case SET_W2_PASS:     _settingEditBuf = String(_state->wifiPasses[1]); break;
        case SET_W3_SSID:     _settingEditBuf = String(_state->wifiSsids[2]); break;
        case SET_W3_PASS:     _settingEditBuf = String(_state->wifiPasses[2]); break;
        case SET_MAP_API_KEY: _settingEditBuf = String(_state->mapApiKey); break;
        default:              _editingSetting = false; break;
    }
    _settingEditCursor = _editingSetting ? _settingEditBuf.length() : 0;
    _needsFullRedraw = true;
}

void UIManager::commitEditingSetting() {
    if (!_editingSetting) return;
    _settingEditBuf.trim();

    switch (_settingsRow) {
        case SET_CALLSIGN:
            _settingEditBuf.toUpperCase();
            if (_settingEditBuf.length() > 0) {
                strncpy(_state->baseCallsign, _settingEditBuf.c_str(), sizeof(_state->baseCallsign) - 1);
                _state->baseCallsign[sizeof(_state->baseCallsign) - 1] = '\0';
                _config->applyOperatingMode(*_state);
            }
            break;
        case SET_COMMENT: {
            uint8_t dynMax = ConfigManager::getMaxCommentLen(_state->beaconFieldsMask);
            bool trimmed = (_settingEditBuf.length() > dynMax);
            if (trimmed) _settingEditBuf = _settingEditBuf.substring(0, dynMax);
            strncpy(_state->aprsComment, _settingEditBuf.c_str(), sizeof(_state->aprsComment) - 1);
            _state->aprsComment[sizeof(_state->aprsComment) - 1] = '\0';
            if (trimmed) {
                char msg[36];
                snprintf(msg, sizeof(msg), uiStr(_state->uiLang).setCmtTrimmedFmt, (unsigned)dynMax);
                _editingSetting = false;
                _settingEditCursor = 0;
                _config->save(*_state);
                showToast(msg);
                _needsFullRedraw = true;
                return;
            }
            break;
        }
        case SET_MAN_GRID: {
            double gLat = 0.0, gLon = 0.0;
            if (_config->maidenheadToLatLon(_settingEditBuf.c_str(), gLat, gLon)) {
                _state->manualLat = gLat;
                _state->manualLon = gLon;
                _config->latLonToMaidenhead(gLat, gLon, _state->manualGrid);
                showToast(uiStr(_state->uiLang).setGridOk);
            } else {
                showToast(uiStr(_state->uiLang).setGridInvalid);
                _editingSetting = false;
                _settingEditCursor = 0;
                _needsFullRedraw = true;
                return;
            }
            break;
        }
        case SET_MAN_LAT: {
            double v = _settingEditBuf.toDouble();
            if (std::isfinite(v) && v >= -90.0 && v <= 90.0) {
                _state->manualLat = v;
                if (fabs(_state->manualLat) > 0.001 || fabs(_state->manualLon) > 0.001) {
                    _config->latLonToMaidenhead(_state->manualLat, _state->manualLon, _state->manualGrid);
                } else {
                    _state->manualGrid[0] = '\0';
                }
            }
            break;
        }
        case SET_MAN_LON: {
            double v = _settingEditBuf.toDouble();
            if (std::isfinite(v) && v >= -180.0 && v <= 180.0) {
                _state->manualLon = v;
                if (fabs(_state->manualLat) > 0.001 || fabs(_state->manualLon) > 0.001) {
                    _config->latLonToMaidenhead(_state->manualLat, _state->manualLon, _state->manualGrid);
                } else {
                    _state->manualGrid[0] = '\0';
                }
            }
            break;
        }
        case SET_MAN_ALT: {
            float v = _settingEditBuf.toFloat();
            if (std::isfinite(v) && v >= -500.0f && v <= 9000.0f) _state->manualAltM = v;
            break;
        }
        case SET_LORA_CUSTOM_FREQ: {
            float v = _settingEditBuf.toFloat();
            if (!std::isfinite(v) || v < 420.0f || v > 450.0f) {
                showToast(uiStr(_state->uiLang).setFreqRangeErr);
                _editingSetting = false;
                _settingEditCursor = 0;
                _needsFullRedraw = true;
                return;
            }
            _state->loraCustomFreqMhz = v;
            _state->loraRegionIdx = 3;
            _state->radioConfigDirty = true;
            _editingSetting = false;
            _config->save(*_state);
            showToast((v < 430.0f || v > 440.0f) ? uiStr(_state->uiLang).setFreqWarnOob : uiStr(_state->uiLang).setFreqSaved);
            _needsFullRedraw = true;
            return;
        }
        case SET_W1_SSID:     strncpy(_state->wifiSsids[0], _settingEditBuf.c_str(), 32); _state->wifiSsids[0][32] = '\0'; break;
        case SET_W1_PASS:     strncpy(_state->wifiPasses[0], _settingEditBuf.c_str(), 32); _state->wifiPasses[0][32] = '\0'; break;
        case SET_W2_SSID:     strncpy(_state->wifiSsids[1], _settingEditBuf.c_str(), 32); _state->wifiSsids[1][32] = '\0'; break;
        case SET_W2_PASS:     strncpy(_state->wifiPasses[1], _settingEditBuf.c_str(), 32); _state->wifiPasses[1][32] = '\0'; break;
        case SET_W3_SSID:     strncpy(_state->wifiSsids[2], _settingEditBuf.c_str(), 32); _state->wifiSsids[2][32] = '\0'; break;
        case SET_W3_PASS:     strncpy(_state->wifiPasses[2], _settingEditBuf.c_str(), 32); _state->wifiPasses[2][32] = '\0'; break;
        case SET_MAP_API_KEY:
            strncpy(_state->mapApiKey, _settingEditBuf.c_str(), 47);
            _state->mapApiKey[47] = '\0';
            clearTileAndMissingCache();
            break;
    }

    _editingSetting = false;
    _settingEditCursor = 0;
    _config->save(*_state);
    showToast(_state->sdMounted ? uiStr(_state->uiLang).setSaved : uiStr(_state->uiLang).setSavedNoSd);

    if (_settingsRow >= SET_W1_SSID && _settingsRow <= SET_W3_PASS && _state->wifiEnabled) {
        _transport->setWifiPower(false);
        _transport->setWifiPower(true);
    }
    _needsFullRedraw = true;
}

void UIManager::cycleSettingValue(int delta) {
    if (_settingsRow >= SET_SSID_WALK && _settingsRow <= SET_SSID_FIXED) {
        int modeIdx = _settingsRow - SET_SSID_WALK;
        int next = ((int)_state->modeSsids[modeIdx] + delta + 16) % 16;
        _state->modeSsids[modeIdx] = (uint8_t)next;
        _config->applyOperatingMode(*_state);
        _needsFullRedraw = true;
        return;
    }

    if (_settingsRow >= SET_SYM_WALK && _settingsRow <= SET_SYM_FIXED) {
        int modeIdx = _settingsRow - SET_SYM_WALK;
        int total = sizeof(kAvailableSymbols);
        int idx = 0;
        for (int i = 0; i < total; i++) {
            if (kAvailableSymbols[i] == _state->modeSymbols[modeIdx]) { idx = i; break; }
        }
        idx = (idx + delta + total) % total;
        _state->modeSymbols[modeIdx] = kAvailableSymbols[idx];
        _config->applyOperatingMode(*_state);
        _needsFullRedraw = true;
        return;
    }

    switch (_settingsRow) {
        case SET_UI_LANG: _state->uiLang = (_state->uiLang == 0) ? 1 : 0; break;
        case SET_BCN_CMT_EVERY: {
            uint8_t cur = (_state->beaconCommentEveryN >= 1 && _state->beaconCommentEveryN <= ConfigManager::kBeaconEveryNMax)
                              ? _state->beaconCommentEveryN : DEFAULT_BEACON_CMT_EVERY_N;
            _state->beaconCommentEveryN = (uint8_t)(((int)cur - 1 + delta + ConfigManager::kBeaconEveryNMax) % ConfigManager::kBeaconEveryNMax + 1);
            break;
        }
        case SET_BCN_CS:      _state->beaconFieldsMask ^= BCN_FLD_COURSE_SPEED; break;
        case SET_BCN_ALT:     _state->beaconFieldsMask ^= BCN_FLD_ALTITUDE; break;
        case SET_BCN_POS_TAG: _state->beaconFieldsMask ^= BCN_FLD_POS_TAG; break;
        case SET_BCN_BAT:     _state->beaconFieldsMask ^= BCN_FLD_BATTERY; break;
        case SET_AUTO_SSID:
            _state->autoSsidByMode = !_state->autoSsidByMode;
            _config->applyOperatingMode(*_state);
            break;
        case SET_POS_MODE: {
            int pm = ((int)_state->positionMode + delta + 3) % 3;
            _state->positionMode = (PositionMode)pm;
            break;
        }
        case SET_POS_AMBIGUITY: {
            int pa = ((int)_state->posAmbiguity + delta + 4) % 4;
            _state->posAmbiguity = (uint8_t)pa;
            break;
        }
        case SET_TRANSPORT: {
            int m = ((int)_state->transportMode + delta + 4) % 4;
            _state->transportMode = (TransportMode)m;
            break;
        }
        case SET_LORA:
            _transport->setLoraPower(!_state->loraEnabled);
            break;
        case SET_LORA_REGION:
            _state->loraRegionIdx = (_state->loraRegionIdx + delta + 4) % 4;
            _state->radioConfigDirty = true;
            break;
        case SET_LORA_FREQ:
            _state->loraFreqIdx = (_state->loraFreqIdx + delta + ConfigManager::kLoRaFreqCount) % ConfigManager::kLoRaFreqCount;
            _state->radioConfigDirty = true;
            break;
        case SET_LORA_POWER:
            _state->loraPowerIdx = (_state->loraPowerIdx + delta + ConfigManager::kLoRaPowerCount) % ConfigManager::kLoRaPowerCount;
            _state->radioConfigDirty = true;
            break;
        case SET_APRS_PATH:
            _state->aprsPathIdx = (_state->aprsPathIdx + delta + ConfigManager::kAprsPathCount) % ConfigManager::kAprsPathCount;
            break;
        case SET_APRS_SERVER:
            _state->aprsIsServerIdx = (_state->aprsIsServerIdx + delta + ConfigManager::kAprsServerCount) % ConfigManager::kAprsServerCount;
            break;
        case SET_WIFI_EN:
            _transport->setWifiPower(!_state->wifiEnabled);
            break;
        case SET_MAP_LAYER:
            _state->mapLayer = _maps->cycleLayer(_state->mapLayer, delta);
            clearTileAndMissingCache();
            break;
        case SET_SMART_BCN:
            _state->smartBeaconing = !_state->smartBeaconing;
            break;
        case SET_SOUND_ALERT: {
            int sa = ((int)_state->soundAlertMode + delta + 3) % 3;
            _state->soundAlertMode = (SoundAlertMode)sa;
            if (_audio && _state->soundAlertMode != SoundAlertMode::MUTE) {
                _audio->play(TonePattern::TX_CLICK);
            }
            break;
        }
        case SET_SCR_TIMEOUT: {
            const uint8_t opts[] = {0, 15, 30, 60, 120};
            int idx = 0;
            for (int i = 0; i < 5; i++) if (opts[i] == _state->screenTimeoutSec) idx = i;
            idx = (idx + delta + 5) % 5;
            _state->screenTimeoutSec = opts[idx];
            break;
        }
        case SET_SCR_BRIGHT: {
            const uint8_t bOpts[] = {25, 50, 75, 100};
            int idx = 2;
            for (int i = 0; i < 4; i++) if (bOpts[i] == _state->screenBrightness) idx = i;
            idx = (idx + delta + 4) % 4;
            _state->screenBrightness = bOpts[idx];
            applyBacklight();
            break;
        }
        case SET_GPS_BAUD: {
            _state->gpsBaudMode = (_state->gpsBaudMode + delta + 3) % 3;
            if (_state->gpsBaudMode == 1) _state->gpsBaudRate = 9600;
            else if (_state->gpsBaudMode == 2) _state->gpsBaudRate = 38400;
            break;
        }
        case SET_UTC_OFFSET: {
            int off = (int)_state->utcOffsetHours + delta;
            if (off < -12) off = 14;
            if (off > 14) off = -12;
            _state->utcOffsetHours = (int8_t)off;
            break;
        }
    }
    _needsFullRedraw = true;
}

void UIManager::drawSettingsView(TFT_eSprite& gfx) {
    const UiStrings& tr = uiStr(_state->uiLang);
    int visibleRows = _editingSetting ? 7 : 9;
    int startRow = max(0, _settingsRow - (visibleRows - 2));
    if (startRow + visibleRows > SET_TOTAL_COUNT) startRow = max(0, SET_TOTAL_COUNT - visibleRows);
    for (int r = 0; r < visibleRows; r++) {
        int idx = startRow + r;
        int y = 25 + r * 18;
        bool isSelRow = (!isEditableTextSetting(idx) && !isActionSetting(idx));
        bool isThisSelEditing = (_editingSelector && idx == _settingsRow && isSelRow);
        uint16_t bg = (idx == _settingsRow) ? (isThisSelEditing ? TFT_DARKCYAN : 0x2965) : TFT_BLACK;
        gfx.fillRect(4, y, 312, 17, bg);
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_WHITE, bg);
        gfx.setCursor(10, y + 5);
        gfx.print(tr.setLabels[idx]);
        if (idx >= SET_SYM_WALK && idx <= SET_SYM_FIXED) {
            char sym = _state->modeSymbols[idx - SET_SYM_WALK];
            drawAprsSymbol(gfx, 185, y + 2, sym);
            gfx.setTextColor(TFT_YELLOW, bg);
            gfx.setCursor(206, y + 5);
            if (isThisSelEditing) gfx.printf("< '%c' >", sym);
            else gfx.printf("'%c'", sym);
            continue;
        }
        char rawVal[32];
        switch (idx) {
            case SET_UI_LANG:     snprintf(rawVal, sizeof(rawVal), "%s", _state->uiLang == 0 ? tr.setLangEs : tr.setLangEn); break;
            case SET_CALLSIGN:    snprintf(rawVal, sizeof(rawVal), "[%s]", _state->baseCallsign); break;
            case SET_AUTO_SSID:   snprintf(rawVal, sizeof(rawVal), "%s", _state->autoSsidByMode ? tr.setByMode : tr.setFixed); break;
            case SET_SSID_WALK:
            case SET_SSID_BIKE:
            case SET_SSID_DRIVE:
            case SET_SSID_FIXED: {
                uint8_t sVal = _state->modeSsids[idx - SET_SSID_WALK];
                if (sVal == 0) snprintf(rawVal, sizeof(rawVal), "%s", tr.setBase0);
                else snprintf(rawVal, sizeof(rawVal), "-%u", (unsigned)sVal);
                break;
            }
            case SET_COMMENT:
                if (strlen(_state->aprsComment) > 20) snprintf(rawVal, sizeof(rawVal), "%.18s..", _state->aprsComment);
                else snprintf(rawVal, sizeof(rawVal), "%.20s", _state->aprsComment);
                break;
            case SET_BCN_CMT_EVERY: {
                uint8_t ev = (_state->beaconCommentEveryN >= 1 && _state->beaconCommentEveryN <= 3) ? _state->beaconCommentEveryN : 3;
                if (ev == 1) snprintf(rawVal, sizeof(rawVal), "%s", tr.setEveryAll);
                else snprintf(rawVal, sizeof(rawVal), tr.setEveryFmt, (unsigned)ev);
                break;
            }
            case SET_BCN_CS:      snprintf(rawVal, sizeof(rawVal), "%s", (_state->beaconFieldsMask & BCN_FLD_COURSE_SPEED) ? "ON" : "OFF"); break;
            case SET_BCN_ALT:     snprintf(rawVal, sizeof(rawVal), "%s", (_state->beaconFieldsMask & BCN_FLD_ALTITUDE) ? "ON" : "OFF"); break;
            case SET_BCN_POS_TAG: snprintf(rawVal, sizeof(rawVal), "%s", (_state->beaconFieldsMask & BCN_FLD_POS_TAG) ? "ON" : "OFF"); break;
            case SET_BCN_BAT:     snprintf(rawVal, sizeof(rawVal), "%s", (_state->beaconFieldsMask & BCN_FLD_BATTERY) ? "ON" : "OFF"); break;
            case SET_POS_MODE:    snprintf(rawVal, sizeof(rawVal), "%s", _state->positionMode == PositionMode::AUTO_PRIO ? tr.posAutoGpsMan : _state->positionMode == PositionMode::LAST_GPS ? tr.posLastGps : tr.posManualFixed); break;
            case SET_POS_AMBIGUITY: snprintf(rawVal, sizeof(rawVal), "%s", _state->posAmbiguity == 0 ? tr.setExact : _state->posAmbiguity == 1 ? "~185m (1)" : _state->posAmbiguity == 2 ? "~1.8km (2)" : "~18km (3)"); break;
            case SET_MAN_GRID:    snprintf(rawVal, sizeof(rawVal), "[%s]", _state->manualGrid[0] ? _state->manualGrid : tr.setUnset); break;
            case SET_MAN_LAT:     snprintf(rawVal, sizeof(rawVal), "[%.5f]", _state->manualLat); break;
            case SET_MAN_LON:     snprintf(rawVal, sizeof(rawVal), "[%.5f]", _state->manualLon); break;
            case SET_MAN_ALT:     snprintf(rawVal, sizeof(rawVal), "[%.0f m]", _state->manualAltM); break;
            case SET_COPY_GPS:    snprintf(rawVal, sizeof(rawVal), "%s", tr.setClickCopy); break;
            case SET_TRANSPORT:   snprintf(rawVal, sizeof(rawVal), "%s", _state->transportMode == TransportMode::LORA_ONLY ? tr.fltRfLong : _state->transportMode == TransportMode::RF_WIFI_MAP ? "HYB RF (MAP)" : _state->transportMode == TransportMode::WIFI_IS ? "APRS-IS" : tr.setHybridWord); break;
            case SET_LORA:        snprintf(rawVal, sizeof(rawVal), "%s", _state->loraEnabled ? "ON" : "SLEEP"); break;
            case SET_LORA_REGION: snprintf(rawVal, sizeof(rawVal), "%s", _state->loraRegionIdx == 0 ? "R1 (EU/AF)" : _state->loraRegionIdx == 1 ? "R2 (Americas)" : _state->loraRegionIdx == 2 ? "R3 (APAC)" : tr.setRegCustom); break;
            case SET_LORA_FREQ:   snprintf(rawVal, sizeof(rawVal), "%s", _config->getLoRaFreqLabel(_state->loraFreqIdx)); break;
            case SET_LORA_CUSTOM_FREQ: snprintf(rawVal, sizeof(rawVal), "[%.3f MHz]", _state->loraCustomFreqMhz); break;
            case SET_LORA_POWER:  snprintf(rawVal, sizeof(rawVal), "%s", tr.setPwrLabels[_state->loraPowerIdx % 4]); break;
            case SET_APRS_PATH:   snprintf(rawVal, sizeof(rawVal), "%s", tr.setPathLabels[_state->aprsPathIdx % 2]); break;
            case SET_APRS_SERVER: snprintf(rawVal, sizeof(rawVal), "%.18s", _config->getAprsIsServer(_state->aprsIsServerIdx)); break;
            case SET_WIFI_EN:
                if (!_state->wifiEnabled) snprintf(rawVal, sizeof(rawVal), "OFF");
                else if (_state->wifiConnected) snprintf(rawVal, sizeof(rawVal), "ON R%u", (unsigned)(_state->activeWifiSlot + 1));
                else snprintf(rawVal, sizeof(rawVal), "%s", tr.setSearching);
                break;
            case SET_WIFI_SCAN:   snprintf(rawVal, sizeof(rawVal), "%s", tr.setScanNets); break;
            case SET_W1_SSID:     snprintf(rawVal, sizeof(rawVal), "[%.16s]", strlen(_state->wifiSsids[0]) ? _state->wifiSsids[0] : tr.setEmpty); break;
            case SET_W1_PASS:     snprintf(rawVal, sizeof(rawVal), "[%s]", strlen(_state->wifiPasses[0]) ? "********" : tr.setEmpty); break;
            case SET_W2_SSID:     snprintf(rawVal, sizeof(rawVal), "[%.16s]", strlen(_state->wifiSsids[1]) ? _state->wifiSsids[1] : tr.setEmpty); break;
            case SET_W2_PASS:     snprintf(rawVal, sizeof(rawVal), "[%s]", strlen(_state->wifiPasses[1]) ? "********" : tr.setEmpty); break;
            case SET_W3_SSID:     snprintf(rawVal, sizeof(rawVal), "[%.16s]", strlen(_state->wifiSsids[2]) ? _state->wifiSsids[2] : tr.setEmpty); break;
            case SET_W3_PASS:     snprintf(rawVal, sizeof(rawVal), "[%s]", strlen(_state->wifiPasses[2]) ? "********" : tr.setEmpty); break;
            case SET_MAP_LAYER:   snprintf(rawVal, sizeof(rawVal), "%s", _maps->getLayerName(_state->mapLayer)); break;
            case SET_MAP_API_KEY: snprintf(rawVal, sizeof(rawVal), "[%s]", strlen(_state->mapApiKey) ? tr.setConfigured : tr.setNoKey); break;
            case SET_SMART_BCN:   snprintf(rawVal, sizeof(rawVal), "%s", _state->smartBeaconing ? tr.setActive : tr.setFixedWord); break;
            case SET_SOUND_ALERT: snprintf(rawVal, sizeof(rawVal), "%s", _state->soundAlertMode == SoundAlertMode::ALL ? tr.setAll : _state->soundAlertMode == SoundAlertMode::MSG_ONLY ? tr.setMsgOnly : tr.setMute); break;
            case SET_SCR_TIMEOUT: if (_state->screenTimeoutSec == 0) snprintf(rawVal, sizeof(rawVal), "%s", tr.setNever); else snprintf(rawVal, sizeof(rawVal), "%ds", _state->screenTimeoutSec); break;
            case SET_SCR_BRIGHT:  snprintf(rawVal, sizeof(rawVal), "%d%%", _state->screenBrightness); break;
            case SET_GPS_BAUD:    snprintf(rawVal, sizeof(rawVal), "%s %lu", _state->gpsBaudMode == 0 ? tr.setAuto : tr.setFixedWord, (unsigned long)_state->gpsBaudRate); break;
            case SET_UTC_OFFSET:  snprintf(rawVal, sizeof(rawVal), "UTC %+d", _state->utcOffsetHours); break;
            case SET_SD_SYNC:     snprintf(rawVal, sizeof(rawVal), "%s", _state->sdMounted ? "[tdeck.json]" : tr.setSdNoCard); break;
            default:              rawVal[0] = '\0'; break;
        }
        char val[40];
        if (isThisSelEditing) snprintf(val, sizeof(val), "< %s >", rawVal);
        else snprintf(val, sizeof(val), "%s", rawVal);
        bool isInactiveRow = ((idx >= SET_SSID_WALK && idx <= SET_SSID_FIXED && !_state->autoSsidByMode) ||
                              (idx == SET_LORA_CUSTOM_FREQ && _state->loraRegionIdx != 3) ||
                              (idx == SET_LORA_FREQ && _state->loraRegionIdx == 3) || (idx == SET_SD_SYNC && !_state->sdMounted)) && !isThisSelEditing;
        uint16_t valCol = (idx == SET_LORA && !_state->loraEnabled && !isThisSelEditing) ? TFT_ORANGE
                        : (isInactiveRow ? TFT_DARKGREY : TFT_YELLOW);
        gfx.setTextColor(valCol, bg);
        gfx.setCursor(164, y + 5);
        gfx.print(val);
    }
    if (_editingSetting) {
        size_t maxLen = getEditableTextMaxLen(_settingsRow);
        size_t curLen = _settingEditBuf.length();
        size_t cCur = (_settingEditCursor <= curLen) ? _settingEditCursor : curLen;
        bool isOver = (curLen > maxLen);
        size_t rem = (curLen < maxLen) ? (maxLen - curLen) : 0U;
        bool isWarn = (!isOver && rem > 0 && rem <= 10 && maxLen >= 20);
        uint16_t boxBorder = (isOver || rem == 0) ? TFT_RED : (isWarn ? TFT_YELLOW : TFT_CYAN);

        gfx.fillRoundRect(4, 154, 312, 48, 5, 0x18E3);
        gfx.drawRoundRect(4, 154, 312, 48, 5, boxBorder);
        if (isOver || rem == 0) {
            gfx.drawRoundRect(5, 155, 310, 46, 4, TFT_RED);
        }

        gfx.setTextSize(1);
        gfx.setTextColor(TFT_CYAN, 0x18E3);
        gfx.setCursor(10, 159);
        gfx.printf(tr.setEditingFmt, tr.setLabels[_settingsRow]);

        char cntBuf[24];
        if (isOver) {
            snprintf(cntBuf, sizeof(cntBuf), "%u/%u (+%u)",
                     (unsigned)curLen, (unsigned)maxLen, (unsigned)(curLen - maxLen));
        } else {
            snprintf(cntBuf, sizeof(cntBuf), tr.msgCntFmt,
                     (unsigned)curLen, (unsigned)maxLen, (unsigned)rem);
        }
        uint16_t pillBg = (isOver || rem == 0) ? TFT_RED : (isWarn ? 0x4100 : 0x1082);
        uint16_t pillBd = (isOver || rem == 0) ? TFT_WHITE : (isWarn ? TFT_YELLOW : TFT_DARKCYAN);
        uint16_t pillTx = (isOver || rem == 0) ? TFT_WHITE : (isWarn ? TFT_YELLOW : TFT_LIGHTGREY);
        int pillW = (int)strlen(cntBuf) * 6 + 10;
        int pillX = 311 - pillW;
        gfx.fillRoundRect(pillX, 157, pillW, 13, 3, pillBg);
        gfx.drawRoundRect(pillX, 157, pillW, 13, 3, pillBd);
        gfx.setTextDatum(MC_DATUM);
        gfx.setTextColor(pillTx, pillBg);
        gfx.drawString(cntBuf, pillX + pillW / 2, 163);
        gfx.setTextDatum(TL_DATUM);

        gfx.drawFastHLine(8, 172, 304, 0x2965);
        gfx.setTextColor(TFT_WHITE, 0x18E3);
        if (curLen <= kComposeSize2MaxChars) {
            gfx.setTextSize(2);
            if (curLen > 0) {
                gfx.setCursor(8, 179);
                gfx.print(_settingEditBuf);
            }
            int curX = 8 + (int)cCur * 12 - 1;
            gfx.drawFastVLine(curX, 178, 17, TFT_CYAN);
        } else {
            gfx.setTextSize(1);
            size_t outStart[2], outEnd[2];
            int lineCount = computeComposeSpans(_settingEditBuf, kComposeCharsPerLine, outStart, outEnd);
            if (lineCount == 1) {
                if (outEnd[0] > outStart[0]) {
                    gfx.setCursor(8, 183);
                    gfx.print(_settingEditBuf.substring((unsigned int)outStart[0], (unsigned int)outEnd[0]));
                }
                size_t curCol = cCur - outStart[0];
                if (curCol > kComposeCharsPerLine) curCol = kComposeCharsPerLine;
                int curX = 8 + (int)curCol * 6 - 1;
                gfx.drawFastVLine(curX, 182, 10, TFT_CYAN);
            } else {
                if (outEnd[0] > outStart[0]) {
                    gfx.setCursor(8, 176);
                    gfx.print(_settingEditBuf.substring((unsigned int)outStart[0], (unsigned int)outEnd[0]));
                }
                if (outEnd[1] > outStart[1]) {
                    gfx.setCursor(8, 188);
                    gfx.print(_settingEditBuf.substring((unsigned int)outStart[1], (unsigned int)outEnd[1]));
                }
                bool isSpaceBreak = (outStart[1] > outEnd[0]);
                size_t curRow = 0;
                size_t curCol = cCur;
                if (isSpaceBreak ? (cCur <= outEnd[0]) : (cCur < outEnd[0])) {
                    curRow = 0;
                    curCol = cCur - outStart[0];
                } else {
                    curRow = 1;
                    curCol = (cCur >= outStart[1]) ? (cCur - outStart[1]) : 0;
                }
                if (curCol > kComposeCharsPerLine) curCol = kComposeCharsPerLine;
                int curX = 8 + (int)curCol * 6 - 1;
                int curY = (curRow == 0) ? 175 : 187;
                gfx.drawFastVLine(curX, curY, 10, TFT_CYAN);
            }
        }
    } else if (_editingSelector) {
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_CYAN, TFT_BLACK);
        gfx.setCursor(8, 192);
        gfx.print(tr.setSelHint);
    } else {
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_CYAN, TFT_BLACK);
        gfx.setCursor(8, 192);
        if (_state->sdMounted) {
            gfx.printf(tr.setFooterFmt, _state->aprsPasscode, _state->ntpSynced ? "OK" : "--");
        } else {
            gfx.printf(tr.setFooterNoSdFmt, _state->aprsPasscode, _state->ntpSynced ? "OK" : "--");
        }
    }
    if (_wifiScanModal) drawWifiScanModal(gfx);
    if (_editingSetting) drawBottomButtons(gfx, tr.btnCancel, tr.btnSave, tr.btnBack, 0x03E0);
    else if (_editingSelector) drawBottomButtons(gfx, "<", "OK", ">", 0x03E0);
    else drawBottomButtons(gfx, tr.btnEdit, "---", tr.btnBack, 0x2965);
}
