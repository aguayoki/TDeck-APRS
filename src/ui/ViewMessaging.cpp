#include "UIManager.h"
#include <ctime>

static void formatBubbleTimestamp(uint32_t epochUtc, int8_t offsetHours, char* out, size_t len) {
    if (!out || len == 0) return;
    out[0] = '\0';
    if (epochUtc < 1700000000UL) return;
    int64_t shifted = (int64_t)epochUtc + (int64_t)offsetHours * 3600LL;
    time_t localEpoch = (time_t)shifted;
    struct tm tmBuf{};
    gmtime_r(&localEpoch, &tmBuf);
    snprintf(out, len, "%02d/%02d %02d:%02d",
             tmBuf.tm_mday, tmBuf.tm_mon + 1,
             tmBuf.tm_hour, tmBuf.tm_min);
}

static int wrapBubbleLines(const String& text, int maxChars, String outLines[], int maxLines) {
    int textLen = (int)text.length();
    if (textLen <= 0) {
        outLines[0] = "";
        return 1;
    }
    int count = 0;
    int pos = 0;
    while (pos < textLen && count < maxLines) {
        if (textLen - pos <= maxChars) {
            outLines[count++] = text.substring((unsigned int)pos, (unsigned int)textLen);
            break;
        }
        int split = -1;
        int limit = pos + maxChars;
        for (int i = limit; i >= pos; i--) {
            if (text.charAt((unsigned int)i) == ' ') {
                split = i;
                break;
            }
        }
        if (split > pos) {
            outLines[count++] = text.substring((unsigned int)pos, (unsigned int)split);
            pos = split + 1;
            while (pos < textLen && text.charAt((unsigned int)pos) == ' ') {
                pos++;
            }
        } else {
            outLines[count++] = text.substring((unsigned int)pos, (unsigned int)limit);
            pos = limit;
        }
    }
    return count;
}

static void normalizeDraftPeer(const char* rawPeer, char* outPeer, size_t len) {
    if (!outPeer || len == 0) return;
    if (!rawPeer) {
        outPeer[0] = '\0';
        return;
    }
    size_t i = 0;
    while (rawPeer[i] != '\0' && isspace((unsigned char)rawPeer[i])) i++;
    size_t j = 0;
    while (rawPeer[i] != '\0' && j + 1 < len) {
        outPeer[j++] = (char)toupper((unsigned char)rawPeer[i++]);
    }
    while (j > 0 && isspace((unsigned char)outPeer[j - 1])) j--;
    outPeer[j] = '\0';

    if (strncasecmp(outPeer, "WXBOT-", 6) == 0) strcpy(outPeer, "WXBOT");
    else if (strncasecmp(outPeer, "SMSGTE-", 7) == 0) strcpy(outPeer, "SMSGTE");
    else if (strncasecmp(outPeer, "ANSRVR-", 7) == 0) strcpy(outPeer, "ANSRVR");
    else if (strncasecmp(outPeer, "WHO-IS-", 7) == 0) strcpy(outPeer, "WHO-IS");
    else if (strncasecmp(outPeer, "APSPOT-", 7) == 0) strcpy(outPeer, "APSPOT");
}

int UIManager::computeComposeSpans(const String& text, size_t maxChars,
                                   size_t outStart[2], size_t outEnd[2]) {
    size_t n = text.length();
    if (maxChars == 0 || n <= maxChars) {
        outStart[0] = 0;
        outEnd[0] = n;
        return 1;
    }

    // Busca ultimo espacio en [1, maxChars] sin descartar espacios adicionales en el salto
    int split = -1;
    for (int i = (int)maxChars; i >= 1; i--) {
        if (text.charAt((unsigned int)i) == ' ') {
            split = i;
            break;
        }
    }

    if (split > 0) {
        size_t pos1 = (size_t)split + 1U;
        if (n - pos1 <= maxChars) {
            outStart[0] = 0;
            outEnd[0] = (size_t)split;
            outStart[1] = pos1;
            outEnd[1] = n;
            return 2;
        }
    }

    // Si no hay espacio util o el salto exigiria >2 lineas, cae a corte duro para no ocultar texto
    outStart[0] = 0;
    outEnd[0] = maxChars;
    outStart[1] = maxChars;
    outEnd[1] = n;
    return 2;
}

void UIManager::saveCurrentDraft() {
    char normPeer[12];
    normalizeDraftPeer(_chatPeer, normPeer, sizeof(normPeer));
    if (normPeer[0] == '\0') return;

    int matchIdx = -1;
    int freeIdx = -1;
    int oldestIdx = 0;
    uint32_t oldestAge = 0;

    for (size_t i = 0; i < kMaxChatDrafts; i++) {
        if (_drafts[i].active && strcasecmp(_drafts[i].peer, normPeer) == 0) {
            matchIdx = (int)i;
            break;
        }
        if (!_drafts[i].active && freeIdx < 0) {
            freeIdx = (int)i;
        } else if (_drafts[i].active) {
            uint32_t age = (uint32_t)(_draftSeq - _drafts[i].lastUsedSeq);
            if (age >= oldestAge) {
                oldestAge = age;
                oldestIdx = (int)i;
            }
        }
    }

    if (_composeText.length() == 0) {
        if (matchIdx >= 0) {
            _drafts[matchIdx].active = false;
            _drafts[matchIdx].text[0] = '\0';
            _drafts[matchIdx].cursor = 0;
        }
        return;
    }

    int slot = (matchIdx >= 0) ? matchIdx : ((freeIdx >= 0) ? freeIdx : oldestIdx);
    ChatDraft& d = _drafts[slot];
    strncpy(d.peer, normPeer, sizeof(d.peer) - 1);
    d.peer[sizeof(d.peer) - 1] = '\0';
    strncpy(d.text, _composeText.c_str(), sizeof(d.text) - 1);
    d.text[sizeof(d.text) - 1] = '\0';
    size_t savedLen = strlen(d.text);
    d.cursor = (uint8_t)((_composeCursor <= savedLen) ? _composeCursor : savedLen);
    d.lastUsedSeq = ++_draftSeq;
    d.active = true;
}

void UIManager::loadDraftForPeer(const char* peer) {
    char normPeer[12];
    normalizeDraftPeer(peer, normPeer, sizeof(normPeer));

    for (size_t i = 0; i < kMaxChatDrafts; i++) {
        if (_drafts[i].active && strcasecmp(_drafts[i].peer, normPeer) == 0) {
            _composeText = String(_drafts[i].text);
            size_t len = _composeText.length();
            _composeCursor = (_drafts[i].cursor <= len) ? (size_t)_drafts[i].cursor : len;
            _drafts[i].lastUsedSeq = ++_draftSeq;
            return;
        }
    }
    _composeText = "";
    _composeCursor = 0;
}

void UIManager::clearDraftForPeer(const char* peer) {
    char normPeer[12];
    normalizeDraftPeer(peer, normPeer, sizeof(normPeer));
    if (normPeer[0] == '\0') return;

    for (size_t i = 0; i < kMaxChatDrafts; i++) {
        if (_drafts[i].active && strcasecmp(_drafts[i].peer, normPeer) == 0) {
            _drafts[i].active = false;
            _drafts[i].text[0] = '\0';
            _drafts[i].cursor = 0;
        }
    }

    char curNorm[12];
    normalizeDraftPeer(_chatPeer, curNorm, sizeof(curNorm));
    if (strcasecmp(curNorm, normPeer) == 0) {
        _composeText = "";
        _composeCursor = 0;
    }
}

bool UIManager::getDraftPreview(const char* peer, char* outText, size_t outLen) const {
    if (!outText || outLen == 0) return false;
    outText[0] = '\0';

    char normPeer[12];
    normalizeDraftPeer(peer, normPeer, sizeof(normPeer));
    if (normPeer[0] == '\0') return false;

    for (size_t i = 0; i < kMaxChatDrafts; i++) {
        if (_drafts[i].active && strcasecmp(_drafts[i].peer, normPeer) == 0 && _drafts[i].text[0] != '\0') {
            strncpy(outText, _drafts[i].text, outLen - 1);
            outText[outLen - 1] = '\0';
            return true;
        }
    }
    return false;
}

void UIManager::openChatInbox() {
    _stationActionModal = false;
    _sosConfirmModal = false;
    _wifiScanModal = false;
    _editingSetting = false;
    _editingPeer = false;
    _peerCursor = 0;
    _newChatModal = false;
    saveCurrentDraft();
    _inboxRow = 0;
    _currentView = ActiveView::CHAT_INBOX;
    _needsFullRedraw = true;
}

void UIManager::selectChatPeer(const char* peer) {
    if (!peer) return;
    char oldNorm[12];
    char newNorm[12];
    normalizeDraftPeer(_chatPeer, oldNorm, sizeof(oldNorm));
    normalizeDraftPeer(peer, newNorm, sizeof(newNorm));
    bool switchingPeer = (strcasecmp(oldNorm, newNorm) != 0);

    if (switchingPeer) {
        saveCurrentDraft();
    }
    if (peer != _chatPeer) {
        strncpy(_chatPeer, peer, sizeof(_chatPeer) - 1);
        _chatPeer[sizeof(_chatPeer) - 1] = '\0';
    }
    if (switchingPeer) {
        loadDraftForPeer(_chatPeer);
    } else if (_composeCursor > _composeText.length()) {
        _composeCursor = _composeText.length();
    }

    _editingPeer = false;
    _peerCursor = 0;
    _newChatModal = false;
    _chatScrollOffset = 0;

    uint16_t cleared = _store->markPeerRead(_chatPeer);
    if (_state->unreadMessages >= cleared) _state->unreadMessages -= cleared;
    else _state->unreadMessages = 0;
}

void UIManager::sendCurrentMessage() {
    const UiStrings& tr = uiStr(_state->uiLang);
    _composeText.trim();
    if (_composeText.length() == 0) {
        clearDraftForPeer(_chatPeer);
        showToast(tr.msgEmptyWarn);
        return;
    }
    if (_config->isUnconfiguredCallsign(*_state)) {
        showToast(tr.cfgCallFirst);
        return;
    }
    uint8_t seq = _store->enqueueOutgoing(_chatPeer, _composeText.c_str());
    if (seq > 0) {
        _transport->sendAprsMessagePacket(_chatPeer, _composeText.c_str(), seq);
        if (_audio) _audio->play(TonePattern::TX_CLICK);
        showToast(tr.msgSent);
    }
    clearDraftForPeer(_chatPeer);
    _chatScrollOffset = 0;
    _needsFullRedraw = true;
}

void UIManager::startEditingPeer() {
    _editingPeer = true;
    _peerEditBuf = String(_chatPeer);
    _peerCursor = _peerEditBuf.length();
    _needsFullRedraw = true;
}

void UIManager::commitEditingPeer() {
    _peerEditBuf.trim();
    _peerEditBuf.toUpperCase();
    if (_peerEditBuf.length() > 0) {
        selectChatPeer(_peerEditBuf.c_str());
        _currentView = ActiveView::MESSAGING;
    }
    _editingPeer = false;
    _peerCursor = 0;
    _needsFullRedraw = true;
}

void UIManager::drawChatInboxView(TFT_eSprite& gfx) {
    uint16_t hdrBg = _editingPeer ? TFT_DARKCYAN : 0x18E3;
    gfx.fillRect(0, 25, 320, 18, hdrBg);
    gfx.setTextSize(1);

    const UiStrings& tr = uiStr(_state->uiLang);
    size_t convCount = _store->getConversationCount();
    if (_editingPeer) {
        size_t pCur = (_peerCursor <= _peerEditBuf.length()) ? _peerCursor : _peerEditBuf.length();
        const int prefixX = 6;
        const int bufX = prefixX + (int)strlen(tr.inboxNewPeerHdr) * 6;
        gfx.setTextColor(TFT_WHITE, hdrBg);
        gfx.setCursor(prefixX, 30);
        gfx.print(tr.inboxNewPeerHdr);
        gfx.print(_peerEditBuf);
        gfx.print(tr.inboxEnterOpen);
        gfx.drawFastVLine(bufX + (int)pCur * 6 - 1, 29, 10, TFT_YELLOW);
    } else {
        gfx.setTextColor(TFT_YELLOW, hdrBg);
        gfx.setCursor(6, 30);
        gfx.printf(tr.inboxHdrFmt, (unsigned)convCount);
    }

    if (convCount == 0 && !_editingPeer) {
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        gfx.setCursor(12, 74);
        gfx.print(_state->sdMounted ? tr.inboxEmpty1 : tr.inboxEmpty1NoSd);
        gfx.setCursor(12, 92);
        gfx.print(tr.inboxEmpty2);
        gfx.setCursor(12, 106);
        gfx.print("(CA2RXU-15, CA3EAP-12, SMSGTE, WXBOT, WHO-IS).");
    } else {
        int startIdx = max(0, _inboxRow - 3);
        for (int row = 0; row < 5; row++) {
            int idx = startIdx + row;
            char peer[12], preview[44];
            uint16_t unread = 0;
            if (!_store->getConversationSummary(idx, peer, sizeof(peer), preview, sizeof(preview), unread)) break;

            int y = 45 + row * 31;
            uint16_t bg = (idx == _inboxRow) ? 0x2965 : 0x1082;
            gfx.fillRoundRect(4, y, 312, 29, 3, bg);

            gfx.setTextSize(2);
            gfx.setTextColor(TFT_WHITE, bg);
            gfx.setCursor(8, y + 2);
            gfx.print(peer);

            if (unread > 0) {
                gfx.fillRoundRect(262, y + 3, 48, 14, 3, TFT_RED);
                gfx.setTextDatum(MC_DATUM);
                gfx.setTextSize(1);
                gfx.setTextColor(TFT_WHITE, TFT_RED);
                char uStr[12];
                snprintf(uStr, sizeof(uStr), tr.menuNewFmt, unread);
                gfx.drawString(uStr, 286, y + 10);
                gfx.setTextDatum(TL_DATUM);
            }

            gfx.setTextSize(1);
            char draftBuf[kMaxChatMsgLen + 1];
            if (getDraftPreview(peer, draftBuf, sizeof(draftBuf))) {
                gfx.setTextColor(TFT_YELLOW, bg);
                gfx.setCursor(8, y + 19);
                gfx.printf(tr.inboxDraftFmt, draftBuf);
            } else {
                gfx.setTextColor(TFT_LIGHTGREY, bg);
                gfx.setCursor(8, y + 19);
                gfx.printf("%.49s", preview);
            }
        }
    }

    if (_newChatModal) {
        drawNewChatModal(gfx);
    }

    drawBottomButtons(gfx, tr.btnNew, tr.btnDelete, tr.btnBack, TFT_MAROON);
}

void UIManager::drawMessagingView(TFT_eSprite& gfx) {
    uint16_t hdrBg = _editingPeer ? TFT_DARKCYAN : 0x18E3;
    gfx.fillRect(0, 25, 320, 20, hdrBg);
    gfx.setTextSize(1);

    const UiStrings& tr = uiStr(_state->uiLang);
    size_t curLen = _composeText.length();
    size_t rem = (curLen < kMaxChatMsgLen) ? (kMaxChatMsgLen - curLen) : 0;

    if (_editingPeer) {
        size_t pCur = (_peerCursor <= _peerEditBuf.length()) ? _peerCursor : _peerEditBuf.length();
        const int prefixX = 6;
        const int bufX = prefixX + (int)strlen(tr.msgPeerHdr) * 6;
        gfx.setTextColor(TFT_WHITE, hdrBg);
        gfx.setCursor(prefixX, 31);
        gfx.print(tr.msgPeerHdr);
        gfx.print(_peerEditBuf);
        gfx.print("  (Enter = OK)");
        gfx.drawFastVLine(bufX + (int)pCur * 6 - 1, 30, 10, TFT_YELLOW);
    } else {
        gfx.setTextColor(TFT_YELLOW, hdrBg);
        gfx.setCursor(6, 31);
        gfx.printf(tr.msgToFmt, _chatPeer);

        char cntBuf[24];
        snprintf(cntBuf, sizeof(cntBuf), tr.msgCntFmt,
                 (unsigned)curLen, (unsigned)kMaxChatMsgLen, (unsigned)rem);

        uint16_t pillBg = (rem == 0) ? TFT_RED : ((rem <= 10) ? 0x4100 : 0x1082);
        uint16_t pillBd = (rem == 0) ? TFT_WHITE : ((rem <= 10) ? TFT_YELLOW : TFT_DARKCYAN);
        uint16_t pillTx = (rem == 0) ? TFT_WHITE : ((rem <= 10) ? TFT_YELLOW : TFT_LIGHTGREY);

        int pillW = (int)strlen(cntBuf) * 6 + 10;
        int pillX = 316 - pillW;
        gfx.fillRoundRect(pillX, 28, pillW, 14, 3, pillBg);
        gfx.drawRoundRect(pillX, 28, pillW, 14, 3, pillBd);
        gfx.setTextDatum(MC_DATUM);
        gfx.setTextColor(pillTx, pillBg);
        gfx.drawString(cntBuf, pillX + pillW / 2, 35);
        gfx.setTextDatum(TL_DATUM);
    }

    size_t peerTotal = _store->getPeerMessageCount(_chatPeer);
    int endIdx = (int)peerTotal - 1 - _chatScrollOffset;
    int yBottom = 168;
    const int kCharsPerLine = 46;

    for (int idx = endIdx; idx >= 0 && yBottom > 52; idx--) {
        AprsMessage m{};
        if (!_store->getPeerMessage(_chatPeer, idx, m)) continue;

        String fullText = String(m.text);
        String wrappedLines[3];
        int numLines = wrapBubbleLines(fullText, kCharsPerLine, wrappedLines, 3);

        int boxH = 14 + numLines * 10;
        int boxY = yBottom - boxH;
        if (boxY < 47) break;

        int boxX = m.outgoing ? 20 : 6;
        int boxW = 294;
        uint16_t bgCol = m.outgoing ? 0x0260 : 0x10A2;
        uint16_t borderCol = m.outgoing ? 0x04A0 : TFT_DARKCYAN;

        gfx.fillRoundRect(boxX, boxY, boxW, boxH, 4, bgCol);
        gfx.drawRoundRect(boxX, boxY, boxW, boxH, 4, borderCol);

        gfx.setTextSize(1);
        if (m.outgoing) {
            const char* stTag = (m.status == MsgStatus::ACKED) ? tr.msgAckOk :
                                (m.status == MsgStatus::FAILED) ? tr.msgNoAck : tr.msgSending;
            gfx.setTextColor(m.status == MsgStatus::FAILED ? TFT_ORANGE : TFT_GREEN, bgCol);
            gfx.setCursor(boxX + 6, boxY + 3);
            gfx.printf(tr.msgMeFmt, m.peer, stTag);
        } else {
            gfx.setTextColor(TFT_CYAN, bgCol);
            gfx.setCursor(boxX + 6, boxY + 3);
            gfx.print(m.peer);
        }

        char tsBuf[16];
        formatBubbleTimestamp(m.epochUtc, _state->utcOffsetHours, tsBuf, sizeof(tsBuf));
        if (tsBuf[0] != '\0') {
            int tsX = boxX + boxW - 6 - (int)strlen(tsBuf) * 6;
            gfx.setTextColor(0x9CD3, bgCol);
            gfx.setCursor(tsX, boxY + 3);
            gfx.print(tsBuf);
        }

        gfx.setTextColor(TFT_WHITE, bgCol);
        for (int ln = 0; ln < numLines; ln++) {
            gfx.setCursor(boxX + 6, boxY + 13 + ln * 10);
            gfx.print(wrappedLines[ln]);
        }

        yBottom = boxY - 4;
    }

    if (peerTotal == 0) {
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_DARKGREY, TFT_BLACK);
        gfx.setCursor(10, 78);
        gfx.printf(_state->sdMounted ? tr.msgEmpty1 : tr.msgEmpty1NoSd, _chatPeer);
        gfx.setCursor(10, 92);
        gfx.print(tr.msgEmpty2);
    }

    uint16_t boxBorder = _editingPeer ? TFT_DARKGREY :
                         ((rem == 0) ? TFT_RED : ((rem <= 10) ? TFT_YELLOW : TFT_WHITE));
    gfx.drawRect(4, 172, 312, 30, boxBorder);
    if (!_editingPeer && rem == 0) {
        gfx.drawRect(5, 173, 310, 28, TFT_RED);
    }
    gfx.setTextColor(_editingPeer ? TFT_DARKGREY : TFT_WHITE, TFT_BLACK);
    if (_editingPeer) {
        gfx.setTextSize(1);
        gfx.setCursor(8, 183);
        gfx.print(tr.msgTypePeer);
    } else {
        const size_t cCur = (_composeCursor <= curLen) ? _composeCursor : curLen;
        // NOTA UX: cambio determinista size 2 (<=25) / size 1 (>25) sin histeresis;
        // validar en pruebas de usabilidad (posible regresion futura).
        if (curLen <= kComposeSize2MaxChars) {
            gfx.setTextSize(2);
            if (curLen > 0) {
                gfx.setCursor(8, 179);
                gfx.print(_composeText);
            }
            int curX = 8 + (int)cCur * 12 - 1;
            gfx.drawFastVLine(curX, 178, 17, TFT_CYAN);
        } else {
            gfx.setTextSize(1);
            size_t outStart[2], outEnd[2];
            int lineCount = computeComposeSpans(_composeText, kComposeCharsPerLine, outStart, outEnd);
            if (outEnd[0] > outStart[0]) {
                gfx.setCursor(8, 176);
                gfx.print(_composeText.substring((unsigned int)outStart[0], (unsigned int)outEnd[0]));
            }
            if (lineCount == 2 && outEnd[1] > outStart[1]) {
                gfx.setCursor(8, 188);
                gfx.print(_composeText.substring((unsigned int)outStart[1], (unsigned int)outEnd[1]));
            }

            size_t curRow = 0;
            size_t curCol = cCur;
            if (lineCount == 2) {
                bool isSpaceBreak = (outStart[1] > outEnd[0]);
                if (isSpaceBreak ? (cCur <= outEnd[0]) : (cCur < outEnd[0])) {
                    curRow = 0;
                    curCol = cCur - outStart[0];
                } else {
                    curRow = 1;
                    curCol = (cCur >= outStart[1]) ? (cCur - outStart[1]) : 0;
                }
            }
            if (curCol > kComposeCharsPerLine) curCol = kComposeCharsPerLine;
            int curX = 8 + (int)curCol * 6 - 1;
            int curY = (curRow == 0) ? 175 : 187;
            gfx.drawFastVLine(curX, curY, 10, TFT_CYAN);
        }
    }

    drawBottomButtons(gfx, tr.btnPeer, tr.btnSend, tr.btnBack, 0x03E0);
}