#include "UIManager.h"
#include "pin_config.h"
#include <Wire.h>

static uint8_t s_touchAddr = 0;
static uint32_t s_lastTouchPollMs = 0;
static uint32_t s_lastTouchProbeMs = 0;
static uint8_t s_touchProbeCount = 0;
static uint8_t s_touchFailStreak = 0;

static bool readGt911Info(uint8_t addr, char* outId, size_t outLen,
                          uint16_t& outFw, uint16_t& outXMax, uint16_t& outYMax,
                          uint8_t& outInitStatus, bool& outHasStatus) {
    outId[0] = '\0';
    outFw = 0;
    outXMax = 0;
    outYMax = 0;
    outInitStatus = 0;
    outHasStatus = false;

    Wire.beginTransmission(addr);
    Wire.write(0x81);
    Wire.write(0x40);
    if (Wire.endTransmission() != 0) return false;

    uint8_t got = Wire.requestFrom(addr, (uint8_t)10);
    if (got < 4) return false;

    uint8_t buf[10] = {0};
    for (uint8_t i = 0; i < got && i < 10; i++) {
        buf[i] = Wire.read();
    }

    size_t pos = 0;
    for (int i = 0; i < 4 && pos + 1 < outLen; i++) {
        unsigned char ch = buf[i];
        if (ch >= 32 && ch <= 126) outId[pos++] = (char)ch;
    }
    outId[pos] = '\0';

    if (got >= 6) {
        outFw = (uint16_t)buf[4] | ((uint16_t)buf[5] << 8);
    }
    if (got >= 10) {
        outXMax = (uint16_t)buf[6] | ((uint16_t)buf[7] << 8);
        outYMax = (uint16_t)buf[8] | ((uint16_t)buf[9] << 8);
    }

    Wire.beginTransmission(addr);
    Wire.write(0x81);
    Wire.write(0x4E);
    if (Wire.endTransmission() == 0 &&
        Wire.requestFrom(addr, (uint8_t)1) == 1 &&
        Wire.available()) {
        outInitStatus = Wire.read();
        outHasStatus = true;
    }

    return true;
}

static bool probeTouchController(uint32_t now) {
    uint32_t retryMs = (s_touchProbeCount < 10) ? 1000UL : 3000UL;
    if (s_lastTouchProbeMs != 0 && (now - s_lastTouchProbeMs < retryMs)) {
        return false;
    }
    s_lastTouchProbeMs = now;
    if (s_touchProbeCount < 255) s_touchProbeCount++;

    const uint8_t candidates[2] = { TOUCH_I2C_ADDR, TOUCH_I2C_ADDR_ALT };
    uint8_t errs[2] = { 0xFF, 0xFF };

    for (uint8_t i = 0; i < 2; i++) {
        uint8_t addr = candidates[i];
        Wire.beginTransmission(addr);
        errs[i] = Wire.endTransmission();
        if (errs[i] != 0) continue;

        char pid[8];
        uint16_t fw = 0, xMax = 0, yMax = 0;
        uint8_t initStatus = 0;
        bool hasStatus = false;
        bool hasInfo = readGt911Info(addr, pid, sizeof(pid), fw, xMax, yMax, initStatus, hasStatus);

        s_touchAddr = addr;
        s_touchFailStreak = 0;

        if (hasInfo && pid[0] != '\0') {
            DebugLog::logf(DebugCat::SYS, false,
                           "Touch OK @0x%02X ID:%s FW:%04X i%u",
                           addr, pid, fw, s_touchProbeCount);
        } else {
            DebugLog::logf(DebugCat::SYS, false,
                           "Touch ACK @0x%02X i%u", addr, s_touchProbeCount);
        }

        if (hasInfo && (xMax > 0 || yMax > 0 || hasStatus)) {
#ifdef TOUCH_INT_PIN
            DebugLog::logf(DebugCat::SYS, false,
                           "Touch %ux%u S:0x%02X I:%d",
                           xMax, yMax, initStatus, digitalRead(TOUCH_INT_PIN));
#else
            DebugLog::logf(DebugCat::SYS, false,
                           "Touch %ux%u S:0x%02X",
                           xMax, yMax, initStatus);
#endif
        }

        // Solo limpia el flag de toque listo si venia pegado en bit 7
        if (hasStatus && (initStatus & 0x80)) {
            Wire.beginTransmission(addr);
            Wire.write(0x81);
            Wire.write(0x4E);
            Wire.write(0x00);
            Wire.endTransmission();
        }
        return true;
    }

    if (s_touchProbeCount == 1 || s_touchProbeCount == 5 || (s_touchProbeCount % 20 == 0)) {
        DebugLog::logf(DebugCat::SYS, true,
                       "Touch NO (e5D:%u e14:%u) i%u",
                       errs[0], errs[1], s_touchProbeCount);
    }
    return false;
}

static const char* getBeaconFailReason(const SystemState* st) {
    const UiStrings& tr = uiStr(st ? st->uiLang : 1);
    if (!st->hasValidPosition) return tr.failNoPos;
    if ((st->transportMode == TransportMode::LORA_ONLY || st->transportMode == TransportMode::RF_WIFI_MAP) && !st->loraEnabled) return tr.failLoraSleep;
    if (st->transportMode == TransportMode::WIFI_IS && !st->aprsIsConnected) return tr.failIsDown;
    if (!st->loraEnabled && !st->aprsIsConnected) return tr.failBothDown;
    return tr.failTxGeneric;
}

static const char* getManualBeaconOkToast(const SystemState* st) {
    const UiStrings& tr = uiStr(st ? st->uiLang : 1);
    if (!st || (st->posSource == PositionSource::GPS_LIVE && st->gpsValid)) return tr.bcnSent;
    return (st->posSource == PositionSource::MANUAL) ? tr.bcnSentMan : tr.bcnSentLgps;
}

void UIManager::toggleGpsManualMode() {
    if (_state->positionMode == PositionMode::MANUAL_FIXED) {
        _state->positionMode = PositionMode::AUTO_PRIO;
        _config->save(*_state);
        showToast(uiStr(_state->uiLang).toastPosAuto);
        _needsFullRedraw = true;
        return;
    }
    if (fabs(_state->manualLat) <= 0.001 && fabs(_state->manualLon) <= 0.001) {
        showToast(uiStr(_state->uiLang).toastSetManualFirst);
        return;
    }
    _state->positionMode = PositionMode::MANUAL_FIXED;
    _config->save(*_state);
    showToast(uiStr(_state->uiLang).toastPosManual);
    _needsFullRedraw = true;
}

void UIManager::activateNewChatItem(int itemIdx) {
    _newChatModal = false;
    if (itemIdx >= 0 && itemIdx < kQuickBotCount) {
        selectChatPeer(kQuickBots[itemIdx]);
        _currentView = ActiveView::MESSAGING;
    } else if (itemIdx == kCa2rxuPresetIdx || itemIdx == kCa3eapPresetIdx) {
        const char* botCall = (itemIdx == kCa2rxuPresetIdx) ? "CA2RXU-15" : "CA3EAP-12";
        selectChatPeer(botCall);
        _composeText = "?";
        _composeCursor = 1;
        _currentView = ActiveView::MESSAGING;
        char toast[36];
        snprintf(toast, sizeof(toast), uiStr(_state->uiLang).presetBotHelpToastFmt, botCall);
        showToast(toast);
    } else if (itemIdx == kAprsThursdayPresetIdx) {
        selectChatPeer("ANSRVR");
        _composeText = "CQ HOTG de ";
        _composeText += _state->activeCallsign;
        _composeText += " 73!";
        _composeCursor = _composeText.length();
        _currentView = ActiveView::MESSAGING;
        showToast(uiStr(_state->uiLang).presetHotgToast);
    } else if (itemIdx == kApSpotPresetIdx) {
        selectChatPeer("APSPOT");
        _composeText = "! POTA REF 146.520 FM";
        _composeCursor = 10; // Justo tras "REF" para editar con Backspace x3
        _currentView = ActiveView::MESSAGING;
        showToast(uiStr(_state->uiLang).presetApSpotToast);
    } else if (itemIdx == kNewChatCustomIdx) {
        startEditingPeer();
    }
}

void UIManager::moveSettingCursorVertical(int dir) {
    size_t curLen = _settingEditBuf.length();
    if (curLen <= kComposeSize2MaxChars) return;
    size_t outStart[2], outEnd[2];
    int lines = computeComposeSpans(_settingEditBuf, kComposeCharsPerLine, outStart, outEnd);
    if (lines < 2) return;
    size_t cCur = (_settingEditCursor <= curLen) ? _settingEditCursor : curLen;
    bool isSpaceBreak = (outStart[1] > outEnd[0]);
    size_t curRow = (isSpaceBreak ? (cCur <= outEnd[0]) : (cCur < outEnd[0])) ? 0U : 1U;
    size_t curCol = (curRow == 0U)
                        ? (cCur - outStart[0])
                        : ((cCur >= outStart[1]) ? (cCur - outStart[1]) : 0U);
    if (dir < 0 && curRow == 1U) {
        size_t row0Len = outEnd[0] - outStart[0];
        _settingEditCursor = outStart[0] + min(curCol, row0Len);
    } else if (dir > 0 && curRow == 0U) {
        size_t row1Len = outEnd[1] - outStart[1];
        _settingEditCursor = outStart[1] + min(curCol, row1Len);
    }
}

void UIManager::pollKeyboard() {
    static uint32_t lastKbPollMs = 0;
    static uint32_t lastLockNoticeMs = 0;
    uint32_t now = millis();
    if (now - lastKbPollMs < 25) return;
    lastKbPollMs = now;

    Wire.requestFrom((uint8_t)KEYBOARD_I2C_ADDR, (uint8_t)1);
    if (Wire.available()) {
        char c = (char)Wire.read();
        if (c != 0) {
            bool inWakeGrace = ((int32_t)(_wakeGraceUntilMs - now) > 0);
            if (_screenAsleep) {
                if ((int32_t)(_sleepGuardUntilMs - now) <= 0) {
                    wakeScreen();
                } else {
                    drainKeyboardQueue();
                }
                return;
            }
            if (inWakeGrace) {
                drainKeyboardQueue();
                return;
            }
            if (_state->deviceLocked) {
                if (now - lastLockNoticeMs > 2000) {
                    lastLockNoticeMs = now;
                    showToast(uiStr(_state->uiLang).lockedToast);
                }
                return;
            }
            registerActivity();
            handleCharInput(c);
        }
    }
}

void UIManager::handleCharInput(char c) {
    if (!_debugViewActive && _currentView == ActiveView::SETTINGS && _editingSetting) {
        static uint32_t lastSettingLimitToastMs = 0;
        bool isFreqRow = (_settingsRow == SET_LORA_CUSTOM_FREQ);
        bool isNumericRow = (_settingsRow >= SET_MAN_LAT && _settingsRow <= SET_MAN_ALT);
        size_t maxLen = getEditableTextMaxLen(_settingsRow);
        if (_settingEditCursor > _settingEditBuf.length()) _settingEditCursor = _settingEditBuf.length();

        if (c == 0x1B) {
            lastSettingLimitToastMs = 0;
            _editingSetting = false;
            _settingEditCursor = 0;
            _needsFullRedraw = true;
        } else if (c == '\r' || c == '\n') {
            lastSettingLimitToastMs = 0;
            commitEditingSetting();
        } else if (c == '\b' || c == 0x7F) {
            lastSettingLimitToastMs = 0;
            if (_settingEditCursor > 0) {
                _settingEditBuf.remove((unsigned int)(_settingEditCursor - 1), 1);
                _settingEditCursor--;
                _needsFullRedraw = true;
            }
        } else {
            bool allowed = false;
            char insChar = c;
            if (isFreqRow) {
                allowed = ((c >= '0' && c <= '9') || c == '.');
            } else if (isNumericRow) {
                allowed = ((c >= '0' && c <= '9') || c == '-' || c == '.');
            } else if (_settingsRow == SET_CALLSIGN) {
                allowed = ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                           (c >= '0' && c <= '9') || c == '-');
                insChar = (char)toupper((unsigned char)c);
            } else {
                allowed = (c >= 32 && c <= 126);
            }
            if (allowed) {
                if (_settingEditBuf.length() < maxLen) {
                    char ins[2] = { insChar, '\0' };
                    _settingEditBuf = _settingEditBuf.substring(0, (unsigned int)_settingEditCursor) +
                                      ins +
                                      _settingEditBuf.substring((unsigned int)_settingEditCursor);
                    _settingEditCursor++;
                    _needsFullRedraw = true;
                } else {
                    uint32_t now = millis();
                    if (lastSettingLimitToastMs == 0 || (now - lastSettingLimitToastMs >= 1500UL)) {
                        lastSettingLimitToastMs = (now == 0) ? 1UL : now;
                        char limMsg[36];
                        snprintf(limMsg, sizeof(limMsg), uiStr(_state->uiLang).setEditLimitFmt, (unsigned)maxLen);
                        showToast(limMsg);
                    }
                }
            }
        }
        return;
    }

    if (!_debugViewActive && _currentView == ActiveView::SETTINGS && _editingSelector) {
        if (c == '\r' || c == '\n' || c == 0x1B) {
            confirmEditingSelector();
        } else if (c == '-' || c == '_' || c == '<' || c == ',') {
            cycleSettingValue(-1);
        } else if (c == '+' || c == '=' || c == '>' || c == '.') {
            cycleSettingValue(1);
        }
        return;
    }

    if (!_debugViewActive && (_currentView == ActiveView::MESSAGING || _currentView == ActiveView::CHAT_INBOX) && _editingPeer) {
        if (_peerCursor > _peerEditBuf.length()) _peerCursor = _peerEditBuf.length();
        if (c == 0x1B) {
            _editingPeer = false;
            _peerCursor = 0;
            _needsFullRedraw = true;
        } else if (c == '\r' || c == '\n' || c == '\t') {
            commitEditingPeer();
        } else if (c == '\b' || c == 0x7F) {
            if (_peerCursor > 0) {
                _peerEditBuf.remove((unsigned int)(_peerCursor - 1), 1);
                _peerCursor--;
                _needsFullRedraw = true;
            }
        } else if (((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
                    (c >= '0' && c <= '9') || c == '-') && _peerEditBuf.length() < 9) {
            char ins[2] = { (char)toupper((unsigned char)c), '\0' };
            _peerEditBuf = _peerEditBuf.substring(0, (unsigned int)_peerCursor) +
                           ins +
                           _peerEditBuf.substring((unsigned int)_peerCursor);
            _peerCursor++;
            _needsFullRedraw = true;
        }
        return;
    }

    if (_debugViewActive) {
        char upChar = (char)toupper(c);
        if (c == 0x1B || upChar == 'D') {
            _debugViewActive = false;
            _currentView = ActiveView::MENU_SCREEN;
        } else if (c == ' ') {
            _debugPaused = !_debugPaused;
            showToast(_debugPaused ? uiStr(_state->uiLang).dbgPausedToast : uiStr(_state->uiLang).dbgLiveToast);
        } else if (upChar == 'F' || c == '\t') {
            _debugFilter = (DebugFilter)(((int)_debugFilter + 1) % 5);
            _debugScrollOffset = 0;
        } else if (upChar == 'C') {
            DebugLog::clear();
            _debugScrollOffset = 0;
            showToast(uiStr(_state->uiLang).dbgCleared);
        } else if (upChar == 'S') {
            saveDebugLogToSd();
        } else if (upChar == 'P') {
            captureScreenshotToSd();
        } else if (upChar == 'W') {
            cycleTransportMode();
        } else if (upChar == 'Z') {
            sleepScreenNow();
        } else if (c >= '1' && c <= '5') {
            _debugViewActive = false;
            if (c == '1') _currentView = ActiveView::MAIN_TRACKER;
            else if (c == '2') _currentView = ActiveView::STATION_LIST;
            else if (c == '3') openChatInbox();
            else if (c == '4') _currentView = ActiveView::TACTICAL_MAP;
            else if (c == '5') _currentView = ActiveView::MENU_SCREEN;
        }
        _needsFullRedraw = true;
        return;
    }

    if (_currentView == ActiveView::SETTINGS && (c == '\r' || c == '\n')) {
        startEditingOrActionSetting();
        return;
    }

    if (_currentView == ActiveView::MESSAGING) {
        static uint32_t lastLimitToastMs = 0;

        if (c == 0x1B) {
            lastLimitToastMs = 0;
            openChatInbox();
            return;
        }
        if (c == '\t') {
            lastLimitToastMs = 0;
            startEditingPeer();
            return;
        }

        if (c == '\r' || c == '\n') {
            lastLimitToastMs = 0;
            sendCurrentMessage();
            return;
        } else if (c == '\b' || c == 0x7F) {
            lastLimitToastMs = 0;
            if (_composeCursor > _composeText.length()) _composeCursor = _composeText.length();
            if (_composeCursor > 0) {
                _composeText.remove((unsigned int)(_composeCursor - 1), 1);
                _composeCursor--;
                _needsFullRedraw = true;
            }
            return;
        } else if (c >= 32 && c <= 126) {
            size_t curLen = _composeText.length();
            if (_composeCursor > curLen) _composeCursor = curLen;
            if (curLen == 0 && c >= '1' && c <= '5') {
                if (c == '1') _currentView = ActiveView::MAIN_TRACKER;
                else if (c == '2') _currentView = ActiveView::STATION_LIST;
                else if (c == '3') openChatInbox();
                else if (c == '4') _currentView = ActiveView::TACTICAL_MAP;
                else if (c == '5') _currentView = ActiveView::MENU_SCREEN;
                _needsFullRedraw = true;
                return;
            }
            if (curLen < kMaxChatMsgLen) {
                char ins[2] = { c, '\0' };
                _composeText = _composeText.substring(0, (unsigned int)_composeCursor) +
                               ins +
                               _composeText.substring((unsigned int)_composeCursor);
                _composeCursor++;
                _needsFullRedraw = true;
            } else {
                uint32_t now = millis();
                if (lastLimitToastMs == 0 || (now - lastLimitToastMs >= 1500UL)) {
                    lastLimitToastMs = (now == 0) ? 1UL : now;
                    char limMsg[36];
                    snprintf(limMsg, sizeof(limMsg), uiStr(_state->uiLang).msgLimitFmt,
                             (unsigned)kMaxChatMsgLen);
                    showToast(limMsg);
                }
            }
            return;
        }
        // Evita que teclas no manejadas en el chat disparen atajos globales (C, Z, H, etc.)
        return;
    }

    if (_currentView == ActiveView::TACTICAL_MAP) {
        char upChar = (char)toupper(c);
        if ((upChar == 'I' || c == '+' || c == '=') && _mapZoom < 16) {
            _mapZoom++;
            _needsFullRedraw = true;
            return;
        } else if ((upChar == 'O' || c == '-' || c == '_') && _mapZoom > 10) {
            _mapZoom--;
            _needsFullRedraw = true;
            return;
        } else if (upChar == 'L') {
            _state->mapLayer = _maps->cycleLayer(_state->mapLayer, 1);
            clearTileAndMissingCache();
            _config->save(*_state);
            showToast(_maps->getLayerName(_state->mapLayer));
            return;
        } else if (c == ' ' || c == '0') {
            _mapPanX = 0;
            _mapPanY = 0;
            _selectedMapCallsign[0] = '\0';
            showToast(uiStr(_state->uiLang).mapCentered);
            return;
        }
    }

    switch (toupper(c)) {
        case '1':
        case 'H':
            _currentView = ActiveView::MAIN_TRACKER;
            _stationActionModal = false;
            _sosConfirmModal = false;
            _wifiScanModal = false;
            _editingSetting = false;
            _settingEditCursor = 0;
            _editingSelector = false;
            _needsFullRedraw = true;
            break;
        case '2':
        case 'L':
            _currentView = ActiveView::STATION_LIST;
            _selectedStationIdx = 0;
            _stationActionModal = false;
            _editingSetting = false;
            _settingEditCursor = 0;
            _editingSelector = false;
            _needsFullRedraw = true;
            break;
        case '3':
        case 'C':
            _editingSetting = false;
            _settingEditCursor = 0;
            _editingSelector = false;
            openChatInbox();
            break;
        case '4':
        case 'M':
            _currentView = ActiveView::TACTICAL_MAP;
            _selectedMapCallsign[0] = '\0';
            _editingSetting = false;
            _settingEditCursor = 0;
            _editingSelector = false;
            _needsFullRedraw = true;
            break;
        case '5':
        case 'S':
            _currentView = ActiveView::MENU_SCREEN;
            _editingSetting = false;
            _settingEditCursor = 0;
            _editingSelector = false;
            _sosConfirmModal = false;
            _wifiScanModal = false;
            _needsFullRedraw = true;
            break;
        case 'D':
            _editingSetting = false;
            _settingEditCursor = 0;
            _editingSelector = false;
            openDebugView();
            break;
        case 'F':
            if (_currentView == ActiveView::MAIN_TRACKER ||
                _currentView == ActiveView::STATION_LIST ||
                _currentView == ActiveView::TACTICAL_MAP) {
                cycleStationFilter(1);
                char fltToast[32];
                snprintf(fltToast, sizeof(fltToast), uiStr(_state->uiLang).toastFilterFmt, getStationFilterLongName());
                showToast(fltToast);
                _needsFullRedraw = true;
            }
            break;
        case 'P':
            captureScreenshotToSd();
            break;
        case 'Q':
            recordQsoStartTime();
            break;
        case 'X':
            if (_state->hasTarget) {
                clearNavigationTarget();
                showToast(uiStr(_state->uiLang).tgtCleared);
            }
            break;
        case 'Z':
            sleepScreenNow();
            break;
        case 'T':
            { uint32_t nowB = millis();
            if (_config->isUnconfiguredCallsign(*_state)) {
                showToast(uiStr(_state->uiLang).cfgCallFirst);
            } else if (_lastManualBeaconMs != 0 && (nowB - _lastManualBeaconMs < 2000UL)) {
                showToast(uiStr(_state->uiLang).bcnCooldown);
            } else if (_transport->sendPositionBeacon()) {
                _lastManualBeaconMs = (nowB == 0) ? 1UL : nowB;
                if (_audio) _audio->play(TonePattern::TX_CLICK);
                showToast(getManualBeaconOkToast(_state));
            } else {
                showToast(getBeaconFailReason(_state));
            } }
            break;
        case 'G':
            toggleGpsManualMode();
            break;
        case 'W':
            cycleTransportMode();
            break;
    }
}

void UIManager::pollTrackball() {
    int up = digitalRead(TRACKBALL_UP);
    int down = digitalRead(TRACKBALL_DOWN);
    int left = digitalRead(TRACKBALL_LEFT);
    int right = digitalRead(TRACKBALL_RIGHT);
    int click = digitalRead(TRACKBALL_CLICK);

    uint32_t now = millis();
    static uint32_t lastMoveMs = 0;
    static uint32_t lastClickMs = 0;
    static uint32_t clickDownMs = 0;
    static bool longPressHandled = false;
    static bool tbClickSeenHigh = false;
    static bool tbWakeSwallow = false;
    static uint32_t lastLockNoticeMs = 0;

    bool inWakeGrace = ((int32_t)(_wakeGraceUntilMs - now) > 0);
    bool canWakeFromSleep = ((int32_t)(_sleepGuardUntilMs - now) <= 0);

    if (click == HIGH) {
        tbClickSeenHigh = true;
    }

    if (click == LOW && tbClickSeenHigh) {
        if (_prevTbClick == HIGH) {
            clickDownMs = now;
            longPressHandled = false;
            if (_screenAsleep || inWakeGrace) {
                tbWakeSwallow = true;
                if (_screenAsleep && canWakeFromSleep) {
                    wakeScreen();
                    inWakeGrace = true;
                }
            }
        } else if (!longPressHandled && !tbWakeSwallow && (now - clickDownMs >= 1500UL)) {
            longPressHandled = true;
            registerActivity();
            _state->deviceLocked = !_state->deviceLocked;
            if (_audio) _audio->play(TonePattern::TX_CLICK);
            showToast(_state->deviceLocked ? uiStr(_state->uiLang).lockedBtn : uiStr(_state->uiLang).unlockedBtn);
            _needsFullRedraw = true;
        }
    }

    bool anyMove = (up != _prevTbUp) || (down != _prevTbDown) ||
                   (left != _prevTbLeft) || (right != _prevTbRight);

    if (_screenAsleep || inWakeGrace || (anyMove && tbWakeSwallow)) {
        if (anyMove && _screenAsleep && canWakeFromSleep) {
            wakeScreen();
            inWakeGrace = true;
        }
        if (click == HIGH && _prevTbClick == LOW && tbWakeSwallow) {
            tbWakeSwallow = false;
            lastClickMs = now;
        }
        _prevTbUp = up;
        _prevTbDown = down;
        _prevTbLeft = left;
        _prevTbRight = right;
        _prevTbClick = click;
        return;
    }

    if (_state->deviceLocked) {
        if (click == HIGH && _prevTbClick == LOW && tbWakeSwallow) {
            tbWakeSwallow = false;
            lastClickMs = now;
        }
        if (anyMove) {
            _prevTbUp = up; _prevTbDown = down;
            _prevTbLeft = left; _prevTbRight = right;
            if (now - lastLockNoticeMs > 2000) {
                lastLockNoticeMs = now;
                showToast(uiStr(_state->uiLang).lockedToast);
            }
        }
        _prevTbClick = click;
        return;
    }

    bool editingTextCursor = !_debugViewActive && !_sosConfirmModal && !_stationActionModal &&
                             !_wifiScanModal && !_newChatModal &&
                             (((_currentView == ActiveView::MESSAGING || _currentView == ActiveView::CHAT_INBOX) && _editingPeer) ||
                              (_currentView == ActiveView::MESSAGING && !_editingPeer) ||
                              (_currentView == ActiveView::SETTINGS && _editingSetting));
    uint32_t horizGapMs = editingTextCursor ? 75UL : 130UL;

    if (left != _prevTbLeft) {
        _prevTbLeft = left;
        if (now - lastMoveMs > horizGapMs) {
            lastMoveMs = now;
            registerActivity();
            if (_debugViewActive) {
                _debugFilter = (DebugFilter)(((int)_debugFilter + 4) % 5);
                _debugScrollOffset = 0;
            } else if (_sosConfirmModal) {
                _sosConfirmOption = 0;
            } else if (_stationActionModal) {
                if (_modalStation.canMessage) {
                    _stationActionOption = (_stationActionOption + 2) % 3;
                } else {
                    _stationActionOption = (_stationActionOption == 2) ? 1 : 2;
                }
            } else if (_wifiScanModal) {
                _wifiTargetSlot = (_wifiTargetSlot + 2) % 3;
            } else if (_newChatModal) {
                if (_newChatBotIdx > 0) _newChatBotIdx--;
            } else {
                switch (_currentView) {
                    case ActiveView::MAIN_TRACKER:
                        if (_state->operatingMode == OperatingMode::BIKE) {
                            _state->bikeShowSpeed = !_state->bikeShowSpeed;
                        }
                        break;
                    case ActiveView::STATION_LIST:
                        cycleStationFilter(-1);
                        break;
                    case ActiveView::CHAT_INBOX:
                        if (_editingPeer) {
                            if (_peerCursor > _peerEditBuf.length()) _peerCursor = _peerEditBuf.length();
                            if (_peerCursor > 0) _peerCursor--;
                        }
                        break;
                    case ActiveView::MESSAGING:
                        if (_editingPeer) {
                            if (_peerCursor > _peerEditBuf.length()) _peerCursor = _peerEditBuf.length();
                            if (_peerCursor > 0) _peerCursor--;
                        } else {
                            if (_composeCursor > _composeText.length()) _composeCursor = _composeText.length();
                            if (_composeCursor > 0) _composeCursor--;
                        }
                        break;
                    case ActiveView::TACTICAL_MAP:
                        _mapPanX -= 64;
                        _selectedMapCallsign[0] = '\0';
                        break;
                    case ActiveView::SETTINGS:
                        if (_editingSetting) {
                            if (_settingEditCursor > _settingEditBuf.length()) _settingEditCursor = _settingEditBuf.length();
                            if (_settingEditCursor > 0) _settingEditCursor--;
                        } else if (_editingSelector) {
                            cycleSettingValue(-1);
                        }
                        break;
                    default: break;
                }
            }
            _needsFullRedraw = true;
        }
    }

    if (right != _prevTbRight) {
        _prevTbRight = right;
        if (now - lastMoveMs > horizGapMs) {
            lastMoveMs = now;
            registerActivity();
            if (_debugViewActive) {
                _debugFilter = (DebugFilter)(((int)_debugFilter + 1) % 5);
                _debugScrollOffset = 0;
            } else if (_sosConfirmModal) {
                _sosConfirmOption = 1;
            } else if (_stationActionModal) {
                if (_modalStation.canMessage) {
                    _stationActionOption = (_stationActionOption + 1) % 3;
                } else {
                    _stationActionOption = (_stationActionOption == 1) ? 2 : 1;
                }
            } else if (_wifiScanModal) {
                _wifiTargetSlot = (_wifiTargetSlot + 1) % 3;
            } else if (_newChatModal) {
                if (_newChatBotIdx < kNewChatCustomIdx) _newChatBotIdx++;
            } else {
                switch (_currentView) {
                    case ActiveView::MAIN_TRACKER:
                        if (_state->operatingMode == OperatingMode::BIKE) {
                            _state->bikeShowSpeed = !_state->bikeShowSpeed;
                        }
                        break;
                    case ActiveView::STATION_LIST:
                        cycleStationFilter(1);
                        break;
                    case ActiveView::CHAT_INBOX:
                        if (_editingPeer) {
                            if (_peerCursor < _peerEditBuf.length()) _peerCursor++;
                        }
                        break;
                    case ActiveView::MESSAGING:
                        if (_editingPeer) {
                            if (_peerCursor < _peerEditBuf.length()) _peerCursor++;
                        } else {
                            if (_composeCursor < _composeText.length()) _composeCursor++;
                        }
                        break;
                    case ActiveView::TACTICAL_MAP:
                        _mapPanX += 64;
                        _selectedMapCallsign[0] = '\0';
                        break;
                    case ActiveView::SETTINGS:
                        if (_editingSetting) {
                            if (_settingEditCursor > _settingEditBuf.length()) _settingEditCursor = _settingEditBuf.length();
                            if (_settingEditCursor < _settingEditBuf.length()) _settingEditCursor++;
                        } else if (_editingSelector) {
                            cycleSettingValue(1);
                        }
                        break;
                    default: break;
                }
            }
            _needsFullRedraw = true;
        }
    }

    if (up != _prevTbUp) {
        _prevTbUp = up;
        if (now - lastMoveMs > 110) {
            lastMoveMs = now;
            registerActivity();
            if (_debugViewActive) {
                size_t total = DebugLog::getFilteredCount(_debugFilter);
                if (total > 0 && _debugScrollOffset + 1 < (int)total) _debugScrollOffset++;
            } else if (_sosConfirmModal) {
                _sosConfirmOption = (_sosConfirmOption + 1) % 2;
            } else if (_stationActionModal) {
                if (_modalStation.canMessage) {
                    _stationActionOption = (_stationActionOption + 2) % 3;
                } else {
                    _stationActionOption = (_stationActionOption == 2) ? 1 : 2;
                }
            } else if (_wifiScanModal) {
                if (_wifiScanRow > 0) _wifiScanRow--;
            } else if (_newChatModal) {
                if (_newChatBotIdx > 0) _newChatBotIdx--;
            } else {
                switch (_currentView) {
                    case ActiveView::MAIN_TRACKER:
                        if (_homeRxIdx > 0) _homeRxIdx--;
                        break;
                    case ActiveView::MENU_SCREEN:
                        if (_menuRow > 0) _menuRow--;
                        break;
                    case ActiveView::STATION_LIST:
                        if (_selectedStationIdx > 0) _selectedStationIdx--;
                        break;
                    case ActiveView::CHAT_INBOX:
                        if (_inboxRow > 0) _inboxRow--;
                        break;
                    case ActiveView::MESSAGING:
                        _chatScrollOffset++;
                        break;
                    case ActiveView::TACTICAL_MAP:
                        _mapPanY -= 64;
                        _selectedMapCallsign[0] = '\0';
                        break;
                    case ActiveView::SETTINGS:
                        if (_editingSetting) moveSettingCursorVertical(-1);
                        else if (!_editingSelector && _settingsRow > 0) _settingsRow--;
                        break;
                    default: break;
                }
            }
            _needsFullRedraw = true;
        }
    }

    if (down != _prevTbDown) {
        _prevTbDown = down;
        if (now - lastMoveMs > 110) {
            lastMoveMs = now;
            registerActivity();
            if (_debugViewActive) {
                if (_debugScrollOffset > 0) _debugScrollOffset--;
            } else if (_sosConfirmModal) {
                _sosConfirmOption = (_sosConfirmOption + 1) % 2;
            } else if (_stationActionModal) {
                if (_modalStation.canMessage) {
                    _stationActionOption = (_stationActionOption + 1) % 3;
                } else {
                    _stationActionOption = (_stationActionOption == 1) ? 2 : 1;
                }
            } else if (_wifiScanModal) {
                if (_wifiScanRow + 1 < _scannedCount) _wifiScanRow++;
            } else if (_newChatModal) {
                if (_newChatBotIdx < kNewChatCustomIdx) _newChatBotIdx++;
            } else {
                switch (_currentView) {
                    case ActiveView::MAIN_TRACKER: {
                        size_t fltCnt = getFilteredStationCount();
                        if (fltCnt > 0 && _homeRxIdx + 1 < (int)fltCnt) _homeRxIdx++;
                        break;
                    }
                    case ActiveView::MENU_SCREEN:
                        if (_menuRow < 5) _menuRow++;
                        break;
                    case ActiveView::STATION_LIST: {
                        size_t fltCnt = getFilteredStationCount();
                        if (fltCnt > 0 && _selectedStationIdx + 1 < (int)fltCnt) _selectedStationIdx++;
                        break;
                    }
                    case ActiveView::CHAT_INBOX:
                        if (_inboxRow + 1 < (int)_store->getConversationCount()) _inboxRow++;
                        break;
                    case ActiveView::MESSAGING:
                        if (_chatScrollOffset > 0) _chatScrollOffset--;
                        break;
                    case ActiveView::TACTICAL_MAP:
                        _mapPanY += 64;
                        _selectedMapCallsign[0] = '\0';
                        break;
                    case ActiveView::SETTINGS:
                        if (_editingSetting) moveSettingCursorVertical(1);
                        else if (!_editingSelector && _settingsRow < (SET_TOTAL_COUNT - 1)) _settingsRow++;
                        break;
                    default: break;
                }
            }
            _needsFullRedraw = true;
        }
    }

    if (click == HIGH && _prevTbClick == LOW) {
        if (tbWakeSwallow) {
            tbWakeSwallow = false;
            lastClickMs = now;
            _prevTbClick = click;
            return;
        }
        if (!longPressHandled && tbClickSeenHigh && (now - lastClickMs > 80)) {
            lastClickMs = now;
            registerActivity();
            if (_debugViewActive) {
                _debugPaused = !_debugPaused;
                showToast(_debugPaused ? uiStr(_state->uiLang).dbgPausedToast : uiStr(_state->uiLang).dbgLiveToast);
            } else if (_sosConfirmModal) {
                if (_sosConfirmOption == 1) activateSosMode();
                else _sosConfirmModal = false;
            } else if (_stationActionModal) {
                executeStationModalAction(_stationActionOption);
            } else if (_wifiScanModal) {
                _wifiScanModal = false;
                if (_wifiScanRow < _scannedCount) {
                    strncpy(_state->wifiSsids[_wifiTargetSlot], _scannedSsids[_wifiScanRow], 32);
                    _state->wifiSsids[_wifiTargetSlot][32] = '\0';
                    _config->save(*_state);
                    _settingsRow = SET_W1_PASS + (_wifiTargetSlot * 2);
                    startEditingSetting();
                }
            } else if (_newChatModal) {
                activateNewChatItem(_newChatBotIdx);
            } else {
                switch (_currentView) {
                    case ActiveView::MAIN_TRACKER: {
                        StationInfo st{};
                        if (getFilteredStation(_homeRxIdx, st)) {
                            openStationModal(st);
                        }
                        break;
                    }
                    case ActiveView::MENU_SCREEN: {
                        if (_menuRow == 0) { _currentView = ActiveView::STATION_LIST; _stationActionModal = false; }
                        else if (_menuRow == 1) { openChatInbox(); }
                        else if (_menuRow == 2) {
                            { uint32_t nowB = millis();
                            if (_config->isUnconfiguredCallsign(*_state)) {
                                showToast(uiStr(_state->uiLang).cfgCallFirst);
                            } else if (_lastManualBeaconMs != 0 && (nowB - _lastManualBeaconMs < 2000UL)) {
                                showToast(uiStr(_state->uiLang).bcnCooldown);
                            } else if (_transport->sendPositionBeacon()) {
                                _lastManualBeaconMs = (nowB == 0) ? 1UL : nowB;
                                if (_audio) _audio->play(TonePattern::TX_CLICK);
                                showToast(getManualBeaconOkToast(_state));
                            } else {
                                showToast(getBeaconFailReason(_state));
                            } }
                        }
                        else if (_menuRow == 3) {
                            _currentView = ActiveView::SETTINGS;
                            _settingsRow = 0;
                            _editingSetting = false;
                            _settingEditCursor = 0;
                            _editingSelector = false;
                        }
                        else if (_menuRow == 4) {
                            if (_state->sosActive) deactivateSosMode();
                            else { _sosConfirmModal = true; _sosConfirmOption = 0; }
                        }
                        else if (_menuRow == 5) { openDebugView(); }
                        break;
                    }
                    case ActiveView::STATION_LIST: {
                        StationInfo st{};
                        if (getFilteredStation(_selectedStationIdx, st)) {
                            openStationModal(st);
                        }
                        break;
                    }
                    case ActiveView::CHAT_INBOX: {
                        if (_editingPeer) {
                            commitEditingPeer();
                        } else {
                            char peer[12], prev[44];
                            uint16_t unread = 0;
                            if (_store->getConversationSummary(_inboxRow, peer, sizeof(peer), prev, sizeof(prev), unread)) {
                                selectChatPeer(peer);
                                _currentView = ActiveView::MESSAGING;
                            } else {
                                _newChatModal = true;
                                _newChatBotIdx = 0;
                            }
                        }
                        break;
                    }
                    case ActiveView::MESSAGING: {
                        if (_editingPeer) commitEditingPeer();
                        else if (_composeText.length() > 0) sendCurrentMessage();
                        else startEditingPeer();
                        break;
                    }
                    case ActiveView::TACTICAL_MAP: {
                        _mapPanX = 0;
                        _mapPanY = 0;
                        _selectedMapCallsign[0] = '\0';
                        showToast(uiStr(_state->uiLang).mapCentered);
                        break;
                    }
                    case ActiveView::SETTINGS: {
                        if (_editingSetting) commitEditingSetting();
                        else if (_editingSelector) confirmEditingSelector();
                        else startEditingOrActionSetting();
                        break;
                    }
                }
            }
            _needsFullRedraw = true;
        }
    }
    _prevTbClick = click;
}

void UIManager::pollTouch() {
    uint32_t now = millis();
    if (now - s_lastTouchPollMs < 15) return;
    s_lastTouchPollMs = now;

    if (s_touchAddr == 0) {
        if (!probeTouchController(now)) return;
    }

    Wire.beginTransmission(s_touchAddr);
    Wire.write(0x81);
    Wire.write(0x4E);
    uint8_t txErr = Wire.endTransmission();
    if (txErr != 0) {
        if (++s_touchFailStreak >= 10) {
            DebugLog::logf(DebugCat::SYS, true,
                           "Touch err%u @0x%02X -> rescan", txErr, s_touchAddr);
            s_touchAddr = 0;
            s_touchFailStreak = 0;
            s_lastTouchProbeMs = now;
        }
        return;
    }

    if (Wire.requestFrom(s_touchAddr, (uint8_t)1) < 1 || !Wire.available()) {
        if (++s_touchFailStreak >= 10) {
            DebugLog::logf(DebugCat::SYS, true,
                           "Touch sin resp @0x%02X -> rescan", s_touchAddr);
            s_touchAddr = 0;
            s_touchFailStreak = 0;
            s_lastTouchProbeMs = now;
        }
        return;
    }

    uint8_t status = Wire.read();
    if (status == 0xFF) {
        if (++s_touchFailStreak >= 10) {
            DebugLog::logf(DebugCat::SYS, true,
                           "Touch 0xFF @0x%02X -> rescan", s_touchAddr);
            s_touchAddr = 0;
            s_touchFailStreak = 0;
            s_lastTouchProbeMs = now;
        }
        return;
    }

    s_touchFailStreak = 0;

    // Sin evento pendiente: no martillar 0x814E = 0x00 sobre el bus compartido
    if ((status & 0x80) == 0) {
        return;
    }

    uint8_t points = status & 0x0F;
    if (points > 0 && points <= 5) {
        Wire.beginTransmission(s_touchAddr);
        Wire.write(0x81);
        Wire.write(0x50);
        if (Wire.endTransmission() == 0 &&
            Wire.requestFrom(s_touchAddr, (uint8_t)4) == 4) {
            uint8_t xb0 = Wire.read();
            uint8_t xb1 = Wire.read();
            uint8_t yb0 = Wire.read();
            uint8_t yb1 = Wire.read();
            uint16_t rawX = (uint16_t)xb0 | ((uint16_t)xb1 << 8);
            uint16_t rawY = (uint16_t)yb0 | ((uint16_t)yb1 << 8);
            int tx = rawY;
            int ty = 240 - rawX;

            static uint32_t lastTouch = 0;
            static uint32_t lastLockNoticeMs = 0;

            bool inWakeGrace = ((int32_t)(_wakeGraceUntilMs - now) > 0);
            if (_screenAsleep || inWakeGrace) {
                if (_screenAsleep && (int32_t)(_sleepGuardUntilMs - now) <= 0) {
                    wakeScreen();
                }
                lastTouch = now;
            } else if (now - lastTouch > 260) {
                lastTouch = now;

                if (_state->deviceLocked) {
                    if (now - lastLockNoticeMs > 2000) {
                        lastLockNoticeMs = now;
                        showToast(uiStr(_state->uiLang).lockedToast);
                    }
                } else {
                    registerActivity();

                    int callW = (int)strlen(_state->activeCallsign) * 6;
                    int msgX = 3 + callW + 2 + 18;

                    if (ty <= 23) {
                        if (tx < msgX - 2) {
                            _debugViewActive = false;
                            _stationActionModal = false;
                            _sosConfirmModal = false;
                            _wifiScanModal = false;
                            _newChatModal = false;
                            _editingPeer = false;
                            _editingSetting = false;
                            _settingEditCursor = 0;
                            _editingSelector = false;
                            _currentView = ActiveView::MAIN_TRACKER;
                            _needsFullRedraw = true;
                        } else if (tx <= msgX + 36) {
                            _debugViewActive = false;
                            _editingSetting = false;
                            _settingEditCursor = 0;
                            _editingSelector = false;
                            openChatInbox();
                        } else if (tx >= 134 && tx <= 186) {
                            // Congelar hora de QSO desde el reloj superior solo en portada de EST. FIJA
                            if (!_debugViewActive &&
                                _currentView == ActiveView::MAIN_TRACKER &&
                                _state->operatingMode == OperatingMode::FIXED &&
                                !_stationActionModal && !_sosConfirmModal &&
                                !_wifiScanModal && !_newChatModal) {
                                recordQsoStartTime();
                            }
                        } else if (tx >= 231 && tx <= 284 && !_editingSetting && !_editingSelector) {
                            cycleTransportMode();
                        }
                    } else if (_debugViewActive) {
                        if (ty >= 47 && ty <= 65) {
                            if (tx >= 4 && tx <= 156) {
                                _debugFilter = (DebugFilter)(((int)_debugFilter + 1) % 5);
                                _debugScrollOffset = 0;
                            } else if (tx >= 160 && tx <= 232) {
                                DebugLog::clear();
                                _debugScrollOffset = 0;
                                showToast(uiStr(_state->uiLang).dbgCleared);
                            } else if (tx >= 236 && tx <= 316) {
                                saveDebugLogToSd();
                            }
                        } else if (ty > 205) {
                            if (tx < 106) {
                                _debugPaused = !_debugPaused;
                            } else if (tx < 213) {
                                _debugFilter = (DebugFilter)(((int)_debugFilter + 1) % 5);
                                _debugScrollOffset = 0;
                            } else {
                                _debugViewActive = false;
                                _currentView = ActiveView::MENU_SCREEN;
                            }
                        } else if (ty >= 66 && ty <= 204) {
                            if (ty < 135) {
                                size_t total = DebugLog::getFilteredCount(_debugFilter);
                                if (total > 0 && _debugScrollOffset + 1 < (int)total) _debugScrollOffset++;
                            } else {
                                if (_debugScrollOffset > 0) _debugScrollOffset--;
                            }
                        }
                        _needsFullRedraw = true;
                    } else if (_sosConfirmModal) {
                        if (ty >= 122 && ty <= 164) {
                            if (tx >= 20 && tx <= 152) _sosConfirmModal = false;
                            else if (tx >= 168 && tx <= 300) activateSosMode();
                        }
                        _needsFullRedraw = true;
                    } else if (_wifiScanModal) {
                        if (ty >= 26 && ty <= 44 && tx >= 20 && tx <= 300) {
                            _wifiTargetSlot = (_wifiTargetSlot + 1) % 3;
                        } else if (ty >= 48 && ty <= 186 && tx >= 24 && tx <= 296) {
                            int r = (ty - 48) / 23;
                            if (r >= 0 && r < _scannedCount) {
                                _wifiScanModal = false;
                                strncpy(_state->wifiSsids[_wifiTargetSlot], _scannedSsids[r], 32);
                                _state->wifiSsids[_wifiTargetSlot][32] = '\0';
                                _config->save(*_state);
                                _settingsRow = SET_W1_PASS + (_wifiTargetSlot * 2);
                                startEditingSetting();
                            }
                        } else {
                            _wifiScanModal = false;
                        }
                        _needsFullRedraw = true;
                    } else if (_newChatModal) {
                        if (ty >= 44 && ty < 44 + kNewChatItemCount * 17 && tx >= 24 && tx <= 296) {
                            int r = (ty - 44) / 17;
                            if (r >= 0 && r < kNewChatItemCount) {
                                activateNewChatItem(r);
                            }
                        } else {
                            _newChatModal = false;
                        }
                        _needsFullRedraw = true;
                    } else if (_currentView == ActiveView::MAIN_TRACKER && !_stationActionModal &&
                               ty >= 24 && ty <= 45 && tx <= 220) {
                        recordQsoStartTime();
                    } else if (_currentView == ActiveView::MAIN_TRACKER && !_stationActionModal &&
                               _state->sosActive && ty >= 45 && ty <= 65) {
                        deactivateSosMode();
                    } else if (_currentView == ActiveView::MAIN_TRACKER && !_stationActionModal &&
                               _state->hasTarget && _state->operatingMode != OperatingMode::FIXED &&
                               ty >= 97 && ty <= 111 && tx <= 198) {
                        clearNavigationTarget();
                        showToast(uiStr(_state->uiLang).tgtCleared);
                    } else if (_currentView == ActiveView::MAIN_TRACKER && !_stationActionModal &&
                               _state->qsoActive &&
                               ((_state->operatingMode == OperatingMode::FIXED && ty >= 45 && ty <= 64) ||
                                (_state->operatingMode != OperatingMode::FIXED && ty >= 112 && ty <= 126 && tx <= 196))) {
                        clearQsoStartTime();
                    } else if (_stationActionModal && ty >= 74 && ty <= 164) {
                        if (ty >= 112 && ty <= 152) {
                            if (tx >= 16 && tx <= 108) executeStationModalAction(0);
                            else if (tx >= 115 && tx <= 205) executeStationModalAction(1);
                            else if (tx >= 212 && tx <= 304) executeStationModalAction(2);
                        }
                    } else if (ty > 205) {
                        if (tx < 106) {
                            if (_currentView == ActiveView::MAIN_TRACKER && !_stationActionModal) {
                                cycleOperatingMode(1);
                            } else if (_currentView == ActiveView::MENU_SCREEN) {
                                sleepScreenNow();
                            } else if (_currentView == ActiveView::STATION_LIST && !_stationActionModal) {
                                cycleStationFilter(1);
                            } else if (_currentView == ActiveView::CHAT_INBOX) {
                                _newChatModal = true;
                                _newChatBotIdx = 0;
                            } else if (_currentView == ActiveView::MESSAGING) {
                                if (_editingPeer) commitEditingPeer();
                                else startEditingPeer();
                            } else if (_currentView == ActiveView::TACTICAL_MAP) {
                                if (_mapZoom > 10) _mapZoom--;
                            } else if (_currentView == ActiveView::SETTINGS) {
                                if (_editingSetting) { _editingSetting = false; _settingEditCursor = 0; }
                                else if (_editingSelector) cycleSettingValue(-1);
                                else startEditingOrActionSetting();
                            }
                        } else if (tx < 213) {
                            if (_currentView == ActiveView::MAIN_TRACKER && !_stationActionModal) {
                                _selectedMapCallsign[0] = '\0';
                                _currentView = ActiveView::TACTICAL_MAP;
                            } else if (_currentView == ActiveView::MENU_SCREEN) {
                                { uint32_t nowB = millis();
                                if (_config->isUnconfiguredCallsign(*_state)) {
                                    showToast(uiStr(_state->uiLang).cfgCallFirst);
                                } else if (_lastManualBeaconMs != 0 && (nowB - _lastManualBeaconMs < 2000UL)) {
                                    showToast(uiStr(_state->uiLang).bcnCooldown);
                                } else if (_transport->sendPositionBeacon()) {
                                    _lastManualBeaconMs = (nowB == 0) ? 1UL : nowB;
                                    if (_audio) _audio->play(TonePattern::TX_CLICK);
                                    showToast(getManualBeaconOkToast(_state));
                                } else {
                                    showToast(getBeaconFailReason(_state));
                                } }
                            } else if (_currentView == ActiveView::CHAT_INBOX) {
                                char peer[12], prev[44];
                                uint16_t unread = 0;
                                if (_store->getConversationSummary(_inboxRow, peer, sizeof(peer), prev, sizeof(prev), unread)) {
                                    uint16_t cleared = _store->deleteConversation(peer);
                                    clearDraftForPeer(peer);
                                    if (_state->unreadMessages >= cleared) _state->unreadMessages -= cleared;
                                    else _state->unreadMessages = 0;
                                    if (_inboxRow > 0) _inboxRow--;
                                    showToast(uiStr(_state->uiLang).inboxDeleted);
                                }
                            } else if (_currentView == ActiveView::MESSAGING) {
                                if (_editingPeer) commitEditingPeer();
                                else sendCurrentMessage();
                            } else if (_currentView == ActiveView::TACTICAL_MAP) {
                                if (_mapZoom < 16) _mapZoom++;
                            } else if (_currentView == ActiveView::SETTINGS) {
                                if (_editingSetting) commitEditingSetting();
                                else if (_editingSelector) confirmEditingSelector();
                            }
                        } else {
                            if (_stationActionModal) {
                                _stationActionModal = false;
                            } else if (_wifiScanModal) {
                                _wifiScanModal = false;
                            } else if (_currentView == ActiveView::MAIN_TRACKER) {
                                _currentView = ActiveView::MENU_SCREEN;
                            } else if (_currentView == ActiveView::MESSAGING) {
                                if (_editingPeer) { _editingPeer = false; _peerCursor = 0; }
                                else openChatInbox();
                            } else if (_currentView == ActiveView::CHAT_INBOX) {
                                if (_editingPeer) { _editingPeer = false; _peerCursor = 0; }
                                else _currentView = ActiveView::MENU_SCREEN;
                            } else if (_currentView == ActiveView::SETTINGS) {
                                if (_editingSetting) { _editingSetting = false; _settingEditCursor = 0; }
                                else if (_editingSelector) cycleSettingValue(1);
                                else _currentView = ActiveView::MENU_SCREEN;
                            } else {
                                _currentView = ActiveView::MAIN_TRACKER;
                            }
                        }
                        _needsFullRedraw = true;
                    } else if (_currentView == ActiveView::MAIN_TRACKER && !_stationActionModal &&
                               ty >= 128 && ty <= 146 && tx >= 216 && tx <= 316) {
                        cycleStationFilter(1);
                        char fltToast[32];
                        snprintf(fltToast, sizeof(fltToast), uiStr(_state->uiLang).toastFilterFmt, getStationFilterLongName());
                        showToast(fltToast);
                        _needsFullRedraw = true;
                    } else if (_currentView == ActiveView::MAIN_TRACKER && !_stationActionModal &&
                               ty >= 128 && ty <= 203) {
                        StationInfo sel{};
                        if (getFilteredStation(_homeRxIdx, sel)) {
                            openStationModal(sel);
                        }
                    } else if (_currentView == ActiveView::MENU_SCREEN && ty >= 26 && ty <= 200) {
                        int row = (ty - 26) / 29;
                        if (row >= 0 && row < 6) {
                            _menuRow = row;
                            if (row == 0) { _currentView = ActiveView::STATION_LIST; _stationActionModal = false; }
                            else if (row == 1) { openChatInbox(); }
                            else if (row == 2) {
                                { uint32_t nowB = millis();
                                if (_config->isUnconfiguredCallsign(*_state)) {
                                    showToast(uiStr(_state->uiLang).cfgCallFirst);
                                } else if (_lastManualBeaconMs != 0 && (nowB - _lastManualBeaconMs < 2000UL)) {
                                    showToast(uiStr(_state->uiLang).bcnCooldown);
                                } else if (_transport->sendPositionBeacon()) {
                                    _lastManualBeaconMs = (nowB == 0) ? 1UL : nowB;
                                    if (_audio) _audio->play(TonePattern::TX_CLICK);
                                    showToast(getManualBeaconOkToast(_state));
                                } else {
                                    showToast(getBeaconFailReason(_state));
                                } }
                            }
                            else if (row == 3) {
                                _currentView = ActiveView::SETTINGS;
                                _settingsRow = 0;
                                _editingSetting = false;
                                _settingEditCursor = 0;
                                _editingSelector = false;
                            }
                            else if (row == 4) {
                                if (_state->sosActive) deactivateSosMode();
                                else { _sosConfirmModal = true; _sosConfirmOption = 0; }
                            }
                            else if (row == 5) { openDebugView(); }
                            _needsFullRedraw = true;
                        }
                    } else if (_currentView == ActiveView::STATION_LIST && ty >= 40 && ty <= 200) {
                        int clickedRow = (ty - 40) / 32;
                        int startIdx = max(0, _selectedStationIdx - 3);
                        int targetIdx = startIdx + clickedRow;
                        StationInfo st{};
                        if (getFilteredStation(targetIdx, st)) {
                            _selectedStationIdx = targetIdx;
                            openStationModal(st);
                        }
                        _needsFullRedraw = true;
                    } else if (_currentView == ActiveView::CHAT_INBOX && ty >= 44 && ty <= 200) {
                        int clickedRow = (ty - 44) / 31;
                        int startIdx = max(0, _inboxRow - 3);
                        int targetIdx = startIdx + clickedRow;
                        char peer[12], prev[44];
                        uint16_t unread = 0;
                        if (_store->getConversationSummary(targetIdx, peer, sizeof(peer), prev, sizeof(prev), unread)) {
                            _inboxRow = targetIdx;
                            selectChatPeer(peer);
                            _currentView = ActiveView::MESSAGING;
                        }
                        _needsFullRedraw = true;
                    } else if (_currentView == ActiveView::MESSAGING && ty >= 24 && ty <= 45) {
                        if (_editingPeer) commitEditingPeer();
                        else startEditingPeer();
                        _needsFullRedraw = true;
                    } else if (_currentView == ActiveView::SETTINGS && _editingSetting &&
                               ty >= 170 && ty <= 203) {
                        size_t curLen = _settingEditBuf.length();
                        int dx = (tx > 8) ? (tx - 8) : 0;
                        if (curLen <= kComposeSize2MaxChars) {
                            size_t col = (size_t)((dx + 6) / 12);
                            if (col > curLen) col = curLen;
                            _settingEditCursor = col;
                        } else {
                            size_t outStart[2], outEnd[2];
                            int lines = computeComposeSpans(_settingEditBuf, kComposeCharsPerLine, outStart, outEnd);
                            size_t row = (lines == 2 && ty >= 186) ? 1U : 0U;
                            size_t col = (size_t)((dx + 3) / 6);
                            size_t spanLen = outEnd[row] - outStart[row];
                            if (col > spanLen) col = spanLen;
                            _settingEditCursor = outStart[row] + col;
                        }
                        _needsFullRedraw = true;
                    } else if (_currentView == ActiveView::MESSAGING && !_editingPeer &&
                               ty >= 170 && ty <= 203) {
                        size_t curLen = _composeText.length();
                        int dx = (tx > 8) ? (tx - 8) : 0;
                        if (curLen <= kComposeSize2MaxChars) {
                            size_t col = (size_t)((dx + 6) / 12);
                            if (col > curLen) col = curLen;
                            _composeCursor = col;
                        } else {
                            size_t outStart[2], outEnd[2];
                            int lines = computeComposeSpans(_composeText, kComposeCharsPerLine, outStart, outEnd);
                            size_t row = (lines == 2 && ty >= 186) ? 1U : 0U;
                            size_t col = (size_t)((dx + 3) / 6);
                            size_t spanLen = outEnd[row] - outStart[row];
                            if (col > spanLen) col = spanLen;
                            _composeCursor = outStart[row] + col;
                        }
                        _needsFullRedraw = true;
                    } else if (_currentView == ActiveView::TACTICAL_MAP && ty >= 24 && ty <= 203) {
                        if (tx >= 4 && tx <= 94 && ty >= 26 && ty <= 46) {
                            _state->mapLayer = _maps->cycleLayer(_state->mapLayer, 1);
                            clearTileAndMissingCache();
                            _config->save(*_state);
                            showToast(_maps->getLayerName(_state->mapLayer));
                            _needsFullRedraw = true;
                        } else if (tx >= 98 && tx <= 184 && ty >= 26 && ty <= 46) {
                            cycleStationFilter(1);
                            char fltToast[32];
                            snprintf(fltToast, sizeof(fltToast), uiStr(_state->uiLang).toastFilterFmt, getStationFilterLongName());
                            showToast(fltToast);
                            _needsFullRedraw = true;
                        } else if (_state->hasTarget && tx >= 4 && tx <= 196 && ty >= 47 && ty <= 69) {
                            clearNavigationTarget();
                            showToast(uiStr(_state->uiLang).tgtCleared);
                            _needsFullRedraw = true;
                        } else if (_selectedMapCallsign[0] != '\0' && ty >= 132 && ty <= 200) {
                            if (tx >= 14 && tx <= 108 && ty >= 174) {
                                StationInfo det{};
                                if (_store->findStation(_selectedMapCallsign, det) && det.canMessage) {
                                    selectChatPeer(_selectedMapCallsign);
                                    _selectedMapCallsign[0] = '\0';
                                    _currentView = ActiveView::MESSAGING;
                                } else {
                                    showToast(uiStr(_state->uiLang).toastNoMsg);
                                }
                            } else if (tx >= 114 && tx <= 208 && ty >= 174) {
                                StationInfo st{};
                                if (_store->findStation(_selectedMapCallsign, st)) {
                                    setNavigationTarget(st);
                                    showToast(uiStr(_state->uiLang).tgtSet);
                                }
                                _selectedMapCallsign[0] = '\0';
                            } else if (tx >= 214 && ty >= 174) {
                                _selectedMapCallsign[0] = '\0';
                            }
                            _needsFullRedraw = true;
                        } else {
                            bool hit = false;
                            for (uint8_t i = 0; i < _visiblePinCount; i++) {
                                int dx = tx - _visiblePins[i].sx;
                                int dy = ty - _visiblePins[i].sy;
                                if ((dx * dx + dy * dy) <= (18 * 18)) {
                                    strncpy(_selectedMapCallsign, _visiblePins[i].callsign, sizeof(_selectedMapCallsign) - 1);
                                    hit = true;
                                    break;
                                }
                            }
                            if (!hit) _selectedMapCallsign[0] = '\0';
                            _needsFullRedraw = true;
                        }
                    }
                }
            }
        }
    }

    // Limpiar el flag de buffer listo solo cuando bit 7 estaba activo
    Wire.beginTransmission(s_touchAddr);
    Wire.write(0x81);
    Wire.write(0x4E);
    Wire.write(0x00);
    Wire.endTransmission();
}