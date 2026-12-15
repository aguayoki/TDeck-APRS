#include "UIManager.h"
#include <WiFi.h>
#include <cmath>

static const char kAvailableSymbols[] = {
    '[', 'b', '>', '-', 'j', '<', 'k', ';', 'y', 'S',
    'v', 'R', 'U', 's', 'C', 'Y', 'O', '^', '=', 'a', 'p'
};

void UIManager::scanNearbyWifiNetworks() {
    if (!_state->wifiEnabled) {
        _transport->setWifiPower(true);
    }
    showToast("Escaneando redes WiFi...");
    int n = WiFi.scanNetworks(false, false, false, 200);
    _scannedCount = 0;
    for (int i = 0; i < n && _scannedCount < 6; i++) {
        String s = WiFi.SSID(i);
        s.trim();
        if (s.length() == 0) continue;
        bool dup = false;
        for (int j = 0; j < _scannedCount; j++) {
            if (strcmp(_scannedSsids[j], s.c_str()) == 0) { dup = true; break; }
        }
        if (!dup) {
            strncpy(_scannedSsids[_scannedCount], s.c_str(), 32);
            _scannedSsids[_scannedCount][32] = '\0';
            _scannedCount++;
        }
    }
    WiFi.scanDelete();

    if (_scannedCount > 0) {
        _wifiScanModal = true;
        _wifiScanRow = 0;
        _wifiTargetSlot = 0;
    } else {
        showToast("No se encontraron redes WiFi");
    }
    _needsFullRedraw = true;
}

void UIManager::startEditingSetting() {
    _editingSetting = true;
    switch (_settingsRow) {
        case SET_CALLSIGN:    _settingEditBuf = String(_state->baseCallsign); break;
        case SET_COMMENT:     _settingEditBuf = String(_state->aprsComment); break;
        case SET_MAN_GRID:    _settingEditBuf = String(_state->manualGrid); break;
        case SET_MAN_LAT:     _settingEditBuf = String(_state->manualLat, 5); break;
        case SET_MAN_LON:     _settingEditBuf = String(_state->manualLon, 5); break;
        case SET_MAN_ALT:     _settingEditBuf = String((int)round(_state->manualAltM)); break;
        case SET_W1_SSID:     _settingEditBuf = String(_state->wifiSsids[0]); break;
        case SET_W1_PASS:     _settingEditBuf = String(_state->wifiPasses[0]); break;
        case SET_W2_SSID:     _settingEditBuf = String(_state->wifiSsids[1]); break;
        case SET_W2_PASS:     _settingEditBuf = String(_state->wifiPasses[1]); break;
        case SET_W3_SSID:     _settingEditBuf = String(_state->wifiSsids[2]); break;
        case SET_W3_PASS:     _settingEditBuf = String(_state->wifiPasses[2]); break;
        case SET_MAP_API_KEY: _settingEditBuf = String(_state->mapApiKey); break;
        default:              _editingSetting = false; break;
    }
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
        case SET_COMMENT:
            strncpy(_state->aprsComment, _settingEditBuf.c_str(), sizeof(_state->aprsComment) - 1);
            _state->aprsComment[sizeof(_state->aprsComment) - 1] = '\0';
            break;
        case SET_MAN_GRID: {
            double gLat = 0.0, gLon = 0.0;
            if (_config->maidenheadToLatLon(_settingEditBuf.c_str(), gLat, gLon)) {
                _state->manualLat = gLat;
                _state->manualLon = gLon;
                _config->latLonToMaidenhead(gLat, gLon, _state->manualGrid);
                showToast("Grid -> Coordenadas OK");
            } else {
                showToast("Grid invalido (ej: FF46qn)");
                _editingSetting = false;
                _needsFullRedraw = true;
                return;
            }
            break;
        }
        case SET_MAN_LAT: {
            double v = _settingEditBuf.toDouble();
            if (v >= -90.0 && v <= 90.0) {
                _state->manualLat = v;
                _config->latLonToMaidenhead(_state->manualLat, _state->manualLon, _state->manualGrid);
            }
            break;
        }
        case SET_MAN_LON: {
            double v = _settingEditBuf.toDouble();
            if (v >= -180.0 && v <= 180.0) {
                _state->manualLon = v;
                _config->latLonToMaidenhead(_state->manualLat, _state->manualLon, _state->manualGrid);
            }
            break;
        }
        case SET_MAN_ALT: {
            float v = _settingEditBuf.toFloat();
            if (v >= -500.0f && v <= 9000.0f) _state->manualAltM = v;
            break;
        }
        case SET_W1_SSID:     strncpy(_state->wifiSsids[0], _settingEditBuf.c_str(), 32); _state->wifiSsids[0][32] = '\0'; break;
        case SET_W1_PASS:     strncpy(_state->wifiPasses[0], _settingEditBuf.c_str(), 32); _state->wifiPasses[0][32] = '\0'; break;
        case SET_W2_SSID:     strncpy(_state->wifiSsids[1], _settingEditBuf.c_str(), 32); _state->wifiSsids[1][32] = '\0'; break;
        case SET_W2_PASS:     strncpy(_state->wifiPasses[1], _settingEditBuf.c_str(), 32); _state->wifiPasses[1][32] = '\0'; break;
        case SET_W3_SSID:     strncpy(_state->wifiSsids[2], _settingEditBuf.c_str(), 32); _state->wifiSsids[2][32] = '\0'; break;
        case SET_W3_PASS:     strncpy(_state->wifiPasses[2], _settingEditBuf.c_str(), 32); _state->wifiPasses[2][32] = '\0'; break;
        case SET_MAP_API_KEY: strncpy(_state->mapApiKey, _settingEditBuf.c_str(), 47); _state->mapApiKey[47] = '\0'; break;
    }

    _editingSetting = false;
    _config->save(*_state);
    showToast("Guardado en NVS y SD");

    if (_settingsRow >= SET_W1_SSID && _settingsRow <= SET_W3_PASS && _state->wifiEnabled) {
        _transport->setWifiPower(false);
        _transport->setWifiPower(true);
    }
    _needsFullRedraw = true;
}

void UIManager::cycleSettingValue(int delta) {
    if (_settingsRow == SET_CALLSIGN || _settingsRow == SET_COMMENT ||
        _settingsRow == SET_MAN_GRID ||
        (_settingsRow >= SET_MAN_LAT && _settingsRow <= SET_MAN_ALT) ||
        (_settingsRow >= SET_W1_SSID && _settingsRow <= SET_W3_PASS) ||
        _settingsRow == SET_MAP_API_KEY) {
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
            showToast("GPS copiado a Manual");
        } else {
            showToast("Sin coordenadas GPS previas");
        }
        return;
    }

    if (_settingsRow == SET_WIFI_SCAN) {
        scanNearbyWifiNetworks();
        return;
    }

    if (_settingsRow == SET_SD_SYNC) {
        if (_config->syncWithSd(*_state, true)) {
            showToast("Importado de /config/tdeck.json");
        } else if (_config->exportToSd(*_state)) {
            showToast("Respaldado en /config/tdeck.json");
        } else {
            showToast("MicroSD no disponible");
        }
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
        _config->save(*_state);
        _needsFullRedraw = true;
        return;
    }

    switch (_settingsRow) {
        case SET_AUTO_SSID:
            _state->autoSsidByMode = !_state->autoSsidByMode;
            _config->applyOperatingMode(*_state);
            break;
        case SET_POS_MODE: {
            int pm = ((int)_state->positionMode + delta + 3) % 3;
            _state->positionMode = (PositionMode)pm;
            break;
        }
        case SET_TRANSPORT: {
            int m = ((int)_state->transportMode + delta + 3) % 3;
            _state->transportMode = (TransportMode)m;
            break;
        }
        case SET_LORA:
            _transport->setLoraPower(!_state->loraEnabled);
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
        case SET_MAP_LAYER: {
            int lyr = ((int)_state->mapLayer + delta + 3) % 3;
            _state->mapLayer = (MapLayer)lyr;
            clearTileAndMissingCache();
            break;
        }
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
            if (_state->gpsBaudMode == 1) {
                _state->gpsBaudRate = 9600;
                Serial1.updateBaudRate(9600);
            } else if (_state->gpsBaudMode == 2) {
                _state->gpsBaudRate = 38400;
                Serial1.updateBaudRate(38400);
            }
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
    _config->save(*_state);
    _needsFullRedraw = true;
}

void UIManager::drawSettingsView(TFT_eSprite& gfx) {
    const char* labels[SET_TOTAL_COUNT] = {
        "Indicativo/SSID",
        "SSID por Modo",
        "Simbolo Caminar",
        "Simbolo Bicicleta",
        "Simbolo Conducir",
        "Simbolo Est. Fija",
        "Comentario APRS",
        "Origen Posicion",
        "Grid Maidenhead",
        "Latitud Manual",
        "Longitud Manual",
        "Altitud Manual",
        "Copiar GPS->Manual",
        "Modo Transporte",
        "Radio LoRa SX1262",
        "Frecuencia UHF",
        "Potencia TX LoRa",
        "Path APRS",
        "Servidor APRS-IS",
        "WiFi Activo",
        "Escanear WiFi",
        "WiFi 1 SSID",
        "WiFi 1 Clave",
        "WiFi 2 SSID",
        "WiFi 2 Clave",
        "WiFi 3 SSID",
        "WiFi 3 Clave",
        "Capa Mapa",
        "API Key Mapas",
        "SmartBeaconing",
        "Alertas Sonoras",
        "Apagado Pantalla",
        "Brillo Pantalla",
        "Baudrate GPS",
        "Huso Horario",
        "Sincronizar SD"
    };

    int visibleRows = _editingSetting ? 7 : 9;
    int startRow = max(0, _settingsRow - (visibleRows - 2));
    if (startRow + visibleRows > SET_TOTAL_COUNT) {
        startRow = max(0, SET_TOTAL_COUNT - visibleRows);
    }

    for (int r = 0; r < visibleRows; r++) {
        int idx = startRow + r;
        int y = 25 + r * 18;
        uint16_t bg = (idx == _settingsRow) ? 0x2965 : TFT_BLACK;
        gfx.fillRect(4, y, 312, 17, bg);

        gfx.setTextSize(1);
        gfx.setTextColor(TFT_WHITE, bg);
        gfx.setCursor(10, y + 5);
        gfx.print(labels[idx]);

        if (idx >= SET_SYM_WALK && idx <= SET_SYM_FIXED) {
            char sym = _state->modeSymbols[idx - SET_SYM_WALK];
            drawAprsSymbol(gfx, 185, y + 2, sym);
            gfx.setTextColor(TFT_YELLOW, bg);
            gfx.setCursor(206, y + 5);
            gfx.printf("< '%c' >", sym);
            continue;
        }

        char val[36];
        switch (idx) {
            case SET_CALLSIGN:    snprintf(val, sizeof(val), "[%s]", _state->baseCallsign); break;
            case SET_AUTO_SSID:   snprintf(val, sizeof(val), "< %s >", _state->autoSsidByMode ? "AUTO -7..-10" : "FIJO"); break;
            case SET_COMMENT:     snprintf(val, sizeof(val), "%.18s", _state->aprsComment); break;
            case SET_POS_MODE:
                snprintf(val, sizeof(val), "< %s >",
                         _state->positionMode == PositionMode::AUTO_PRIO ? "AUTO GPS>MAN" :
                         _state->positionMode == PositionMode::LAST_GPS ? "ULTIMO GPS" : "MANUAL FIJA");
                break;
            case SET_MAN_GRID:    snprintf(val, sizeof(val), "[%s]", _state->manualGrid); break;
            case SET_MAN_LAT:     snprintf(val, sizeof(val), "[%.5f]", _state->manualLat); break;
            case SET_MAN_LON:     snprintf(val, sizeof(val), "[%.5f]", _state->manualLon); break;
            case SET_MAN_ALT:     snprintf(val, sizeof(val), "[%.0f m]", _state->manualAltM); break;
            case SET_COPY_GPS:    snprintf(val, sizeof(val), "[CLICK COPIAR]"); break;
            case SET_TRANSPORT:
                snprintf(val, sizeof(val), "< %s >",
                         _state->transportMode == TransportMode::LORA_ONLY ? "SOLO RF" :
                         _state->transportMode == TransportMode::WIFI_IS ? "APRS-IS" : "HIBRIDO");
                break;
            case SET_LORA:        snprintf(val, sizeof(val), "< %s >", _state->loraEnabled ? "ON" : "SLEEP"); break;
            case SET_LORA_FREQ:   snprintf(val, sizeof(val), "< %s >", _config->getLoRaFreqLabel(_state->loraFreqIdx)); break;
            case SET_LORA_POWER:  snprintf(val, sizeof(val), "< %s >", _config->getLoRaPowerLabel(_state->loraPowerIdx)); break;
            case SET_APRS_PATH:   snprintf(val, sizeof(val), "< %s >", _config->getAprsPathLabel(_state->aprsPathIdx)); break;
            case SET_APRS_SERVER: snprintf(val, sizeof(val), "< %.18s >", _config->getAprsIsServer(_state->aprsIsServerIdx)); break;
            case SET_WIFI_EN:
                if (!_state->wifiEnabled) snprintf(val, sizeof(val), "< OFF >");
                else if (_state->wifiConnected) snprintf(val, sizeof(val), "< ON R%u >", _state->activeWifiSlot);
                else snprintf(val, sizeof(val), "< BUSCANDO >");
                break;
            case SET_WIFI_SCAN:   snprintf(val, sizeof(val), "[BUSCAR REDES]"); break;
            case SET_W1_SSID:     snprintf(val, sizeof(val), "[%.16s]", strlen(_state->wifiSsids[0]) ? _state->wifiSsids[0] : "vacio"); break;
            case SET_W1_PASS:     snprintf(val, sizeof(val), "[%s]", strlen(_state->wifiPasses[0]) ? "********" : "vacio"); break;
            case SET_W2_SSID:     snprintf(val, sizeof(val), "[%.16s]", strlen(_state->wifiSsids[1]) ? _state->wifiSsids[1] : "vacio"); break;
            case SET_W2_PASS:     snprintf(val, sizeof(val), "[%s]", strlen(_state->wifiPasses[1]) ? "********" : "vacio"); break;
            case SET_W3_SSID:     snprintf(val, sizeof(val), "[%.16s]", strlen(_state->wifiSsids[2]) ? _state->wifiSsids[2] : "vacio"); break;
            case SET_W3_PASS:     snprintf(val, sizeof(val), "[%s]", strlen(_state->wifiPasses[2]) ? "********" : "vacio"); break;
            case SET_MAP_LAYER:   snprintf(val, sizeof(val), "< %s >", _maps->getLayerName(_state->mapLayer)); break;
            case SET_MAP_API_KEY: snprintf(val, sizeof(val), "[%s]", strlen(_state->mapApiKey) ? "CONFIGURADA" : "sin clave"); break;
            case SET_SMART_BCN:   snprintf(val, sizeof(val), "< %s >", _state->smartBeaconing ? "ACTIVO" : "FIJO"); break;
            case SET_SOUND_ALERT:
                snprintf(val, sizeof(val), "< %s >",
                         _state->soundAlertMode == SoundAlertMode::ALL ? "TODAS" :
                         _state->soundAlertMode == SoundAlertMode::MSG_ONLY ? "SOLO MSG" : "SILENCIO");
                break;
            case SET_SCR_TIMEOUT:
                if (_state->screenTimeoutSec == 0) snprintf(val, sizeof(val), "< NUNCA >");
                else snprintf(val, sizeof(val), "< %ds >", _state->screenTimeoutSec);
                break;
            case SET_SCR_BRIGHT:  snprintf(val, sizeof(val), "< %d%% >", _state->screenBrightness); break;
            case SET_GPS_BAUD:    snprintf(val, sizeof(val), "< %s %lu >", _state->gpsBaudMode == 0 ? "AUTO" : "FIJO", (unsigned long)_state->gpsBaudRate); break;
            case SET_UTC_OFFSET:  snprintf(val, sizeof(val), "< UTC %+d >", _state->utcOffsetHours); break;
            case SET_SD_SYNC:     snprintf(val, sizeof(val), "[tdeck.json]"); break;
        }

        gfx.setTextColor(TFT_YELLOW, bg);
        gfx.setCursor(164, y + 5);
        gfx.print(val);
    }

    if (_editingSetting) {
        gfx.fillRoundRect(4, 154, 312, 48, 5, 0x18E3);
        gfx.drawRoundRect(4, 154, 312, 48, 5, TFT_CYAN);
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_CYAN, 0x18E3);
        gfx.setCursor(10, 159);
        gfx.printf("Editando %s (Enter = Guardar):", labels[_settingsRow]);

        gfx.setTextSize(2);
        gfx.setTextColor(TFT_WHITE, 0x18E3);
        gfx.setCursor(10, 175);
        String disp = _settingEditBuf;
        if (disp.length() > 23) disp = disp.substring(disp.length() - 23);
        gfx.print(disp + "_");
    } else {
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_CYAN, TFT_BLACK);
        gfx.setCursor(8, 192);
        gfx.printf("Pass:%u | NTP:%s | Luz KB: Alt+B",
                   _state->aprsPasscode, _state->ntpSynced ? "OK" : "--");
    }

    if (_wifiScanModal) {
        drawWifiScanModal(gfx);
    }

    drawBottomButtons(gfx,
                      _editingSetting ? "CANCEL" : "EDITAR",
                      _editingSetting ? "GUARDAR" : "---",
                      "ATRAS",
                      _editingSetting ? 0x03E0 : 0x2965);
}