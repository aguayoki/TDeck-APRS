#include "UIManager.h"
#include <cmath>

void UIManager::recordQsoStartTime() {
    _state->qsoActive = true;
    strncpy(_state->qsoStartUtc, _state->utcTime, sizeof(_state->qsoStartUtc) - 1);
    _state->qsoStartUtc[sizeof(_state->qsoStartUtc) - 1] = '\0';
    strncpy(_state->qsoStartLocal, _state->localTimeStr, sizeof(_state->qsoStartLocal) - 1);
    _state->qsoStartLocal[sizeof(_state->qsoStartLocal) - 1] = '\0';

    if (_audio) _audio->play(TonePattern::TX_CLICK);
    char toast[36];
    snprintf(toast, sizeof(toast), "QSO inicio: %s UTC", _state->qsoStartUtc);
    showToast(toast);
}

void UIManager::clearQsoStartTime() {
    _state->qsoActive = false;
    _state->qsoStartUtc[0] = '\0';
    _state->qsoStartLocal[0] = '\0';
    showToast("Hora QSO borrada");
}

void UIManager::drawFixedShackArea(TFT_eSprite& gfx) {
    gfx.setTextSize(2);
    gfx.setTextColor(TFT_YELLOW, TFT_BLACK);
    gfx.setCursor(6, 26);
    gfx.printf("%s UTC", _state->utcTime);

    gfx.setTextColor(TFT_CYAN, TFT_BLACK);
    gfx.setCursor(240, 26);
    gfx.print(_state->maidenhead);

    if (_state->sosActive) {
        gfx.fillRoundRect(4, 45, 312, 20, 4, TFT_RED);
        gfx.setTextDatum(MC_DATUM);
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_WHITE, TFT_RED);
        gfx.drawString("SOS ACTIVO (TX 60s) - TOCAR PARA CANCELAR", 160, 55);
        gfx.setTextDatum(TL_DATUM);
    } else if (_config->isUnconfiguredCallsign(*_state)) {
        gfx.fillRoundRect(4, 45, 312, 18, 4, TFT_MAROON);
        gfx.setTextDatum(MC_DATUM);
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_YELLOW, TFT_MAROON);
        gfx.drawString("CONFIGURA TU INDICATIVO EN MENU -> CONFIG", 160, 54);
        gfx.setTextDatum(TL_DATUM);
    } else if (_state->qsoActive) {
        gfx.fillRoundRect(4, 45, 312, 18, 4, TFT_NAVY);
        gfx.drawRoundRect(4, 45, 312, 18, 4, TFT_CYAN);
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_WHITE, TFT_NAVY);
        gfx.setCursor(10, 50);
        gfx.printf("QSO INICIO: %s UTC (%s L)", _state->qsoStartUtc, _state->qsoStartLocal);
        gfx.setTextDatum(MR_DATUM);
        gfx.setTextColor(TFT_YELLOW, TFT_NAVY);
        gfx.drawString("[BORRAR]", 310, 54);
        gfx.setTextDatum(TL_DATUM);
    } else {
        gfx.drawRoundRect(4, 45, 312, 18, 4, 0x2965);
        gfx.setTextDatum(MC_DATUM);
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        gfx.drawString("Tocar hora superior para registrar inicio QSO", 160, 54);
        gfx.setTextDatum(TL_DATUM);
    }

    gfx.fillRoundRect(4, 67, 312, 56, 5, 0x10A2);
    gfx.drawRoundRect(4, 67, 312, 56, 5, 0x2965);

    if (_state->localWx.valid) {
        char distStr[12];
        formatDistance(_state->localWx.distanceKm, distStr, sizeof(distStr));
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_CYAN, 0x10A2);
        gfx.setCursor(10, 72);
        gfx.printf("CLIMA WX: %s (%s) [%s]",
                   _state->localWx.callsign,
                   distStr,
                   _state->localWx.viaInternet ? "IS" : "RF");

        gfx.setTextSize(2);
        gfx.setTextColor(TFT_WHITE, 0x10A2);
        gfx.setCursor(10, 88);
        if (_state->localWx.hasTemp) {
            gfx.printf("%.1fC", _state->localWx.tempC);
        } else {
            gfx.print("--.-C");
        }

        gfx.setTextSize(1);
        gfx.setTextColor(TFT_LIGHTGREY, 0x10A2);
        gfx.setCursor(102, 87);
        if (_state->localWx.hasHumidity && _state->localWx.hasPressure) {
            gfx.printf("HR: %u%%  |  Pres: %.0f hPa", _state->localWx.humidityPct, _state->localWx.pressureHpa);
        } else if (_state->localWx.hasPressure) {
            gfx.printf("Presion: %.0f hPa", _state->localWx.pressureHpa);
        } else if (_state->localWx.hasHumidity) {
            gfx.printf("Humedad: %u%%", _state->localWx.humidityPct);
        }

        gfx.setCursor(102, 102);
        if (_state->localWx.hasWind) {
            gfx.printf("Viento: %.0f km/h %s",
                       _state->localWx.windKmh,
                       headingToCardinal(_state->localWx.windDirDeg));
        } else {
            gfx.print("Viento: sin dato");
        }
    } else {
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_CYAN, 0x10A2);
        gfx.setCursor(10, 74);
        gfx.print("CLIMA LOCAL APRS (WX)");
        gfx.setTextColor(TFT_SILVER, 0x10A2);
        gfx.setCursor(10, 92);
        gfx.print("Esperando baliza meteorologica cercana...");
    }
}

void UIManager::drawMainTrackerView(TFT_eSprite& gfx) {
    if (_state->operatingMode == OperatingMode::FIXED) {
        drawFixedShackArea(gfx);
    } else {
        gfx.setTextSize(2);
        gfx.setTextColor(TFT_YELLOW, TFT_BLACK);
        gfx.setCursor(6, 26);
        gfx.printf("%s UTC", _state->utcTime);
        gfx.setCursor(238, 26);
        gfx.print(_state->maidenhead);

        if (_state->sosActive) {
            gfx.fillRoundRect(4, 45, 312, 20, 4, TFT_RED);
            gfx.setTextDatum(MC_DATUM);
            gfx.setTextSize(1);
            gfx.setTextColor(TFT_WHITE, TFT_RED);
            gfx.drawString("SOS ACTIVO (TX 60s) - TOCAR PARA CANCELAR", 160, 55);
            gfx.setTextDatum(TL_DATUM);
        } else if (_config->isUnconfiguredCallsign(*_state)) {
            gfx.fillRoundRect(4, 46, 210, 32, 4, TFT_MAROON);
            gfx.setTextSize(1);
            gfx.setTextColor(TFT_YELLOW, TFT_MAROON);
            gfx.setCursor(10, 51);
            gfx.print("SIN INDICATIVO (N0CALL)");
            gfx.setTextColor(TFT_WHITE, TFT_MAROON);
            gfx.setCursor(10, 64);
            gfx.print("Configura en Menu -> Config");
        } else {
            gfx.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
            gfx.setCursor(6, 45);
            gfx.printf("LAT %8.5f", _state->lat);
            gfx.setCursor(6, 63);
            gfx.printf("LON %8.5f", _state->lon);
        }

        gfx.setTextColor(TFT_GREEN, TFT_BLACK);
        gfx.setCursor(6, 82);
        gfx.printf("ALT: %.0fm", _state->altitudeM);

        const char* srcTag = "SIN POS";
        uint16_t srcCol = TFT_RED;
        if (_state->posSource == PositionSource::GPS_LIVE) { srcTag = "GPS"; srcCol = TFT_GREEN; }
        else if (_state->posSource == PositionSource::GPS_LAST) { srcTag = "ULT-GPS"; srcCol = TFT_YELLOW; }
        else if (_state->posSource == PositionSource::MANUAL) { srcTag = "MANUAL"; srcCol = TFT_CYAN; }

        gfx.setTextSize(1);
        gfx.setTextColor(srcCol, TFT_BLACK);
        gfx.setCursor(132, 86);
        gfx.printf("[%s]", srcTag);

        if (_state->hasTarget) {
            char tgtDist[12];
            formatDistance(_state->targetDistanceKm, tgtDist, sizeof(tgtDist));
            gfx.fillRoundRect(4, 98, 194, 13, 3, 0x2000);
            gfx.setTextSize(1);
            gfx.setTextColor(TFT_CYAN, 0x2000);
            gfx.setCursor(8, 101);
            gfx.printf("TGT:%s %s %.0f [x]", _state->targetCallsign, tgtDist, _state->targetBearingDeg);
        } else {
            gfx.setTextSize(1);
            gfx.setTextColor(TFT_CYAN, TFT_BLACK);
            gfx.setCursor(6, 101);
            gfx.printf("MODO:%s (%s)",
                       getOperatingModeName(_state->operatingMode),
                       _state->smartBeaconing ? "SB" : "2m");
        }

        if (_state->qsoActive) {
            gfx.fillRoundRect(4, 112, 194, 14, 3, TFT_NAVY);
            gfx.setTextSize(1);
            gfx.setTextColor(TFT_CYAN, TFT_NAVY);
            gfx.setCursor(8, 115);
            gfx.printf("QSO: %s UTC [x]", _state->qsoStartUtc);
        }

        bool showSpeed = (_state->operatingMode == OperatingMode::DRIVE) ||
                         (_state->operatingMode == OperatingMode::BIKE && _state->bikeShowSpeed);

        if (showSpeed) {
            gfx.setTextDatum(MC_DATUM);
            gfx.setTextSize(4);
            gfx.setTextColor(TFT_GREEN, TFT_BLACK);
            gfx.drawString(String((int)round(_state->speedKmh)), 256, 74);

            gfx.setTextSize(1);
            gfx.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
            gfx.drawString("km/h", 256, 96);

            gfx.fillRoundRect(204, 106, 104, 19, 4, 0x18E3);
            char hdgStr[20];
            snprintf(hdgStr, sizeof(hdgStr), "RUMBO %03.0f %s",
                     _state->lastValidHeading, headingToCardinal(_state->lastValidHeading));
            gfx.setTextColor(TFT_YELLOW, 0x18E3);
            gfx.drawString(hdgStr, 256, 115);
            gfx.setTextDatum(TL_DATUM);
        } else if (!_state->sosActive) {
            int cx = 256, cy = 84, r = 35;
            gfx.drawCircle(cx, cy, r, _state->hasTarget ? TFT_CYAN : TFT_WHITE);
            gfx.drawLine(cx, cy - r - 3, cx, cy - r + 2, TFT_LIGHTGREY);

            float northRad = radians(-_state->lastValidHeading);
            int northX = cx + (int)(sin(northRad) * (r - 8));
            int northY = cy - (int)(cos(northRad) * (r - 8));
            gfx.setTextDatum(MC_DATUM);
            gfx.setTextSize(1);
            gfx.setTextColor(TFT_YELLOW, TFT_BLACK);
            gfx.drawString("N", northX, northY);

            char degStr[10];
            snprintf(degStr, sizeof(degStr), "%.0f", _state->lastValidHeading);
            gfx.setTextSize(2);
            gfx.setTextColor(TFT_WHITE, TFT_BLACK);
            gfx.drawString(degStr, cx, cy - 3);

            gfx.setTextSize(1);
            gfx.setTextColor(TFT_CYAN, TFT_BLACK);
            gfx.drawString(headingToCardinal(_state->lastValidHeading), cx, cy + 12);
            gfx.setTextDatum(TL_DATUM);

            if (_state->hasTarget) {
                float relTargetRad = radians(_state->targetBearingDeg - _state->lastValidHeading);
                int dotX = cx + (int)(sin(relTargetRad) * (r - 2));
                int dotY = cy - (int)(cos(relTargetRad) * (r - 2));
                gfx.fillCircle(dotX, dotY, 4, TFT_RED);
                gfx.drawCircle(dotX, dotY, 5, TFT_WHITE);
            }
        }
    }

    gfx.fillRoundRect(4, 128, 312, 75, 6, 0x2965);
    size_t rawRxCount = _store->getStationCount();
    size_t totalRx = getFilteredStationCount();
    if (totalRx == 0) {
        _homeRxIdx = 0;
    } else if (_homeRxIdx >= (int)totalRx) {
        _homeRxIdx = (int)totalRx - 1;
    }

    // Capsula de filtro global en la esquina superior derecha de la tarjeta RX
    bool fltActive = (_stationFilter != StationFilter::ALL);
    uint16_t fltBg = fltActive ? 0x0210 : 0x18E3;
    uint16_t fltBorder = fltActive ? TFT_YELLOW : 0x5AEB;
    uint16_t fltFg = fltActive ? TFT_YELLOW : TFT_LIGHTGREY;
    gfx.fillRoundRect(222, 130, 88, 13, 3, fltBg);
    gfx.drawRoundRect(222, 130, 88, 13, 3, fltBorder);
    gfx.setTextDatum(MC_DATUM);
    gfx.setTextSize(1);
    gfx.setTextColor(fltFg, fltBg);
    char fltTag[18];
    snprintf(fltTag, sizeof(fltTag), "F:%s", getStationFilterShortName());
    gfx.drawString(fltTag, 266, 136);
    gfx.setTextDatum(TL_DATUM);

    StationInfo sel{};
    if (getFilteredStation(_homeRxIdx, sel)) {
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_LIGHTGREY, 0x2965);
        gfx.setCursor(10, 132);
        gfx.printf("RX %d/%d", _homeRxIdx + 1, (int)totalRx);

        uint16_t srcBg = sel.viaInternet ? TFT_DARKCYAN : 0x03E0;
        gfx.fillRoundRect(68, 131, 28, 11, 2, srcBg);
        gfx.setTextColor(TFT_WHITE, srcBg);
        gfx.setCursor(73, 133);
        gfx.print(sel.viaInternet ? "IS" : "RF");

        if (sel.isWx) {
            gfx.fillRoundRect(100, 131, 28, 11, 2, TFT_DARKGREEN);
            gfx.setTextColor(TFT_WHITE, TFT_DARKGREEN);
            gfx.setCursor(105, 133);
            gfx.print("WX");
        } else if (sel.canMessage) {
            gfx.fillRoundRect(100, 131, 32, 11, 2, TFT_NAVY);
            gfx.setTextColor(TFT_YELLOW, TFT_NAVY);
            gfx.setCursor(104, 133);
            gfx.print("MSG");
        } else if (sel.isObject) {
            gfx.fillRoundRect(100, 131, 32, 11, 2, TFT_PURPLE);
            gfx.setTextColor(TFT_WHITE, TFT_PURPLE);
            gfx.setCursor(104, 133);
            gfx.print("OBJ");
        }

        gfx.setTextSize(2);
        gfx.setTextColor(TFT_WHITE, 0x2965);
        gfx.setCursor(10, 145);
        gfx.print(sel.callsign);

        char distStr[12];
        formatDistance(sel.distanceKm, distStr, sizeof(distStr));
        gfx.setTextDatum(TR_DATUM);
        gfx.setTextColor(TFT_GREEN, 0x2965);
        gfx.drawString(distStr, 308, 145);
        gfx.setTextDatum(TL_DATUM);

        gfx.setTextSize(1);
        gfx.setTextColor(sel.comment[0] ? TFT_YELLOW : TFT_SILVER, 0x2965);
        gfx.setCursor(10, 164);
        gfx.printf("%.49s", sel.comment[0] ? sel.comment : "Sin comentario en baliza");
    } else if (rawRxCount > 0 && fltActive) {
        gfx.setTextSize(2);
        gfx.setTextColor(TFT_YELLOW, 0x2965);
        gfx.setCursor(12, 146);
        gfx.printf("Sin est. [%s]", getStationFilterShortName());
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_LIGHTGREY, 0x2965);
        gfx.setCursor(12, 165);
        gfx.print("Toca la capsula F: o tecla F para cambiar");
    } else {
        gfx.setTextSize(2);
        gfx.setTextColor(TFT_SILVER, 0x2965);
        gfx.setCursor(12, 148);
        gfx.print("Esperando paquetes...");
    }

    gfx.drawFastHLine(10, 177, 300, 0x5AEB);
    StationInfo lastRf{}, lastIs{};
    bool hasRf = _store->getLatestStationBySource(false, lastRf);
    bool hasIs = _store->getLatestStationBySource(true, lastIs);

    gfx.setTextSize(1);
    gfx.setTextColor(TFT_GREEN, 0x2965);
    gfx.setCursor(10, 184);
    gfx.printf("RF:%s", hasRf ? lastRf.callsign : "---");

    gfx.setTextColor(TFT_CYAN, 0x2965);
    gfx.setCursor(162, 184);
    gfx.printf("IS:%s", hasIs ? lastIs.callsign : "---");

    if (_stationActionModal) {
        drawStationActionModal(gfx);
    }

    drawBottomButtons(gfx, "MODO", "MAPA", _stationActionModal ? "CERRAR" : "MENU", 0x03E0);
}