#include "UIManager.h"

void UIManager::openStationModal(const StationInfo& st) {
    _modalStation = st;
    _stationActionModal = true;
    _stationActionOption = 0;
    _needsFullRedraw = true;
}

void UIManager::executeStationModalAction(uint8_t option) {
    _stationActionModal = false;
    if (option == 0) {
        selectChatPeer(_modalStation.callsign);
        _currentView = ActiveView::MESSAGING;
    } else if (option == 1) {
        setNavigationTarget(_modalStation);
        _currentView = ActiveView::MAIN_TRACKER;
        showToast("Target fijado");
    } else if (option == 2) {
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

size_t UIManager::getFilteredStationCount() {
    size_t total = _store->getStationCount();
    if (_stationFilter == StationFilter::ALL) return total;

    size_t count = 0;
    for (size_t i = 0; i < total; i++) {
        StationInfo st{};
        if (!_store->getStation(i, st)) break;
        if (_stationFilter == StationFilter::RF_ONLY && st.viaInternet) continue;
        if (_stationFilter == StationFilter::IS_ONLY && !st.viaInternet) continue;
        if (_stationFilter == StationFilter::MSG_CAPABLE && !st.canMessage) continue;
        if (_stationFilter == StationFilter::OBJECTS && !st.isObject) continue;
        if (_stationFilter == StationFilter::WX_ONLY && !st.isWx) continue;
        count++;
    }
    return count;
}

bool UIManager::getFilteredStation(size_t filteredIdx, StationInfo& out) {
    size_t total = _store->getStationCount();
    size_t seen = 0;
    for (size_t i = 0; i < total; i++) {
        StationInfo st{};
        if (!_store->getStation(i, st)) break;
        if (_stationFilter == StationFilter::RF_ONLY && st.viaInternet) continue;
        if (_stationFilter == StationFilter::IS_ONLY && !st.viaInternet) continue;
        if (_stationFilter == StationFilter::MSG_CAPABLE && !st.canMessage) continue;
        if (_stationFilter == StationFilter::OBJECTS && !st.isObject) continue;
        if (_stationFilter == StationFilter::WX_ONLY && !st.isWx) continue;

        if (seen == filteredIdx) {
            out = st;
            return true;
        }
        seen++;
    }
    return false;
}

void UIManager::drawMenuView(TFT_eSprite& gfx) {
    const char* items[6] = {
        "1. Estaciones",
        "2. Mensajeria",
        "3. Transmitir Baliza",
        "4. Configuracion",
        _state->sosActive ? "5. CANCELAR SOS" : "5. EMERGENCIA SOS",
        "6. Monitor RF"
    };

    char badges[6][14];
    snprintf(badges[0], sizeof(badges[0]), "%d RX", (int)_store->getStationCount());
    if (_state->unreadMessages > 0) {
        snprintf(badges[1], sizeof(badges[1]), "%u NUEVO", _state->unreadMessages);
    } else {
        snprintf(badges[1], sizeof(badges[1]), "%u CHATS", (unsigned)_store->getConversationCount());
    }
    snprintf(badges[2], sizeof(badges[2]), "TX AHORA");
    bool loraAsleepNotice = (!_state->loraEnabled && _state->transportMode != TransportMode::WIFI_IS);
    if (loraAsleepNotice) {
        snprintf(badges[3], sizeof(badges[3]), "LORA SLEEP");
    } else {
        snprintf(badges[3], sizeof(badges[3]), "%s",
                 _state->transportMode == TransportMode::LORA_ONLY ? "RF" :
                 _state->transportMode == TransportMode::WIFI_IS ? "IS" : "HYB");
    }
    snprintf(badges[4], sizeof(badges[4]), _state->sosActive ? "ACTIVO" : "APRS SOS");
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

    drawBottomButtons(gfx, "APAGAR", "TX", "ATRAS", TFT_RED);
}

void UIManager::drawStationListView(TFT_eSprite& gfx) {
    const char* fltName = (_stationFilter == StationFilter::RF_ONLY) ? "SOLO RF" :
                          (_stationFilter == StationFilter::IS_ONLY) ? "APRS-IS" :
                          (_stationFilter == StationFilter::MSG_CAPABLE) ? "CON MSG" :
                          (_stationFilter == StationFilter::OBJECTS) ? "OBJETOS" :
                          (_stationFilter == StationFilter::WX_ONLY) ? "CLIMA WX" : "TODAS";
    size_t filteredCount = getFilteredStationCount();

    gfx.setTextSize(1);
    gfx.setTextColor(TFT_CYAN, TFT_BLACK);
    gfx.setCursor(6, 27);
    gfx.printf("LISTA [%s: %d] - Click TB: Opciones", fltName, (int)filteredCount);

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
        gfx.printf("%.49s", st.comment[0] ? st.comment : "Sin comentario");
    }

    if (_stationActionModal) {
        drawStationActionModal(gfx);
    }

    drawBottomButtons(gfx, "FILTRO", "---", _stationActionModal ? "CERRAR" : "ATRAS", 0x2965);
}