#include "UIManager.h"

void UIManager::openStationModal(const StationInfo& st) {
    _modalStation = st;
    _stationActionModal = true;
    // Si la estacion no soporta mensajeria, el foco inicia en TARGET (opcion 1)
    _stationActionOption = st.canMessage ? 0 : 1;
    _needsFullRedraw = true;
}

void UIManager::executeStationModalAction(uint8_t option) {
    if (option == 0) {
        if (!_modalStation.canMessage) {
            showToast(uiStr(_state->uiLang).toastNoMsg);
            _stationActionOption = 1;
            _needsFullRedraw = true;
            return;
        }
        _stationActionModal = false;
        selectChatPeer(_modalStation.callsign);
        _currentView = ActiveView::MESSAGING;
    } else if (option == 1) {
        _stationActionModal = false;
        setNavigationTarget(_modalStation);
        _currentView = ActiveView::MAIN_TRACKER;
        showToast(uiStr(_state->uiLang).tgtSet);
    } else if (option == 2) {
        _stationActionModal = false;
        openMapCenteredOn(_modalStation);
    }
    _needsFullRedraw = true;
}

void UIManager::setNavigationTarget(const StationInfo& st) {
    strncpy(_state->targetCallsign, st.callsign, sizeof(_state->targetCallsign) - 1);
    _state->targetCallsign[sizeof(_state->targetCallsign) - 1] = '\0';
    _state->hasTarget = true;
    _state->targetDistanceKm = (st.distanceKm >= 0.0f) ? st.distanceKm : 0.0f;
    _state->targetBearingDeg = st.bearingDeg;
}

void UIManager::clearNavigationTarget() {
    _state->hasTarget = false;
    _state->targetCallsign[0] = '\0';
    _state->targetDistanceKm = 0.0f;
    _state->targetBearingDeg = 0.0f;
}

bool UIManager::matchesStationFilter(const StationInfo& st) const {
    if (_stationFilter == StationFilter::RF_ONLY && st.viaInternet) return false;
    if (_stationFilter == StationFilter::IS_ONLY && !st.viaInternet) return false;
    if (_stationFilter == StationFilter::MSG_CAPABLE && !st.canMessage) return false;
    if (_stationFilter == StationFilter::OBJECTS && !st.isObject) return false;
    if (_stationFilter == StationFilter::WX_ONLY && !st.isWx) return false;
    return true;
}

const char* UIManager::getStationFilterShortName() const {
    const UiStrings& tr = uiStr(_state ? _state->uiLang : 1);
    switch (_stationFilter) {
        case StationFilter::RF_ONLY:     return "RF";
        case StationFilter::IS_ONLY:     return "IS";
        case StationFilter::MSG_CAPABLE: return "MSG";
        case StationFilter::OBJECTS:     return "OBJ";
        case StationFilter::WX_ONLY:     return "WX";
        case StationFilter::ALL:
        default:                         return tr.fltAllShort;
    }
}

const char* UIManager::getStationFilterLongName() const {
    const UiStrings& tr = uiStr(_state ? _state->uiLang : 1);
    switch (_stationFilter) {
        case StationFilter::RF_ONLY:     return tr.fltRfLong;
        case StationFilter::IS_ONLY:     return tr.fltIsLong;
        case StationFilter::MSG_CAPABLE: return tr.fltMsgLong;
        case StationFilter::OBJECTS:     return tr.fltObjLong;
        case StationFilter::WX_ONLY:     return tr.fltWxLong;
        case StationFilter::ALL:
        default:                         return tr.fltAllLong;
    }
}

void UIManager::cycleStationFilter(int delta) {
    int cur = (int)_stationFilter;
    int step = (delta < 0) ? 5 : 1;
    _stationFilter = (StationFilter)((cur + step) % 6);
    _selectedStationIdx = 0;
    _homeRxIdx = 0;
    _selectedMapCallsign[0] = '\0';
}

size_t UIManager::getFilteredStationCount() {
    size_t total = _store->getStationCount();
    if (_stationFilter == StationFilter::ALL) return total;

    size_t count = 0;
    for (size_t i = 0; i < total; i++) {
        StationInfo st{};
        if (!_store->getStation(i, st)) break;
        if (matchesStationFilter(st)) count++;
    }
    return count;
}

bool UIManager::getFilteredStation(size_t filteredIdx, StationInfo& out) {
    size_t total = _store->getStationCount();
    size_t seen = 0;
    for (size_t i = 0; i < total; i++) {
        StationInfo st{};
        if (!_store->getStation(i, st)) break;
        if (!matchesStationFilter(st)) continue;

        if (seen == filteredIdx) {
            out = st;
            return true;
        }
        seen++;
    }
    return false;
}

void UIManager::drawMenuView(TFT_eSprite& gfx) {
    const UiStrings& tr = uiStr(_state->uiLang);
    const char* items[6] = {
        tr.menuItems[0], tr.menuItems[1], tr.menuItems[2],
        tr.menuItems[3], _state->sosActive ? tr.menuSosCancel : tr.menuSosStart, tr.menuItems[5]
    };

    char badges[6][14];
    snprintf(badges[0], sizeof(badges[0]), "%d RX", (int)_store->getStationCount());
    if (_state->unreadMessages > 0) {
        snprintf(badges[1], sizeof(badges[1]), tr.menuNewFmt, _state->unreadMessages);
    } else {
        snprintf(badges[1], sizeof(badges[1]), tr.menuChatsFmt, (unsigned)_store->getConversationCount());
    }
    snprintf(badges[2], sizeof(badges[2]), "%s", tr.menuTxNow);
    bool loraAsleepNotice = (!_state->loraEnabled && _state->transportMode != TransportMode::WIFI_IS);
    if (loraAsleepNotice) {
        snprintf(badges[3], sizeof(badges[3]), "%s", tr.loraSleepBadge);
    } else {
        snprintf(badges[3], sizeof(badges[3]), "%s",
                 _state->transportMode == TransportMode::LORA_ONLY ? "RF" :
                 _state->transportMode == TransportMode::RF_WIFI_MAP ? "HYB RF" :
                 _state->transportMode == TransportMode::WIFI_IS ? "IS" : "HYB");
    }
    snprintf(badges[4], sizeof(badges[4]), _state->sosActive ? tr.menuActive : "APRS SOS");
    snprintf(badges[5], sizeof(badges[5]), "DEBUG");

    for (int i = 0; i < 6; i++) {
        int y = 26 + i * 29;
        uint16_t bg = (i == _menuRow) ? (i == 4 ? TFT_MAROON : 0x2965) :
                      (i == 4 && _state->sosActive ? TFT_RED : TFT_BLACK);
        gfx.fillRoundRect(6, y, 308, 26, 4, bg);

        gfx.setTextSize(2);
        gfx.setTextColor(i == 4 ? TFT_RED :
                         (i == 2 ? TFT_YELLOW : (i == 5 ? TFT_CYAN : TFT_WHITE)), bg);
        if (i == 4 && (i == _menuRow || _state->sosActive)) {
            gfx.setTextColor(TFT_WHITE, bg);
        }
        gfx.setCursor(12, y + 5);
        gfx.print(items[i]);

        gfx.setTextDatum(MR_DATUM);
        gfx.setTextSize(1);
        uint16_t badgeCol = (i == 4) ? TFT_YELLOW :
                            (i == 3 && loraAsleepNotice) ? TFT_ORANGE : TFT_CYAN;
        gfx.setTextColor(badgeCol, bg);
        gfx.drawString(badges[i], 306, y + 13);
        gfx.setTextDatum(TL_DATUM);
    }

    if (_sosConfirmModal) {
        drawSosConfirmModal(gfx);
    }

    drawBottomButtons(gfx, tr.btnSleep, "TX", tr.btnBack, TFT_RED);
}

void UIManager::drawStationListView(TFT_eSprite& gfx) {
    const UiStrings& tr = uiStr(_state->uiLang);
    const char* fltName = getStationFilterLongName();
    size_t filteredCount = getFilteredStationCount();
    if (filteredCount == 0) {
        _selectedStationIdx = 0;
    } else if (_selectedStationIdx >= (int)filteredCount) {
        _selectedStationIdx = (int)filteredCount - 1;
    }

    gfx.setTextSize(1);
    gfx.setTextColor(TFT_CYAN, TFT_BLACK);
    gfx.setCursor(6, 27);
    gfx.printf(tr.listHdrFmt, fltName, (int)filteredCount);

    if (filteredCount == 0) {
        gfx.fillRoundRect(16, 78, 288, 76, 6, 0x10A2);
        gfx.drawRoundRect(16, 78, 288, 76, 6, 0x5AEB);
        gfx.setTextDatum(MC_DATUM);
        gfx.setTextSize(2);
        gfx.setTextColor(TFT_YELLOW, 0x10A2);
        char emptyTitle[32];
        snprintf(emptyTitle, sizeof(emptyTitle), tr.noEstFmt, getStationFilterShortName());
        gfx.drawString(emptyTitle, 160, 106);
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_LIGHTGREY, 0x10A2);
        gfx.drawString(tr.listEmptyHint, 160, 132);
        gfx.setTextDatum(TL_DATUM);
    }

    int startIdx = max(0, _selectedStationIdx - 3);
    for (int row = 0; row < 5; row++) {
        int idx = startIdx + row;
        StationInfo st{};
        if (!getFilteredStation(idx, st)) break;

        int y = 40 + row * 32;
        uint16_t bg = (idx == _selectedStationIdx) ? 0x2965 : 0x1082;
        gfx.fillRoundRect(4, y, 312, 30, 3, bg);

        gfx.setTextSize(2);
        gfx.setTextColor(TFT_WHITE, bg);
        gfx.setCursor(8, y + 2);
        gfx.print(st.callsign);

        gfx.setTextSize(1);
        gfx.setTextColor(st.viaInternet ? TFT_CYAN : TFT_GREEN, bg);
        gfx.setCursor(128, y + 6);
        gfx.print(st.viaInternet ? "[IS]" : "[RF]");

        if (st.isWx) {
            gfx.setTextColor(TFT_GREEN, bg);
            gfx.setCursor(156, y + 6);
            gfx.print("WX");
        } else if (st.isObject) {
            gfx.setTextColor(TFT_MAGENTA, bg);
            gfx.setCursor(156, y + 6);
            gfx.print("OBJ");
        } else if (st.canMessage) {
            gfx.setTextColor(TFT_YELLOW, bg);
            gfx.setCursor(156, y + 6);
            gfx.print("MSG");
        }

        char distStr[12];
        formatDistance(st.distanceKm, distStr, sizeof(distStr));
        char metricStr[20];
        if (st.distanceKm >= 0.0f) {
            snprintf(metricStr, sizeof(metricStr), "%s %.0f", distStr, st.bearingDeg);
        } else {
            snprintf(metricStr, sizeof(metricStr), "---");
        }

        gfx.setTextDatum(TR_DATUM);
        gfx.setTextSize(2);
        gfx.setTextColor(TFT_YELLOW, bg);
        gfx.drawString(metricStr, 312, y + 2);
        gfx.setTextDatum(TL_DATUM);

        gfx.setTextSize(1);
        gfx.setTextColor(st.comment[0] ? TFT_LIGHTGREY : TFT_DARKGREY, bg);
        gfx.setCursor(8, y + 20);
        gfx.printf("%.49s", st.comment[0] ? st.comment : tr.noComment);
    }

    if (_stationActionModal) {
        drawStationActionModal(gfx);
    }

    drawBottomButtons(gfx, tr.btnFilter, "---", _stationActionModal ? tr.btnClose : tr.btnBack, 0x2965);
}