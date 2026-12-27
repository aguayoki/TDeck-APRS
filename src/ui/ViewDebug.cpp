#include "UIManager.h"
#include "defaults.h"
#include <SD.h>

static const char* debugFilterLabel(DebugFilter f, uint8_t lang) {
    switch (f) {
        case DebugFilter::RF:  return "RF";
        case DebugFilter::IS:  return "IS";
        case DebugFilter::GPS: return "GPS";
        case DebugFilter::ERR: return "ERR";
        default:               return uiStr(lang).dbgAll;
    }
}

static char debugCatChar(DebugCat c) {
    switch (c) {
        case DebugCat::RF:  return 'R';
        case DebugCat::IS:  return 'I';
        case DebugCat::GPS: return 'G';
        default:            return 'S';
    }
}

static uint16_t debugEntryColor(const DebugEntry& e) {
    if (e.isError) return TFT_RED;
    switch (e.cat) {
        case DebugCat::RF:  return TFT_GREEN;
        case DebugCat::IS:  return TFT_CYAN;
        case DebugCat::GPS: return TFT_YELLOW;
        default:            return TFT_LIGHTGREY;
    }
}

void UIManager::openDebugView() {
    _debugViewActive = true;
    _debugScrollOffset = 0;
    _debugPaused = false;
    _lastDebugVersion = DebugLog::getVersion();
    _stationActionModal = false;
    _sosConfirmModal = false;
    _wifiScanModal = false;
    _newChatModal = false;
    _editingPeer = false;
    _editingSetting = false;
    _needsFullRedraw = true;
}

void UIManager::saveDebugLogToSd() {
    if (!_state->sdMounted || !_spiMutex) {
        showToast(uiStr(_state->uiLang).dbgNeedSd);
        return;
    }

    char savedName[24] = "";
    bool ok = false;

    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        if (!SD.exists("/debug")) {
            SD.mkdir("/debug");
        }

        char filePath[40];
        uint16_t idx = 1;
        while (idx < 999) {
            snprintf(filePath, sizeof(filePath), "/debug/dbg_%04u.txt", idx);
            if (!SD.exists(filePath)) break;
            idx++;
        }

        File f = SD.open(filePath, FILE_WRITE);
        if (f) {
            bool writeOk = true;
            char outBuf[512];
            size_t outLen = 0;

            auto flushBuf = [&]() {
                if (!writeOk || outLen == 0) return;
                if (f.write((const uint8_t*)outBuf, outLen) != outLen) {
                    writeOk = false;
                }
                outLen = 0;
            };
            auto appendChunk = [&](const char* data, size_t len) {
                while (writeOk && len > 0) {
                    size_t space = sizeof(outBuf) - outLen;
                    if (space == 0) {
                        flushBuf();
                        space = sizeof(outBuf);
                    }
                    size_t take = min(space, len);
                    memcpy(outBuf + outLen, data, take);
                    outLen += take;
                    data += take;
                    len -= take;
                }
            };

            DebugStats st = DebugLog::getStats();
            char line[200];
            int n = snprintf(line, sizeof(line),
                             "# TDeck-APRS Debug Log\n"
                             "# FW=v%s\n"
                             "# LoRaInit=%d RxBoost=%d RX=%lu ERR=%lu TX=%lu IS_TX=%lu IS_RX=%lu\n"
                             "# GPS=%lu NMEA=%lu\n\n",
                             FW_VERSION,
                             st.loraInitCode, st.rxBoostCode,
                             (unsigned long)st.rfRxOk, (unsigned long)st.rfRxErr,
                             (unsigned long)st.rfTxOk, (unsigned long)st.isTxOk,
                             (unsigned long)st.isRxOk,
                             (unsigned long)_state->gpsBaudRate,
                             (unsigned long)_state->nmeaSentences);
            if (n > 0) appendChunk(line, min((size_t)n, sizeof(line) - 1));

            size_t total = DebugLog::getFilteredCount(DebugFilter::ALL);
            DebugEntry e{};
            for (size_t i = 0; i < total && writeOk; i++) {
                if (!DebugLog::getFilteredEntry(DebugFilter::ALL, i, e)) break;
                n = snprintf(line, sizeof(line), "[%lu][%c]%s %s\n",
                             (unsigned long)(e.ms / 1000UL),
                             debugCatChar(e.cat),
                             e.isError ? "[ERR]" : "",
                             e.text);
                if (n > 0) appendChunk(line, min((size_t)n, sizeof(line) - 1));
            }
            flushBuf();
            f.flush();
            f.close();

            if (writeOk) {
                snprintf(savedName, sizeof(savedName), "dbg_%04u.txt", idx);
                savedName[sizeof(savedName) - 1] = '\0';
                ok = true;
            } else {
                SD.remove(filePath);
            }
        }
        xSemaphoreGive(_spiMutex);
    }

    if (ok) {
        if (_audio) _audio->play(TonePattern::TX_CLICK);
        char toast[36];
        snprintf(toast, sizeof(toast), uiStr(_state->uiLang).dbgLogSavedFmt, savedName);
        showToast(toast);
    } else {
        showToast(uiStr(_state->uiLang).dbgLogErr);
    }
}

void UIManager::drawDebugView(TFT_eSprite& gfx) {
    const UiStrings& tr = uiStr(_state->uiLang);
    DebugStats st = DebugLog::getStats();
    size_t total = DebugLog::getFilteredCount(_debugFilter);
    _lastDebugVersion = DebugLog::getVersion();

    if (total == 0) _debugScrollOffset = 0;
    else if (_debugScrollOffset >= (int)total) _debugScrollOffset = (int)total - 1;

    // Panel de telemetria de radio / GPS
    gfx.fillRoundRect(4, 25, 312, 22, 3, 0x1082);
    gfx.drawRoundRect(4, 25, 312, 22, 3, 0x2965);
    gfx.setTextSize(1);

    char initStr[10], bstStr[10];
    if (st.loraInitCode == -999) strcpy(initStr, "--");
    else snprintf(initStr, sizeof(initStr), "%d", st.loraInitCode);
    if (st.rxBoostCode == -999) strcpy(bstStr, "--");
    else snprintf(bstStr, sizeof(bstStr), "%d", st.rxBoostCode);

    gfx.setTextColor((st.loraInitCode == 0 && st.rxBoostCode == 0) ? TFT_GREEN :
                     (st.loraInitCode == -999 ? TFT_YELLOW : TFT_RED), 0x1082);
    gfx.setCursor(8, 27);
    gfx.printf("L:%s B:%s", initStr, bstStr);

    gfx.setTextColor(TFT_CYAN, 0x1082);
    gfx.setCursor(86, 27);
    if (st.hasLastRx) {
        gfx.printf("RSSI:%.0f S:%.1f", st.lastRssi, st.lastSnr);
    } else {
        gfx.print("RSSI:-- S:--");
    }

    gfx.setTextDatum(TR_DATUM);
    gfx.setTextColor(_debugPaused ? TFT_ORANGE : TFT_GREEN, 0x1082);
    gfx.drawString(_debugPaused ? tr.dbgPause : tr.dbgLive, 312, 27);
    gfx.setTextDatum(TL_DATUM);

    gfx.setTextColor(TFT_LIGHTGREY, 0x1082);
    gfx.setCursor(8, 37);
    gfx.printf("RX:%lu E:%lu TX:%lu IS:%lu G:%lu N:%lu",
               (unsigned long)st.rfRxOk,
               (unsigned long)st.rfRxErr,
               (unsigned long)st.rfTxOk,
               (unsigned long)st.isTxOk,
               (unsigned long)_state->gpsBaudRate,
               (unsigned long)_state->nmeaSentences);

    // Barra de filtros y acciones rapidas
    gfx.fillRoundRect(4, 49, 152, 15, 3, 0x18E3);
    gfx.setTextColor(TFT_CYAN, 0x18E3);
    gfx.setCursor(8, 53);
    gfx.printf("[%s] %u/%u -%d",
               debugFilterLabel(_debugFilter, _state->uiLang),
               (unsigned)total,
               (unsigned)DebugLog::kMaxEntries,
               _debugScrollOffset);

    gfx.fillRoundRect(160, 49, 72, 15, 3, TFT_MAROON);
    gfx.setTextDatum(MC_DATUM);
    gfx.setTextColor(TFT_WHITE, TFT_MAROON);
    gfx.drawString(tr.dbgClear, 196, 56);

    uint16_t logBtnBg = _state->sdMounted ? 0x03E0 : 0x2104;
    uint16_t logBtnFg = _state->sdMounted ? TFT_WHITE : TFT_DARKGREY;
    gfx.fillRoundRect(236, 49, 80, 15, 3, logBtnBg);
    if (!_state->sdMounted) gfx.drawRoundRect(236, 49, 80, 15, 3, 0x4208);
    gfx.setTextColor(logBtnFg, logBtnBg);
    gfx.drawString(_state->sdMounted ? tr.dbgSaveBtn : tr.dbgNoSdBtn, 276, 56);
    gfx.setTextDatum(TL_DATUM);

    // Area tipo terminal serie con encabezado Debug Log + version (sin desplazar botones y=49..64)
    gfx.fillRect(4, 66, 312, 138, TFT_BLACK);
    gfx.fillRect(4, 66, 312, 13, 0x1082);
    gfx.drawRect(4, 66, 312, 138, 0x2965);
    gfx.drawFastHLine(4, 78, 312, 0x2965);

    gfx.setTextSize(1);
    gfx.setTextColor(TFT_YELLOW, 0x1082);
    gfx.setCursor(8, 69);
    gfx.print("DEBUG LOG");

    char verStr[36];
    snprintf(verStr, sizeof(verStr), "v%s", FW_VERSION);
    gfx.setTextDatum(TR_DATUM);
    gfx.setTextColor(TFT_CYAN, 0x1082);
    gfx.drawString(verStr, 312, 69);
    gfx.setTextDatum(TL_DATUM);

    if (total == 0) {
        gfx.setTextColor(TFT_DARKGREY, TFT_BLACK);
        gfx.setCursor(10, 88);
        gfx.print(tr.dbgEmpty1);
        gfx.setCursor(10, 102);
        gfx.print(tr.dbgEmpty2);
        gfx.setCursor(10, 116);
        gfx.print(tr.dbgEmpty3);
    } else {
        const int kCharsPerLine = 50;
        const int kLineH = 9;
        int yBottom = 201;
        int endIdx = (int)total - 1 - _debugScrollOffset;

        for (int idx = endIdx; idx >= 0 && yBottom > 82; idx--) {
            DebugEntry e{};
            if (!DebugLog::getFilteredEntry(_debugFilter, (size_t)idx, e)) continue;

            char full[140];
            snprintf(full, sizeof(full), "%lu%c %s",
                     (unsigned long)(e.ms / 1000UL),
                     debugCatChar(e.cat),
                     e.text);

            int textLen = (int)strlen(full);
            int numLines = max(1, (textLen + kCharsPerLine - 1) / kCharsPerLine);
            if (numLines > 3) numLines = 3;

            int entryH = numLines * kLineH + 2;
            int startY = yBottom - entryH;
            if (startY < 80) break;

            gfx.setTextColor(debugEntryColor(e), TFT_BLACK);
            for (int ln = 0; ln < numLines; ln++) {
                int sStart = ln * kCharsPerLine;
                int sLen = min(kCharsPerLine, textLen - sStart);
                char lineBuf[52];
                memcpy(lineBuf, full + sStart, sLen);
                lineBuf[sLen] = '\0';
                gfx.setCursor(8, startY + ln * kLineH);
                gfx.print(lineBuf);
            }
            yBottom = startY - 1;
        }
    }

    drawBottomButtons(gfx, _debugPaused ? tr.btnLive : tr.btnPause, tr.btnFilter, tr.btnBack, TFT_DARKCYAN);
}