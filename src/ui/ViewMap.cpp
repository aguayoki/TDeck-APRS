#include "UIManager.h"
#include <cmath>

void UIManager::clearTileAndMissingCache() {
    for (int i = 0; i < 6; i++) {
        _tileCache[i].valid = false;
    }
    for (int i = 0; i < 12; i++) {
        _missingTiles[i].retryAfterMs = 0;
    }
}

uint16_t* UIManager::getCachedTile(MapLayer layer, uint8_t zoom, int tx, int ty) {
    if (!_state->sdMounted) return nullptr;
    for (int i = 0; i < 6; i++) {
        if (_tileCache[i].valid &&
            _tileCache[i].layer == layer &&
            _tileCache[i].zoom == zoom &&
            _tileCache[i].tx == tx &&
            _tileCache[i].ty == ty) {
            return _tileCache[i].pixels;
        }
    }

    uint32_t now = millis();
    for (int i = 0; i < 12; i++) {
        if (_missingTiles[i].layer == layer &&
            _missingTiles[i].zoom == zoom &&
            _missingTiles[i].tx == tx &&
            _missingTiles[i].ty == ty &&
            now < _missingTiles[i].retryAfterMs) {
            return nullptr;
        }
    }

    // Cache de 3 columnas x 2 filas: evita thrashing cuando el visor de 320px cruza 3 teselas
    int col = ((tx % 3) + 3) % 3;
    int row = ty & 1;
    int slot = row * 3 + col;
    if (!_tileCache[slot].pixels) return nullptr;

    bool sdBusy = false;
    bool loaded = _maps->loadTileFromSd(layer, zoom, tx, ty, _tileCache[slot].pixels, &sdBusy);

    if (sdBusy) {
        // Bus SPI/SD ocupado por Core 0: no marcar como faltante ni disparar descarga
        _needsFullRedraw = true;
        return nullptr;
    }

    _tileCache[slot].tx = tx;
    _tileCache[slot].ty = ty;
    _tileCache[slot].zoom = zoom;
    _tileCache[slot].layer = layer;
    _tileCache[slot].valid = loaded;

    if (loaded) {
        return _tileCache[slot].pixels;
    }

    static uint8_t missIdx = 0;
    _missingTiles[missIdx].layer = layer;
    _missingTiles[missIdx].zoom = zoom;
    _missingTiles[missIdx].tx = tx;
    _missingTiles[missIdx].ty = ty;
    _missingTiles[missIdx].retryAfterMs = now + 3500;
    missIdx = (missIdx + 1) % 12;
    _state->mapNeedsFetch = true;
    return nullptr;
}

void UIManager::openMapCenteredOn(const StationInfo& st) {
    double myLat = _state->hasValidPosition ? _state->lat : _state->manualLat;
    double myLon = _state->hasValidPosition ? _state->lon : _state->manualLon;

    double totalPx = (double)(1 << _mapZoom) * 256.0;
    int64_t myGx = (int64_t)floor((myLon + 180.0) / 360.0 * totalPx);
    int64_t myGy = (int64_t)floor((1.0 - asinh(tan(radians(myLat))) / M_PI) / 2.0 * totalPx);

    int64_t stGx = (int64_t)floor((st.lon + 180.0) / 360.0 * totalPx);
    int64_t stGy = (int64_t)floor((1.0 - asinh(tan(radians(st.lat))) / M_PI) / 2.0 * totalPx);

    _mapPanX = (int32_t)(stGx - myGx);
    _mapPanY = (int32_t)(stGy - myGy);

    strncpy(_selectedMapCallsign, st.callsign, sizeof(_selectedMapCallsign) - 1);
    _selectedMapCallsign[sizeof(_selectedMapCallsign) - 1] = '\0';
    _currentView = ActiveView::TACTICAL_MAP;
}

void UIManager::drawChevronArrow(TFT_eSprite& gfx, int cx, int cy, float bearingDeg,
                                 int radius, uint16_t fillCol, uint16_t outlineCol) {
    float rad = radians(bearingDeg);
    int tipX = cx + (int)round(sin(rad) * radius);
    int tipY = cy - (int)round(cos(rad) * radius);

    int leftX = cx + (int)round(sin(rad + 2.42f) * (radius * 0.85f));
    int leftY = cy - (int)round(cos(rad + 2.42f) * (radius * 0.85f));

    int rightX = cx + (int)round(sin(rad - 2.42f) * (radius * 0.85f));
    int rightY = cy - (int)round(cos(rad - 2.42f) * (radius * 0.85f));

    int notchX = cx + (int)round(sin(rad + M_PI) * (radius * 0.25f));
    int notchY = cy - (int)round(cos(rad + M_PI) * (radius * 0.25f));

    gfx.fillTriangle(tipX, tipY, leftX, leftY, notchX, notchY, fillCol);
    gfx.fillTriangle(tipX, tipY, rightX, rightY, notchX, notchY, fillCol);
    gfx.drawLine(tipX, tipY, leftX, leftY, outlineCol);
    gfx.drawLine(tipX, tipY, rightX, rightY, outlineCol);
    gfx.drawLine(leftX, leftY, notchX, notchY, outlineCol);
    gfx.drawLine(rightX, rightY, notchX, notchY, outlineCol);
}

void UIManager::drawTacticalMapView(TFT_eSprite& gfx) {
    const UiStrings& tr = uiStr(_state->uiLang);
    double lat = _state->hasValidPosition ? _state->lat : _state->manualLat;
    double lon = _state->hasValidPosition ? _state->lon : _state->manualLon;

    double totalPx = (double)(1 << _mapZoom) * 256.0;
    int64_t gpsGx = (int64_t)floor((lon + 180.0) / 360.0 * totalPx);
    double latRad = radians(lat);
    int64_t gpsGy = (int64_t)floor((1.0 - asinh(tan(latRad)) / M_PI) / 2.0 * totalPx);

    int64_t centerGx = gpsGx + _mapPanX;
    int64_t centerGy = gpsGy + _mapPanY;

    _state->mapCenterLon = ((double)centerGx / totalPx) * 360.0 - 180.0;
    double mercN = M_PI - 2.0 * M_PI * ((double)centerGy / totalPx);
    _state->mapCenterLat = degrees(atan(sinh(mercN)));
    _state->mapZoom = _mapZoom;

    int64_t viewGx0 = centerGx - 160;
    int64_t viewGy0 = centerGy - 90;

    gfx.fillRect(0, 24, 320, 180, 0x10A2);

    uint16_t* dst = (uint16_t*)gfx.getPointer();
    int baseTx = (int)(viewGx0 >> 8);
    int baseTy = (int)(viewGy0 >> 8);
    // Una ventana de 320px cruza 3 columnas cuando (viewGx0 & 255) > 192
    int endTx = (int)((viewGx0 + 319) >> 8);
    int endTy = (int)((viewGy0 + 179) >> 8);
    int maxTile = (1 << _mapZoom) - 1;
    int tilesLoaded = 0;

    if (dst) {
        for (int ty = baseTy; ty <= endTy; ty++) {
            if (ty < 0 || ty > maxTile) continue;
            for (int tx = baseTx; tx <= endTx; tx++) {
                if (tx < 0 || tx > maxTile) continue;
                uint16_t* tilePixels = getCachedTile(_state->mapLayer, _mapZoom, tx, ty);
                if (!tilePixels) continue;

                tilesLoaded++;
                int64_t tileGx0 = (int64_t)tx << 8;
                int64_t tileGy0 = (int64_t)ty << 8;

                int64_t ix0 = max(viewGx0, tileGx0);
                int64_t iy0 = max(viewGy0, tileGy0);
                int64_t ix1 = min(viewGx0 + 320, tileGx0 + 256);
                int64_t iy1 = min(viewGy0 + 180, tileGy0 + 256);

                if (ix1 > ix0 && iy1 > iy0) {
                    int copyW = (int)(ix1 - ix0);
                    int copyH = (int)(iy1 - iy0);
                    int srcX = (int)(ix0 - tileGx0);
                    int srcY = (int)(iy0 - tileGy0);
                    int dstX = (int)(ix0 - viewGx0);
                    int dstY = 24 + (int)(iy0 - viewGy0);

                    for (int r = 0; r < copyH; r++) {
                        memcpy(&dst[(dstY + r) * 320 + dstX],
                               &tilePixels[(srcY + r) * 256 + srcX],
                               copyW * sizeof(uint16_t));
                    }
                }
            }
        }
    }

    if (tilesLoaded == 0) {
        gfx.setTextDatum(MC_DATUM);
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_YELLOW, 0x10A2);
        gfx.drawString(_state->sdMounted ? tr.mapNoTile : tr.mapNoSd, 160, 110);
        gfx.setTextDatum(TL_DATUM);
    }

    // Capsula izquierda: capa activa + zoom (tocar para ciclar capas habilitadas)
    gfx.fillRoundRect(4, 26, 90, 18, 4, TFT_BLACK);
    gfx.drawRoundRect(4, 26, 90, 18, 4, TFT_DARKCYAN);
    gfx.setTextSize(1);
    gfx.setTextColor(TFT_CYAN, TFT_BLACK);
    gfx.setTextDatum(MC_DATUM);
    char lyrHud[16];
    snprintf(lyrHud, sizeof(lyrHud), "%s Z:%d",
             _maps->getLayerShortName(_state->mapLayer), _mapZoom);
    gfx.drawString(lyrHud, 49, 35);

    // Capsula central: filtro global de estaciones (tocar o tecla F)
    size_t fltCount = getFilteredStationCount();
    bool fltActive = (_stationFilter != StationFilter::ALL);
    uint16_t fltBg = fltActive ? 0x0210 : TFT_BLACK;
    uint16_t fltBorder = fltActive ? TFT_YELLOW : TFT_DARKGREY;
    uint16_t fltFg = fltActive ? TFT_YELLOW : TFT_LIGHTGREY;
    gfx.fillRoundRect(98, 26, 86, 18, 4, fltBg);
    gfx.drawRoundRect(98, 26, 86, 18, 4, fltBorder);
    gfx.setTextColor(fltFg, fltBg);
    char fltHud[18];
    if (fltActive) {
        snprintf(fltHud, sizeof(fltHud), "%s:%u", getStationFilterShortName(), (unsigned)fltCount);
    } else {
        snprintf(fltHud, sizeof(fltHud), "%s", tr.mapFltAll);
    }
    gfx.drawString(fltHud, 141, 35);
    gfx.setTextDatum(TL_DATUM);

    gfx.fillRect(188, 26, 128, 14, TFT_BLACK);
    gfx.setTextColor(TFT_WHITE, TFT_BLACK);
    gfx.setCursor(192, 29);
    gfx.print(tr.mapHint);

    if (_state->hasTarget) {
        char tgtDist[12];
        formatDistance(_state->targetDistanceKm, tgtDist, sizeof(tgtDist));
        gfx.fillRoundRect(4, 47, 192, 22, 4, TFT_BLACK);
        gfx.drawRoundRect(4, 47, 192, 22, 4, TFT_RED);
        drawChevronArrow(gfx, 16, 58, _state->targetBearingDeg, 8, TFT_RED, TFT_WHITE);
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_WHITE, TFT_BLACK);
        gfx.setCursor(28, 54);
        gfx.printf("%s %s %.0f [x]", _state->targetCallsign, tgtDist, _state->targetBearingDeg);
    }

    int mySx = (int)(gpsGx - viewGx0);
    int mySy = 24 + (int)(gpsGy - viewGy0);
    if (mySx >= 4 && mySx <= 315 && mySy >= 28 && mySy <= 198) {
        gfx.fillCircle(mySx, mySy, 5, TFT_RED);
        gfx.drawCircle(mySx, mySy, 7, TFT_WHITE);

        float hdgRad = radians(_state->lastValidHeading);
        int hdgCx = mySx + (int)round(sin(hdgRad) * 15.0f);
        int hdgCy = mySy - (int)round(cos(hdgRad) * 15.0f);
        drawChevronArrow(gfx, hdgCx, hdgCy, _state->lastValidHeading, 7, 0x04FF, TFT_WHITE);
    }

    _visiblePinCount = 0;
    size_t stCount = _store->getStationCount();
    for (size_t i = 0; i < stCount; i++) {
        StationInfo st{};
        if (!_store->getStation(i, st)) continue;

        bool isSel = (strcasecmp(_selectedMapCallsign, st.callsign) == 0);
        bool isTgt = (_state->hasTarget && strcasecmp(_state->targetCallsign, st.callsign) == 0);
        // El Target activo siempre se muestra en el mapa, aunque no pase el filtro global
        if (!isTgt && !matchesStationFilter(st)) continue;

        int64_t stGx = (int64_t)floor((st.lon + 180.0) / 360.0 * totalPx);
        double stLatRad = radians(st.lat);
        int64_t stGy = (int64_t)floor((1.0 - asinh(tan(stLatRad)) / M_PI) / 2.0 * totalPx);

        int sx = (int)(stGx - viewGx0);
        int sy = 24 + (int)(stGy - viewGy0);

        if (sx >= 6 && sx <= 314 && sy >= 30 && sy <= 196) {
            int pinSlot = -1;
            if (_visiblePinCount < 24) {
                pinSlot = _visiblePinCount++;
            } else if (isTgt) {
                pinSlot = 23; // Garantiza que el Target siempre sea tocable
            }
            if (pinSlot >= 0) {
                _visiblePins[pinSlot].sx = sx;
                _visiblePins[pinSlot].sy = sy;
                strncpy(_visiblePins[pinSlot].callsign, st.callsign, 11);
                _visiblePins[pinSlot].callsign[11] = '\0';
            }
            uint16_t pinCol = isTgt ? TFT_RED : (st.isObject ? TFT_MAGENTA : (st.canMessage ? TFT_GREEN : TFT_BLUE));
            gfx.fillCircle(sx, sy, (isSel || isTgt) ? 6 : 4, pinCol);
            gfx.drawCircle(sx, sy, (isSel || isTgt) ? 8 : 5, isTgt ? TFT_RED : (isSel ? TFT_YELLOW : TFT_WHITE));

            int labelX = (sx > 245) ? (sx - 60) : (sx + 6);
            gfx.setTextSize(1);
            gfx.setTextColor(isTgt ? TFT_WHITE : TFT_BLACK, isTgt ? TFT_RED : (isSel ? TFT_YELLOW : TFT_WHITE));
            gfx.setCursor(labelX, sy - 3);
            gfx.print(st.callsign);
        }
    }

    if (_selectedMapCallsign[0] != '\0') {
        StationInfo det{};
        if (_store->findStation(_selectedMapCallsign, det)) {
            gfx.fillRoundRect(10, 132, 300, 70, 6, 0x18E3);
            gfx.drawRoundRect(10, 132, 300, 70, 6, TFT_YELLOW);

            char distStr[12];
            formatDistance(det.distanceKm, distStr, sizeof(distStr));

            gfx.setTextSize(1);
            gfx.setTextColor(TFT_YELLOW, 0x18E3);
            gfx.setCursor(16, 137);
            gfx.printf("%s [%s%s] %s %.0f",
                       det.callsign,
                       det.viaInternet ? "IS" : "RF",
                       det.isObject ? "/OBJ" : "",
                       distStr,
                       det.bearingDeg);

            gfx.setTextColor(TFT_WHITE, 0x18E3);
            const char* cTxt = det.comment[0] ? det.comment : tr.noComment;
            size_t cLen = strlen(cTxt);
            if (cLen <= 48) {
                gfx.setCursor(16, 153);
                gfx.printf("%.48s", cTxt);
            } else {
                char ln1[49], ln2[49];
                size_t l1 = min((size_t)48, cLen);
                memcpy(ln1, cTxt, l1); ln1[l1] = '\0';
                size_t remLen = (cLen > l1) ? min((size_t)48, cLen - l1) : 0;
                memcpy(ln2, cTxt + l1, remLen); ln2[remLen] = '\0';
                gfx.setCursor(16, 149);
                gfx.print(ln1);
                if (remLen > 0) { gfx.setCursor(16, 160); gfx.print(ln2); }
            }

            uint16_t chatBg = det.canMessage ? 0x03E0 : 0x2104;
            uint16_t chatFg = det.canMessage ? TFT_WHITE : TFT_DARKGREY;
            gfx.fillRoundRect(16, 174, 90, 22, 4, chatBg);
            if (!det.canMessage) gfx.drawRoundRect(16, 174, 90, 22, 4, 0x4208);
            gfx.fillRoundRect(115, 174, 90, 22, 4, TFT_DARKCYAN);
            gfx.fillRoundRect(214, 174, 90, 22, 4, TFT_MAROON);

            gfx.setTextDatum(MC_DATUM);
            gfx.setTextColor(chatFg, chatBg);
            gfx.drawString(det.canMessage ? tr.mapChatBtn : tr.modalNoMsg, 61, 185);
            gfx.setTextColor(TFT_WHITE, TFT_DARKCYAN);
            gfx.drawString(tr.modalTarget, 160, 185);
            gfx.setTextColor(TFT_WHITE, TFT_MAROON);
            gfx.drawString(tr.btnClose, 259, 185);
            gfx.setTextDatum(TL_DATUM);
        }
    }

    drawBottomButtons(gfx, "ZOOM -", "ZOOM +", tr.btnBack, 0x2965);
}