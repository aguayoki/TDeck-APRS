#include "UIManager.h"
#include "pin_config.h"
#include "defaults.h"
#include "custom_characters.h"
#include <Wire.h>
#include <SD.h>
#include <cmath>

const char* const UIManager::kQuickBots[4] = {
    "SMSGTE",
    "WXBOT",
    "WHO-IS",
    "ANSRVR"
};

bool UIManager::begin(SemaphoreHandle_t spiMutex, SystemState* state,
                      MessageStore* store, TransportManager* transport,
                      MapManager* maps, ConfigManager* config, AudioManager* audio) {
    _spiMutex = spiMutex;
    _state = state;
    _store = store;
    _transport = transport;
    _maps = maps;
    _config = config;
    _audio = audio;

    memset(_tileCache, 0, sizeof(_tileCache));
    memset(_missingTiles, 0, sizeof(_missingTiles));

    pinMode(TRACKBALL_UP, INPUT_PULLUP);
    pinMode(TRACKBALL_DOWN, INPUT_PULLUP);
    pinMode(TRACKBALL_LEFT, INPUT_PULLUP);
    pinMode(TRACKBALL_RIGHT, INPUT_PULLUP);
    pinMode(TRACKBALL_CLICK, INPUT_PULLUP);

    _prevTbUp = digitalRead(TRACKBALL_UP);
    _prevTbDown = digitalRead(TRACKBALL_DOWN);
    _prevTbLeft = digitalRead(TRACKBALL_LEFT);
    _prevTbRight = digitalRead(TRACKBALL_RIGHT);
    _prevTbClick = digitalRead(TRACKBALL_CLICK);

    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        _tft.init();
        _tft.setRotation(1);
        _tft.setSwapBytes(true);
        _tft.fillScreen(TFT_BLACK);
        xSemaphoreGive(_spiMutex);
    }

    ledcSetup(0, 5000, 8);
    ledcAttachPin(TFT_BL_PIN, 0);
    applyBacklight();

    drawBootStatus(uiStr(_state->uiLang).bootAllocRam, 15, TFT_CYAN);

    for (int i = 0; i < 6; i++) {
        _tileCache[i].tx = -1;
        _tileCache[i].ty = -1;
        _tileCache[i].pixels = (uint16_t*)ps_malloc(256 * 256 * sizeof(uint16_t));
    }

    _canvas.setColorDepth(16);
    _useCanvas = (_canvas.createSprite(320, 240) != nullptr);
    if (_useCanvas) {
        _canvas.setSwapBytes(true);
        _canvas.fillSprite(TFT_BLACK);
    }

    _state->deviceLocked = false;
    _screenAsleep = false;
    _wakeGraceUntilMs = 0;
    _sleepGuardUntilMs = 0;
    _debugViewActive = false;
    _lastActivityMs = millis();
    DebugLog::log(DebugCat::SYS, false, "UI lista (PSRAM OK)");
    return true;
}

void UIManager::drawBootStatus(const char* stepText, uint8_t progressPct, uint16_t accentColor) {
    if (!_state) return;
    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(200)) != pdTRUE) return;

    static bool headerDrawn = false;
    if (!headerDrawn || progressPct <= 15) {
        _tft.fillScreen(TFT_BLACK);
        _tft.drawRoundRect(6, 6, 308, 228, 8, TFT_DARKCYAN);

        _tft.setTextDatum(MC_DATUM);
        _tft.setTextSize(3);
        _tft.setTextColor(TFT_CYAN, TFT_BLACK);
        _tft.drawString(PROJECT_NAME, 160, 46);

        _tft.setTextSize(1);
        _tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        _tft.drawString(PROJECT_WEBSITE, 160, 72);

        int callW = (int)strlen(_state->activeCallsign) * 12;
        int totalW = callW + 6 + 16;
        int startX = 160 - (totalW / 2);

        _tft.setTextDatum(TL_DATUM);
        _tft.setTextSize(2);
        _tft.setTextColor(TFT_WHITE, TFT_BLACK);
        _tft.setCursor(startX, 96);
        _tft.print(_state->activeCallsign);
        drawAprsSymbol(_tft, startX + callW + 6, 97, _state->activeSymbol);

        char verStr[36];
        snprintf(verStr, sizeof(verStr), "v%s", FW_VERSION);
        int verW = (int)strlen(verStr) * 6;
        int pillW = max(verW + 14, 92);
        if (pillW > 284) pillW = 284;
        int pillX = 160 - (pillW / 2);
        int pillY = 119;
        int pillH = 14;
        _tft.fillRoundRect(pillX, pillY, pillW, pillH, 4, 0x1082);
        _tft.drawRoundRect(pillX, pillY, pillW, pillH, 4, TFT_DARKCYAN);
        _tft.setTextDatum(MC_DATUM);
        _tft.setTextSize(1);
        _tft.setTextColor(TFT_CYAN, 0x1082);
        _tft.drawString(verStr, 160, pillY + pillH / 2);

        _tft.setTextDatum(MC_DATUM);
        _tft.setTextSize(1);
        _tft.setTextColor(TFT_DARKGREY, TFT_BLACK);
        float bootFreqMhz = (_state->loraRegionIdx == 3 &&
                             std::isfinite(_state->loraCustomFreqMhz) &&
                             _state->loraCustomFreqMhz >= 420.0f &&
                             _state->loraCustomFreqMhz <= 450.0f)
                                ? _state->loraCustomFreqMhz
                                : _config->getLoRaFreqMhz(_state->loraFreqIdx);
        char bootSub[48];
        snprintf(bootSub, sizeof(bootSub), "%.3f MHz  |  LilyGO T-Deck Plus", bootFreqMhz);
        _tft.drawString(bootSub, 160, 216);
        headerDrawn = true;
    }

    int barX = 30, barY = 142, barW = 260, barH = 14;
    _tft.drawRoundRect(barX, barY, barW, barH, 3, TFT_WHITE);
    int fillW = map(constrain(progressPct, 0, 100), 0, 100, 0, barW - 4);
    if (fillW > 0) {
        _tft.fillRect(barX + 2, barY + 2, fillW, barH - 4, accentColor);
    }

    _tft.fillRect(16, 166, 288, 20, TFT_BLACK);
    _tft.setTextDatum(MC_DATUM);
    _tft.setTextSize(1);
    _tft.setTextColor(accentColor, TFT_BLACK);
    _tft.drawString(stepText, 160, 175);
    _tft.setTextDatum(TL_DATUM);

    xSemaphoreGive(_spiMutex);
}

void UIManager::captureScreenshotToSd() {
    if (!_state->sdMounted || !_spiMutex || !_useCanvas) {
        showToast(uiStr(_state->uiLang).scrNeedSd);
        return;
    }

    uint16_t* rawBuf = (uint16_t*)_canvas.getPointer();
    if (!rawBuf) return;

    char savedName[24] = "";
    bool ok = false;

    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        if (!SD.exists("/screenshots")) {
            SD.mkdir("/screenshots");
        }

        char filePath[40];
        uint16_t idx = 1;
        while (idx < 999) {
            snprintf(filePath, sizeof(filePath), "/screenshots/scr_%04u.bmp", idx);
            if (!SD.exists(filePath)) break;
            idx++;
        }

        File f = SD.open(filePath, FILE_WRITE);
        if (f) {
            const uint32_t w = 320;
            const uint32_t h = 240;
            const uint32_t imgBytes = w * h * 3;
            const uint32_t fileSize = 54 + imgBytes;

            uint8_t hdr[54] = {0};
            hdr[0] = 'B'; hdr[1] = 'M';
            hdr[2] = fileSize & 0xFF; hdr[3] = (fileSize >> 8) & 0xFF;
            hdr[4] = (fileSize >> 16) & 0xFF; hdr[5] = (fileSize >> 24) & 0xFF;
            hdr[10] = 54;
            hdr[14] = 40;
            hdr[18] = w & 0xFF; hdr[19] = (w >> 8) & 0xFF;
            hdr[22] = h & 0xFF; hdr[23] = (h >> 8) & 0xFF;
            hdr[26] = 1;
            hdr[28] = 24;
            hdr[34] = imgBytes & 0xFF; hdr[35] = (imgBytes >> 8) & 0xFF;
            hdr[36] = (imgBytes >> 16) & 0xFF; hdr[37] = (imgBytes >> 24) & 0xFF;
            f.write(hdr, 54);

            uint8_t rowBgr[320 * 3];
            for (int y = (int)h - 1; y >= 0; y--) {
                const uint16_t* line = &rawBuf[y * w];
                for (uint32_t x = 0; x < w; x++) {
                    uint16_t be = line[x];
                    uint16_t rgb565 = (be >> 8) | (be << 8);
                    uint8_t r = ((rgb565 >> 11) & 0x1F) * 255 / 31;
                    uint8_t g = ((rgb565 >> 5) & 0x3F) * 255 / 63;
                    uint8_t b = (rgb565 & 0x1F) * 255 / 31;
                    rowBgr[x * 3 + 0] = b;
                    rowBgr[x * 3 + 1] = g;
                    rowBgr[x * 3 + 2] = r;
                }
                f.write(rowBgr, sizeof(rowBgr));
            }
            f.close();
            snprintf(savedName, sizeof(savedName), "scr_%04u.bmp", idx);
            ok = true;
        }
        xSemaphoreGive(_spiMutex);
    }

    if (ok) {
        if (_audio) _audio->play(TonePattern::TX_CLICK);
        char toast[36];
        snprintf(toast, sizeof(toast), uiStr(_state->uiLang).scrSavedFmt, savedName);
        showToast(toast);
    } else {
        showToast(uiStr(_state->uiLang).scrError);
    }
}

void UIManager::activateSosMode() {
    if (_config->isUnconfiguredCallsign(*_state)) {
        _sosConfirmModal = false;
        showToast(uiStr(_state->uiLang).cfgCallFirst);
        return;
    }
    _state->sosActive = true;
    _sosConfirmModal = false;
    _config->applyOperatingMode(*_state);
    wakeScreen();
    if (_audio) _audio->play(TonePattern::SOS_ALARM);
    _transport->sendPositionBeacon(true, nullptr);
    _debugViewActive = false;
    _currentView = ActiveView::MAIN_TRACKER;
    showToast(uiStr(_state->uiLang).sosActivated);
}

void UIManager::deactivateSosMode() {
    _state->sosActive = false;
    _sosConfirmModal = false;
    _config->applyOperatingMode(*_state);
    _transport->sendPositionBeacon(true, "EMERGENCY CANCELLED - ALL OK");
    if (_audio) _audio->play(TonePattern::TX_CLICK);
    showToast(uiStr(_state->uiLang).sosCancelled);
}

void UIManager::drainKeyboardQueue() {
    // Vacia el FIFO I2C del controlador de teclado (max 16 lecturas para evitar bucles)
    for (int i = 0; i < 16; i++) {
        uint8_t got = Wire.requestFrom((uint8_t)KEYBOARD_I2C_ADDR, (uint8_t)1);
        if (got == 0 || !Wire.available()) break;
        if (Wire.read() == 0) break;
    }
}

void UIManager::applyBacklight() {
    if (_screenAsleep) {
        ledcWrite(0, 0);
    } else {
        uint8_t duty = map(constrain(_state->screenBrightness, 10, 100), 0, 100, 0, 255);
        ledcWrite(0, duty);
    }
}

void UIManager::sleepScreenNow() {
    if (_screenAsleep) return;
    _screenAsleep = true;
    _sleepGuardUntilMs = millis() + 300UL;
    applyBacklight();
    drainKeyboardQueue();
}

void UIManager::wakeScreen() {
    uint32_t now = millis();
    _lastActivityMs = now;
    if (!_screenAsleep) return;

    _screenAsleep = false;
    _wakeGraceUntilMs = now + 400UL;
    drainKeyboardQueue();
    applyBacklight();
    _needsFullRedraw = true;
}

void UIManager::registerActivity() {
    _lastActivityMs = millis();
}

void UIManager::showToast(const char* msg) {
    strncpy(_statusToast, msg, sizeof(_statusToast) - 1);
    _statusToast[sizeof(_statusToast) - 1] = '\0';
    _toastUntilMs = millis() + 2000;
    _needsFullRedraw = true;
}

void UIManager::formatDistance(float km, char* out, size_t len) {
    if (km < 0.0f || km > 20000.0f) {
        snprintf(out, len, "---");
    } else if (km < 10.0f) {
        snprintf(out, len, "%.2fkm", km);
    } else if (km < 100.0f) {
        snprintf(out, len, "%.1fkm", km);
    } else if (km < 1000.0f) {
        snprintf(out, len, "%.0fkm", km);
    } else {
        snprintf(out, len, "%.1fk", km / 1000.0f);
    }
}

const char* UIManager::headingToCardinal(float deg) {
    static const char* dirs[8] = {"N", "NE", "E", "SE", "S", "SO", "O", "NO"};
    if (!std::isfinite(deg)) return "-";
    float norm = fmodf(fmodf(deg, 360.0f) + 360.0f, 360.0f);
    int idx = (int)floorf((norm + 22.5f) / 45.0f) & 7;
    return dirs[idx];
}

const char* UIManager::getOperatingModeName(OperatingMode m) {
    const UiStrings& tr = uiStr(_state ? _state->uiLang : 1);
    switch (m) {
        case OperatingMode::WALK:  return tr.modeWalk;
        case OperatingMode::BIKE:  return tr.modeBike;
        case OperatingMode::DRIVE: return tr.modeDrive;
        case OperatingMode::FIXED: return tr.modeFixed;
        default:                   return tr.modeWalk;
    }
}

void UIManager::cycleOperatingMode(int delta) {
    int next = ((int)_state->operatingMode + delta + 4) % 4;
    _state->operatingMode = (OperatingMode)next;
    _config->applyOperatingMode(*_state);
    if (_maps && _maps->isAutoLayerByMode()) {
        MapLayer targetLyr = _maps->getLayerForMode(_state->operatingMode, _state->mapLayer);
        if (targetLyr != _state->mapLayer) {
            _state->mapLayer = targetLyr;
            clearTileAndMissingCache();
            DebugLog::logf(DebugCat::SYS, false, "Mapa auto -> %s", _maps->getLayerShortName(targetLyr));
        }
    }
    _config->save(*_state);

    char msg[32];
    snprintf(msg, sizeof(msg), uiStr(_state->uiLang).toastModeFmt, getOperatingModeName(_state->operatingMode));
    showToast(msg);
}

void UIManager::applyTransportMode(TransportMode mode) {
    _state->transportMode = mode;

    if (mode == TransportMode::LORA_ONLY) {
        if (!_state->loraEnabled) _transport->setLoraPower(true);
        if (_state->wifiEnabled) _transport->setWifiPower(false);
        showToast(uiStr(_state->uiLang).toastRfOnly);
    } else if (mode == TransportMode::RF_WIFI_MAP) {
        if (!_state->loraEnabled) _transport->setLoraPower(true);
        if (!_state->wifiEnabled) _transport->setWifiPower(true);
        showToast(uiStr(_state->uiLang).toastHybRfMap);
    } else if (mode == TransportMode::AUTO_HYBRID) {
        if (!_state->loraEnabled) _transport->setLoraPower(true);
        if (!_state->wifiEnabled) _transport->setWifiPower(true);
        showToast(uiStr(_state->uiLang).toastHybrid);
    } else {
        if (!_state->wifiEnabled) _transport->setWifiPower(true);
        showToast(_state->loraEnabled ? uiStr(_state->uiLang).toastIsLoraOn : uiStr(_state->uiLang).toastIsLoraSleep);
    }

    _config->save(*_state);
    _needsFullRedraw = true;
}

void UIManager::cycleTransportMode() {
    TransportMode next = TransportMode::LORA_ONLY;
    if (_state->transportMode == TransportMode::LORA_ONLY) {
        next = TransportMode::RF_WIFI_MAP;
    } else if (_state->transportMode == TransportMode::RF_WIFI_MAP) {
        next = TransportMode::AUTO_HYBRID;
    } else if (_state->transportMode == TransportMode::AUTO_HYBRID) {
        next = TransportMode::WIFI_IS;
    } else {
        next = TransportMode::LORA_ONLY;
    }
    if (_audio) _audio->play(TonePattern::TX_CLICK);
    applyTransportMode(next);
}

void UIManager::update() {
    pollKeyboard();
    pollTrackball();
    pollTouch();

    if (_state->hasNewIncomingMsg) {
        _state->hasNewIncomingMsg = false;
        if (!_debugViewActive && _currentView == ActiveView::MESSAGING) {
            uint16_t cleared = _store->markPeerRead(_chatPeer);
            if (_state->unreadMessages >= cleared) _state->unreadMessages -= cleared;
            else _state->unreadMessages = 0;
        }
        _needsFullRedraw = true;
    }

    if (_state->mapTileUpdated) {
        _state->mapTileUpdated = false;
        clearTileAndMissingCache();
        if (!_debugViewActive && _currentView == ActiveView::TACTICAL_MAP) {
            _needsFullRedraw = true;
        }
    }

    _state->mapViewActive = (!_debugViewActive && _currentView == ActiveView::TACTICAL_MAP);

    uint32_t now = millis();

    // Auto-retorno de 30 s a portada desde menus estaticos sin edicion ni modales abiertos
    bool inStaticMenu = !_debugViewActive &&
                        !_sosConfirmModal && !_stationActionModal &&
                        !_wifiScanModal && !_newChatModal &&
                        ((_currentView == ActiveView::MENU_SCREEN) ||
                         (_currentView == ActiveView::SETTINGS && !_editingSetting && !_editingSelector));
    if (!_screenAsleep && inStaticMenu && (now - _lastActivityMs >= kMenuAutoReturnMs)) {
        _currentView = ActiveView::MAIN_TRACKER;
        _needsFullRedraw = true;
    }

    if (!_screenAsleep && !_state->externalPower && !_state->sosActive && _state->screenTimeoutSec > 0) {
        if ((now - _lastActivityMs) >= ((uint32_t)_state->screenTimeoutSec * 1000UL)) {
            sleepScreenNow();
            return;
        }
    }

    if (_screenAsleep) return;

    if (_debugViewActive && !_debugPaused) {
        uint32_t ver = DebugLog::getVersion();
        if (ver != _lastDebugVersion) {
            _lastDebugVersion = ver;
            _needsFullRedraw = true;
        }
    }

    bool txAnimating = (_state->txAnimKind != 0) && (now < _state->txAnimUntilMs);
    if (!_needsFullRedraw) {
        if (txAnimating && (now - _lastRenderMs >= 180)) {
            _needsFullRedraw = true;
        } else if (_state->sosActive && (now - _lastRenderMs >= 450)) {
            _needsFullRedraw = true;
        }
    }

    if (_debugViewActive && _needsFullRedraw && (now - _lastRenderMs < 120)) return;
    if (!_needsFullRedraw && (now - _lastRenderMs < 1000)) return;
    _lastRenderMs = now;

    if (!_useCanvas) return;

    uint16_t* rawBuf = (uint16_t*)_canvas.getPointer();
    if (rawBuf) {
        memset(rawBuf, 0, 320 * 240 * sizeof(uint16_t));
    } else {
        _canvas.fillSprite(TFT_BLACK);
    }

    drawTopBar(_canvas);

    if (_debugViewActive) {
        drawDebugView(_canvas);
    } else {
        switch (_currentView) {
            case ActiveView::MAIN_TRACKER: drawMainTrackerView(_canvas); break;
            case ActiveView::MENU_SCREEN:  drawMenuView(_canvas); break;
            case ActiveView::STATION_LIST: drawStationListView(_canvas); break;
            case ActiveView::CHAT_INBOX:   drawChatInboxView(_canvas); break;
            case ActiveView::MESSAGING:    drawMessagingView(_canvas); break;
            case ActiveView::TACTICAL_MAP: drawTacticalMapView(_canvas); break;
            case ActiveView::SETTINGS:     drawSettingsView(_canvas); break;
        }
    }

    if (now < _toastUntilMs && _statusToast[0] != '\0') {
        _canvas.fillRoundRect(36, 104, 248, 28, 6, TFT_NAVY);
        _canvas.drawRoundRect(36, 104, 248, 28, 6, TFT_CYAN);
        _canvas.setTextDatum(MC_DATUM);
        _canvas.setTextSize(1);
        _canvas.setTextColor(TFT_WHITE, TFT_NAVY);
        _canvas.drawString(_statusToast, 160, 118);
        _canvas.setTextDatum(TL_DATUM);
    }

    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(150)) == pdTRUE) {
        _canvas.pushSprite(0, 0);
        _needsFullRedraw = false;
        xSemaphoreGive(_spiMutex);
    }
}

void UIManager::drawAprsSymbol(TFT_eSPI& gfx, int x, int y, char sym) {
    if (sym == '!') {
        gfx.fillTriangle(x + 8, y, x + 1, y + 13, x + 15, y + 13, TFT_RED);
        gfx.setTextDatum(MC_DATUM);
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_WHITE, TFT_RED);
        gfx.drawString("!", x + 8, y + 9);
        gfx.setTextDatum(TL_DATUM);
        return;
    }

    const unsigned char* bmp = runnerSymbol;
    uint16_t color = TFT_GREEN;

    switch (sym) {
        case '[': bmp = runnerSymbol;              color = TFT_GREEN;   break;
        case '>': bmp = carSymbol;                 color = TFT_CYAN;    break;
        case '-': bmp = houseSymbol;               color = TFT_YELLOW;  break;
        case 'j': bmp = jeepSymbol;                color = TFT_CYAN;    break;
        case 'b': bmp = bikeSymbol;                color = TFT_GREEN;   break;
        case '<': bmp = motorcycleSymbol;          color = TFT_ORANGE;  break;
        case 's': bmp = shipSymbol;                color = TFT_CYAN;    break;
        case 'u': bmp = truck18Symbol;             color = TFT_YELLOW;  break;
        case 'R': bmp = recreationalVehicleSymbol; color = TFT_YELLOW;  break;
        case 'v': bmp = vanSymbol;                 color = TFT_CYAN;    break;
        case 'S': bmp = carsateliteSymbol;         color = TFT_MAGENTA; break;
        case ';': bmp = tentSymbol;                color = TFT_GREEN;   break;
        case 'k': bmp = truckSymbol;               color = TFT_YELLOW;  break;
        case 'C': bmp = canoeSymbol;               color = TFT_CYAN;    break;
        case 'a': bmp = ambulanceSymbol;           color = TFT_RED;     break;
        case 'Y': bmp = yatchSymbol;               color = TFT_CYAN;    break;
        case 'O': bmp = baloonSymbol;              color = TFT_MAGENTA; break;
        case '^':
        case '\'': bmp = aircraftSymbol;           color = TFT_WHITE;   break;
        case '=': bmp = trainSymbol;               color = TFT_YELLOW;  break;
        case 'y': bmp = yagiSymbol;                color = TFT_CYAN;    break;
        case 'U': bmp = busSymbol;                 color = TFT_YELLOW;  break;
        case 'p': bmp = dogSymbol;                 color = TFT_ORANGE;  break;
        default:  bmp = runnerSymbol;              color = TFT_GREEN;   break;
    }

    gfx.drawBitmap(x, y, bmp, 16, 14, color);
}

// Dibuja indicador compacto animado dentro de la capsula de transporte (centro ax, interior py+2..py+13)
static void drawCapsuleTxIcon(TFT_eSprite& gfx, int ax, int py, uint8_t kind, uint8_t phase, uint16_t col) {
    if (kind == 1) {
        // Flecha arriba animada (baliza o mensaje saliente)
        int tipY = py + 6 - (int)(phase & 3); // py+6 .. py+3
        gfx.drawFastVLine(ax, tipY, 7, col);
        gfx.drawLine(ax - 3, tipY + 3, ax, tipY, col);
        gfx.drawLine(ax + 3, tipY + 3, ax, tipY, col);
        gfx.drawLine(ax - 2, tipY + 3, ax, tipY + 1, col);
        gfx.drawLine(ax + 2, tipY + 3, ax, tipY + 1, col);
    } else if (kind == 2) {
        // Flecha invertida hacia abajo animada (ACK saliente)
        int tipY = py + 9 + (int)(phase & 3); // py+9 .. py+12
        gfx.drawFastVLine(ax, tipY - 6, 7, col);
        gfx.drawLine(ax - 3, tipY - 3, ax, tipY, col);
        gfx.drawLine(ax + 3, tipY - 3, ax, tipY, col);
        gfx.drawLine(ax - 2, tipY - 3, ax, tipY - 1, col);
        gfx.drawLine(ax + 2, tipY - 3, ax, tipY - 1, col);
    } else {
        // Fallo de transmision (X)
        gfx.drawLine(ax - 3, py + 5, ax + 3, py + 11, col);
        gfx.drawLine(ax - 3, py + 11, ax + 3, py + 5, col);
        gfx.drawLine(ax - 2, py + 5, ax + 3, py + 10, col);
        gfx.drawLine(ax - 2, py + 11, ax + 3, py + 6, col);
    }
}

void UIManager::drawTopBar(TFT_eSprite& gfx) {
    gfx.setTextSize(1);

    // 1. Indicativo + simbolo + indicador MSG + candado
    gfx.setTextDatum(TL_DATUM);
    bool unconf = _config->isUnconfiguredCallsign(*_state);
    gfx.setTextColor((_state->sosActive || unconf) ? TFT_RED : TFT_WHITE, TFT_BLACK);
    gfx.setCursor(3, 8);
    gfx.print(_state->activeCallsign);

    int callW = (int)strlen(_state->activeCallsign) * 6;
    int symX = 3 + callW + 2;
    drawAprsSymbol(gfx, symX, 5, _state->activeSymbol);

    int msgX = symX + 18;
    int msgW = (_state->unreadMessages > 0) ? 28 : 24;
    if (_state->unreadMessages > 0) {
        gfx.fillRoundRect(msgX, 5, msgW, 14, 2, TFT_RED);
        gfx.setTextDatum(MC_DATUM);
        gfx.setTextColor(TFT_WHITE, TFT_RED);
        char mBuf[8];
        uint16_t showUnread = (_state->unreadMessages > 99) ? 99 : _state->unreadMessages;
        snprintf(mBuf, sizeof(mBuf), "M:%u", showUnread);
        gfx.drawString(mBuf, msgX + (msgW / 2), 12);
    } else {
        gfx.drawRoundRect(msgX, 5, msgW, 14, 2, TFT_DARKGREY);
        gfx.setTextDatum(MC_DATUM);
        gfx.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        gfx.drawString("MSG", msgX + (msgW / 2), 12);
    }

    if (_state->deviceLocked) {
        int lockX = msgX + msgW + 4;
        gfx.drawRoundRect(lockX + 2, 5, 6, 6, 3, TFT_ORANGE);
        gfx.fillRoundRect(lockX, 9, 10, 9, 2, TFT_ORANGE);
        gfx.fillRect(lockX + 4, 12, 2, 3, TFT_BLACK);
    }

    uint32_t now = millis();
    uint32_t txStart = _state->txAnimStartMs;
    uint32_t txUntil = _state->txAnimUntilMs;
    uint8_t txKind = _state->txAnimKind;
    uint8_t txChan = _state->txAnimChan;
    bool txActive = (txKind != 0) && (now < txUntil);
    uint8_t txPhase = txActive ? (uint8_t)((now - txStart) / 200UL) : 0;
    bool txFlashHi = txActive && ((txPhase & 1U) == 0);

    // 2. Reloj local (tocar para registrar hora QSO) — en SOS alterna con insignia roja "!SOS!"
    gfx.setTextDatum(MC_DATUM);
    if (_state->sosActive && (((now / 900UL) & 1UL) == 0)) {
        gfx.fillRoundRect(139, 4, 42, 15, 3, TFT_RED);
        gfx.drawRoundRect(139, 4, 42, 15, 3, TFT_WHITE);
        gfx.setTextColor(TFT_WHITE, TFT_RED);
        gfx.drawString("!SOS!", 160, 12);
    } else {
        if (_state->sosActive) {
            gfx.drawRoundRect(139, 4, 42, 15, 3, TFT_RED);
        } else if (_state->qsoActive) {
            gfx.drawRoundRect(139, 4, 42, 15, 3, TFT_CYAN);
        }
        gfx.setTextColor(_state->sosActive ? TFT_YELLOW : (_state->qsoActive ? TFT_CYAN : TFT_YELLOW), TFT_BLACK);
        gfx.drawString(_state->localTimeStr, 160, 12);
    }
    gfx.setTextDatum(TL_DATUM);

    // Layout derecho alineado (320 px): Reloj 139..180 | hueco 17..23 px | GPS ..228 | hueco 4 | Transp. 233..282 | hueco 3 | Bat 286..317
    const int px = 233, py = 4, pw = 50, ph = 16;

    // 3. Minicapsula GPS (Propuesta A: punto fix + satelites + A/M/L, ancho dinamico sin hueco muerto)
    uint8_t showSats = (_state->satellites > 99) ? 99 : _state->satellites;
    bool twoDigitSats = (showSats >= 10);
    const int gy = 4, gh = 16;
    const int gw = twoDigitSats ? 31 : 25;   // 2 dig: 198..228 (17 px al reloj) | 1 dig: 204..228 (23 px)
    const int gx = 228 - gw + 1;
    const int satLitW = twoDigitSats ? 11 : 5;

    bool nmeaActive = (now - _state->lastNmeaMs) < 2500 && _state->nmeaSentences > 0;
    uint16_t posDotCol = _state->gpsValid ? TFT_GREEN :
                         (_state->hasValidPosition ? TFT_CYAN :
                         (nmeaActive ? TFT_YELLOW : TFT_RED));

    char modeChar = 'A';
    uint16_t gBg = 0x0861;
    uint16_t gBd = _state->gpsValid ? 0x04A0 : TFT_DARKGREY;
    uint16_t modeCol = _state->gpsValid ? TFT_GREEN : TFT_LIGHTGREY;
    if (_state->positionMode == PositionMode::MANUAL_FIXED) {
        modeChar = 'M';
        gBg = 0x41C0;
        gBd = TFT_ORANGE;
        modeCol = TFT_YELLOW;
    } else if (_state->positionMode == PositionMode::LAST_GPS) {
        modeChar = 'L';
        gBg = 0x0169;
        gBd = TFT_CYAN;
        modeCol = TFT_CYAN;
    }

    gfx.fillRoundRect(gx, gy, gw, gh, 3, gBg);
    gfx.drawRoundRect(gx, gy, gw, gh, 3, gBd);
    gfx.fillCircle(gx + 5, gy + 8, 2, posDotCol); // gx+3..gx+7 (pad izq 2 px)

    char satStr[4];
    snprintf(satStr, sizeof(satStr), "%u", (unsigned)showSats);
    gfx.setTextColor(TFT_WHITE, gBg);
    gfx.setCursor(gx + 10, gy + 4);               // gap 2 px tras punto; 10..14 (1 dig) o 10..20 (2 dig)
    gfx.print(satStr);

    char modeStr[2] = { modeChar, '\0' };
    gfx.setTextColor(modeCol, gBg);
    gfx.setCursor(gx + 10 + satLitW + 2, gy + 4); // gap 2 px tras sats; pad der 2 px hasta gx+gw-1
    gfx.print(modeStr);

    // 4. Capsula tactil de Modo de Transporte + destello/flecha animada TX/ACK (x=233..282, w=50, h=16)
    int bars = (_state->wifiRssi > -60) ? 3 : (_state->wifiRssi > -75) ? 2 : 1;
    const int arrowCx = px + 38;                  // 35..41 (pad der 7 px)
    const int barsX0 = px + 33;                   // 3 barras en px+33..px+43 (pad der 5 px)

    uint16_t txBg = 0, txBd = 0, txIconCol = TFT_WHITE;
    if (txActive) {
        if (txKind == 3) {
            txBg = txFlashHi ? 0x9000 : 0x4800;
            txBd = txFlashHi ? TFT_WHITE : TFT_RED;
            txIconCol = TFT_WHITE;
        } else if (txChan == 0x01) {
            txBg = txFlashHi ? 0x04E0 : 0x02A0;
            txBd = txFlashHi ? TFT_WHITE : TFT_GREEN;
            txIconCol = txFlashHi ? TFT_WHITE : 0xBFE0;
        } else if (txChan == 0x02) {
            txBg = txFlashHi ? 0x02D5 : 0x0013;
            txBd = txFlashHi ? TFT_WHITE : TFT_CYAN;
            txIconCol = txFlashHi ? TFT_WHITE : TFT_CYAN;
        } else {
            txBg = txFlashHi ? 0x7280 : 0x02F3;
            txBd = txFlashHi ? TFT_WHITE : TFT_YELLOW;
            txIconCol = txFlashHi ? TFT_WHITE : TFT_YELLOW;
        }
        if (_state->sosActive) {
            txBd = txFlashHi ? TFT_WHITE : TFT_RED;
        }
    }

    if (_state->transportMode == TransportMode::LORA_ONLY) {
        uint16_t bgCol = txActive ? txBg : (_state->loraEnabled ? 0x02A0 : 0x8200);
        uint16_t bdCol = txActive ? txBd : (_state->loraEnabled ? TFT_GREEN : TFT_ORANGE);
        uint16_t dtCol = _state->loraEnabled ? TFT_GREEN : TFT_RED;
        gfx.fillRoundRect(px, py, pw, ph, 3, bgCol);
        gfx.drawRoundRect(px, py, pw, ph, 3, bdCol);
        gfx.setTextColor(TFT_WHITE, bgCol);
        if (txActive) {
            gfx.setCursor(px + 8, py + 4);
            gfx.print("RF");
            drawCapsuleTxIcon(gfx, arrowCx, py, txKind, txPhase, txIconCol);
        } else {
            gfx.fillCircle(px + 6, py + 8, 2, dtCol);
            gfx.setCursor(px + 13, py + 4);
            gfx.print(_state->loraEnabled ? "RF ON" : "RF SL");
        }
    } else if (_state->transportMode == TransportMode::WIFI_IS) {
        if (txActive) {
            gfx.fillRoundRect(px, py, pw, ph, 3, txBg);
            gfx.drawRoundRect(px, py, pw, ph, 3, txBd);
            gfx.setTextColor(TFT_WHITE, txBg);
            gfx.setCursor(px + 8, py + 4);
            gfx.print("IS");
            drawCapsuleTxIcon(gfx, arrowCx, py, txKind, txPhase, txIconCol);
        } else if (!_state->wifiEnabled) {
            gfx.fillRoundRect(px, py, pw, ph, 3, 0x4000);
            gfx.drawRoundRect(px, py, pw, ph, 3, TFT_RED);
            gfx.setTextDatum(MC_DATUM);
            gfx.setTextColor(TFT_WHITE, 0x4000);
            gfx.drawString("IS OFF", px + pw / 2, py + ph / 2);
            gfx.setTextDatum(TL_DATUM);
        } else if (!_state->wifiConnected) {
            gfx.fillRoundRect(px, py, pw, ph, 3, 0x2104);
            gfx.drawRoundRect(px, py, pw, ph, 3, TFT_YELLOW);
            gfx.setTextDatum(MC_DATUM);
            gfx.setTextColor(TFT_YELLOW, 0x2104);
            gfx.drawString("IS...", px + pw / 2, py + ph / 2);
            gfx.setTextDatum(TL_DATUM);
        } else {
            uint16_t bgCol = _state->aprsIsConnected ? 0x0013 : 0x2104;
            uint16_t bdCol = _state->aprsIsConnected ? TFT_CYAN : TFT_YELLOW;
            uint16_t barCol = _state->aprsIsConnected ? TFT_CYAN : TFT_YELLOW;
            gfx.fillRoundRect(px, py, pw, ph, 3, bgCol);
            gfx.drawRoundRect(px, py, pw, ph, 3, bdCol);
            gfx.setTextColor(_state->aprsIsConnected ? TFT_WHITE : TFT_YELLOW, bgCol);
            gfx.setCursor(px + 9, py + 4);
            gfx.print("IS");
            for (int b = 0; b < 3; b++) {
                int bh = 4 + b * 3;
                gfx.fillRect(barsX0 + b * 4, py + 12 - bh, 3, bh, (b < bars) ? barCol : TFT_DARKGREY);
            }
        }
    } else if (_state->transportMode == TransportMode::RF_WIFI_MAP) {
        // Modo manual: RF para APRS + Wi-Fi solo para mapas/NTP (sin APRS-IS)
        if (txActive) {
            gfx.fillRoundRect(px, py, pw, ph, 3, txBg);
            gfx.drawRoundRect(px, py, pw, ph, 3, txBd);
            gfx.setTextColor(TFT_WHITE, txBg);
            gfx.setCursor(px + 6, py + 4);
            gfx.print("HRF");
            drawCapsuleTxIcon(gfx, arrowCx, py, txKind, txPhase, txIconCol);
        } else {
            uint16_t bgCol = _state->loraEnabled
                                 ? (_state->wifiConnected ? 0x4012 : 0x280B)
                                 : 0x6006;
            uint16_t bdCol = _state->loraEnabled
                                 ? (_state->wifiConnected ? 0xE3BF : (_state->wifiEnabled ? TFT_YELLOW : TFT_RED))
                                 : TFT_MAGENTA;
            uint16_t wifiDot = _state->wifiConnected ? TFT_CYAN
                                                     : (_state->wifiEnabled ? TFT_YELLOW : TFT_RED);
            gfx.fillRoundRect(px, py, pw, ph, 3, bgCol);
            gfx.drawRoundRect(px, py, pw, ph, 3, bdCol);
            gfx.fillCircle(px + 5, py + 8, 2, wifiDot); // px+3..px+7
            gfx.setTextColor(TFT_WHITE, bgCol);
            if (_state->loraEnabled) {
                gfx.setCursor(px + 10, py + 4);         // px+10..px+44 (gap 2 px tras punto, pad der 4 px)
                gfx.print("HYB RF");
            } else {
                gfx.setTextDatum(MC_DATUM);
                gfx.drawString("HYB!", px + 28, py + ph / 2);
                gfx.setTextDatum(TL_DATUM);
            }
        }
    } else {
        // HYBRID (enrutamiento asimetrico: IS + respaldo RF)
        if (txActive) {
            gfx.fillRoundRect(px, py, pw, ph, 3, txBg);
            gfx.drawRoundRect(px, py, pw, ph, 3, txBd);
            gfx.setTextColor(TFT_WHITE, txBg);
            gfx.setCursor(px + 6, py + 4);
            gfx.print("HYB");
            drawCapsuleTxIcon(gfx, arrowCx, py, txKind, txPhase, txIconCol);
        } else if (_state->wifiConnected) {
            uint16_t bgCol = _state->aprsIsConnected ? 0x02F3 : 0x02A0;
            uint16_t bdCol = _state->aprsIsConnected ? TFT_CYAN : TFT_YELLOW;
            uint16_t barCol = _state->aprsIsConnected ? TFT_CYAN : TFT_YELLOW;
            gfx.fillRoundRect(px, py, pw, ph, 3, bgCol);
            gfx.drawRoundRect(px, py, pw, ph, 3, bdCol);
            gfx.setTextColor(TFT_WHITE, bgCol);
            gfx.setCursor(px + 6, py + 4);
            gfx.print("HYB");
            for (int b = 0; b < 3; b++) {
                int bh = 4 + b * 3;
                gfx.fillRect(barsX0 + b * 4, py + 12 - bh, 3, bh, (b < bars) ? barCol : TFT_DARKGREY);
            }
        } else {
            uint16_t bgCol = _state->loraEnabled ? 0x02A0 : 0x8200;
            uint16_t bdCol = _state->loraEnabled ? TFT_GREEN : TFT_ORANGE;
            gfx.fillRoundRect(px, py, pw, ph, 3, bgCol);
            gfx.drawRoundRect(px, py, pw, ph, 3, bdCol);
            gfx.setTextDatum(MC_DATUM);
            gfx.setTextColor(TFT_WHITE, bgCol);
            gfx.drawString(_state->loraEnabled ? "HYB RF" : "HYB!", px + pw / 2, py + ph / 2);
            gfx.setTextDatum(TL_DATUM);
        }
    }

    // 5. Bateria — x=286..317 (cuerpo 30 px + borne 2 px, margen der 2 px)
    // En USB el ADC mide el riel de carga (~4.7-4.9 V), no la celda Li-Po: mostrar "USB" sobre petroleo (6.88:1)
    int bx = 286, by = 5, bw = 30, bh = 14;
    gfx.drawRect(bx, by, bw, bh, TFT_WHITE);
    gfx.fillRect(bx + bw, by + 4, 2, 6, TFT_WHITE);

    char batStr[8];
    if (_state->externalPower) {
        gfx.fillRect(bx + 2, by + 2, bw - 4, bh - 4, 0x02F3);
        strncpy(batStr, "USB", sizeof(batStr));
    } else {
        uint16_t batCol = (_state->batteryPct > 25) ? 0x03E0 : TFT_RED;
        int fillW = map(constrain(_state->batteryPct, 0, 100), 0, 100, 0, bw - 4);
        if (fillW > 0) {
            gfx.fillRect(bx + 2, by + 2, fillW, bh - 4, batCol);
        }
        snprintf(batStr, sizeof(batStr), "%u%%", (unsigned)constrain(_state->batteryPct, 0, 100));
    }
    gfx.setTextDatum(MC_DATUM);
    gfx.setTextColor(TFT_WHITE);
    gfx.drawString(batStr, bx + bw / 2, by + bh / 2);
    gfx.setTextDatum(TL_DATUM);

    uint16_t divCol = _state->sosActive ? ((((now / 450UL) & 1UL) == 0) ? TFT_RED : TFT_YELLOW)
                                        : (_state->deviceLocked ? TFT_ORANGE : TFT_DARKCYAN);
    gfx.drawFastHLine(0, 23, 320, divCol);
    if (_state->sosActive) {
        gfx.drawFastHLine(0, 22, 320, divCol);
    }
}

void UIManager::drawBottomButtons(TFT_eSprite& gfx, const char* b1, const char* b2, const char* b3, uint16_t b2Color) {
    gfx.fillRoundRect(4, 208, 100, 28, 5, 0x5AEB);
    gfx.fillRoundRect(110, 208, 100, 28, 5, b2Color);
    gfx.fillRoundRect(216, 208, 100, 28, 5, 0x5AEB);

    gfx.setTextDatum(MC_DATUM);
    gfx.setTextSize(2);
    gfx.setTextColor(TFT_WHITE, 0x5AEB);
    gfx.drawString(b1, 54, 222);
    gfx.setTextColor(TFT_WHITE, b2Color);
    gfx.drawString(b2, 160, 222);
    gfx.setTextColor(TFT_WHITE, 0x5AEB);
    gfx.drawString(b3, 266, 222);
    gfx.setTextDatum(TL_DATUM);
}

void UIManager::drawStationActionModal(TFT_eSprite& gfx) {
    gfx.fillRoundRect(10, 74, 300, 88, 8, 0x18E3);
    gfx.drawRoundRect(10, 74, 300, 88, 8, TFT_YELLOW);

    gfx.setTextDatum(MC_DATUM);
    gfx.setTextSize(2);
    gfx.setTextColor(TFT_YELLOW, 0x18E3);
    gfx.drawString(_modalStation.callsign, 160, 91);

    const UiStrings& tr = uiStr(_state->uiLang);
    const char* optLabels[3] = {tr.modalMsg, tr.modalTarget, tr.modalMap};
    uint16_t activeCols[3] = {0x03E0, TFT_DARKCYAN, TFT_PURPLE};

    for (int i = 0; i < 3; i++) {
        int bx = 16 + i * 98;
        bool isChatDisabled = (i == 0 && !_modalStation.canMessage);
        bool isFocused = (!isChatDisabled && _stationActionOption == i);
        uint16_t col = isChatDisabled ? 0x2104 : (isFocused ? activeCols[i] : TFT_DARKGREY);
        uint16_t txtCol = isChatDisabled ? TFT_DARKGREY : TFT_WHITE;
        const char* lbl = isChatDisabled ? tr.modalNoMsg : optLabels[i];

        gfx.fillRoundRect(bx, 112, 92, 40, 5, col);
        if (isFocused) {
            gfx.drawRoundRect(bx, 112, 92, 40, 5, TFT_WHITE);
        } else if (isChatDisabled) {
            gfx.drawRoundRect(bx, 112, 92, 40, 5, 0x4208);
        }
        gfx.setTextSize(1);
        gfx.setTextColor(txtCol, col);
        gfx.drawString(lbl, bx + 46, 132);
    }
    gfx.setTextDatum(TL_DATUM);
}

void UIManager::drawSosConfirmModal(TFT_eSprite& gfx) {
    gfx.fillRoundRect(12, 54, 296, 122, 8, 0x2000);
    gfx.drawRoundRect(12, 54, 296, 122, 8, TFT_RED);

    gfx.setTextDatum(MC_DATUM);
    gfx.setTextSize(2);
    gfx.setTextColor(TFT_RED, 0x2000);
    const UiStrings& tr = uiStr(_state->uiLang);
    gfx.drawString(tr.sosTitle, 160, 74);

    gfx.setTextSize(1);
    gfx.setTextColor(TFT_WHITE, 0x2000);
    gfx.drawString(tr.sosLine1, 160, 95);
    gfx.drawString(tr.sosLine2, 160, 108);

    uint16_t c0 = (_sosConfirmOption == 0) ? 0x5AEB : TFT_DARKGREY;
    uint16_t c1 = (_sosConfirmOption == 1) ? TFT_RED : TFT_MAROON;

    gfx.fillRoundRect(20, 124, 132, 38, 5, c0);
    gfx.fillRoundRect(168, 124, 132, 38, 5, c1);
    if (_sosConfirmOption == 1) {
        gfx.drawRoundRect(168, 124, 132, 38, 5, TFT_WHITE);
    }

    gfx.setTextColor(TFT_WHITE, c0);
    gfx.drawString(tr.sosCancelBtn, 86, 143);
    gfx.setTextColor(TFT_WHITE, c1);
    gfx.drawString(tr.sosConfirmBtn, 234, 143);
    gfx.setTextDatum(TL_DATUM);
}

void UIManager::drawNewChatModal(TFT_eSprite& gfx) {
    gfx.fillRoundRect(20, 26, 280, 178, 8, 0x18E3);
    gfx.drawRoundRect(20, 26, 280, 178, 8, TFT_CYAN);

    gfx.setTextDatum(MC_DATUM);
    gfx.setTextSize(1);
    gfx.setTextColor(TFT_YELLOW, 0x18E3);
    const UiStrings& tr = uiStr(_state->uiLang);
    gfx.drawString(tr.newChatTitle, 160, 35);
    gfx.setTextDatum(TL_DATUM);

    for (int i = 0; i < kNewChatItemCount; i++) {
        int y = 44 + i * 17;
        uint16_t bg = (i == _newChatBotIdx) ? 0x03E0 : 0x1082;
        gfx.fillRoundRect(28, y, 264, 15, 4, bg);
        gfx.setTextSize(1);
        gfx.setCursor(36, y + 4);
        if (i < kQuickBotCount) {
            gfx.setTextColor(TFT_WHITE, bg);
            gfx.print(kQuickBots[i]);
        } else if (i == kCa2rxuPresetIdx || i == kCa3eapPresetIdx) {
            const char* botCall = (i == kCa2rxuPresetIdx) ? "CA2RXU-15" : "CA3EAP-12";
            gfx.setTextColor(TFT_CYAN, bg);
            gfx.printf(tr.newChatBotHelpFmt, botCall);
        } else if (i == kAprsThursdayPresetIdx) {
            gfx.setTextColor(TFT_CYAN, bg);
            gfx.print("* APRSThursday (HOTG -> ANSRVR)");
        } else if (i == kApSpotPresetIdx) {
            gfx.setTextColor(TFT_CYAN, bg);
            gfx.print(tr.newChatApSpot);
        } else {
            gfx.setTextColor(TFT_YELLOW, bg);
            gfx.print(tr.newChatCustom);
        }
    }
}

void UIManager::drawWifiScanModal(TFT_eSprite& gfx) {
    gfx.fillRoundRect(18, 25, 284, 178, 8, 0x18E3);
    gfx.drawRoundRect(18, 25, 284, 178, 8, TFT_CYAN);

    gfx.setTextDatum(MC_DATUM);
    gfx.setTextSize(1);
    gfx.setTextColor(TFT_YELLOW, 0x18E3);
    char hdr[44];
    snprintf(hdr, sizeof(hdr), uiStr(_state->uiLang).wifiModalHdrFmt, _wifiTargetSlot + 1);
    gfx.drawString(hdr, 160, 35);
    gfx.setTextDatum(TL_DATUM);

    for (int i = 0; i < _scannedCount; i++) {
        int y = 48 + i * 23;
        uint16_t bg = (i == _wifiScanRow) ? 0x03E0 : 0x1082;
        gfx.fillRoundRect(26, y, 268, 20, 4, bg);
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_WHITE, bg);
        gfx.setCursor(34, y + 6);
        gfx.printf("%d. %.34s", i + 1, _scannedSsids[i]);
    }
}