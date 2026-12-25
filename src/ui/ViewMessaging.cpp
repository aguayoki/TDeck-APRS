#include "UIManager.h"

void UIManager::openChatInbox() {
    _stationActionModal = false;
    _sosConfirmModal = false;
    _wifiScanModal = false;
    _editingSetting = false;
    _editingPeer = false;
    _newChatModal = false;
    _inboxRow = 0;
    _currentView = ActiveView::CHAT_INBOX;
    _needsFullRedraw = true;
}

void UIManager::selectChatPeer(const char* peer) {
    strncpy(_chatPeer, peer, sizeof(_chatPeer) - 1);
    _chatPeer[sizeof(_chatPeer) - 1] = '\0';
    _editingPeer = false;
    _newChatModal = false;
    _chatScrollOffset = 0;

    uint16_t cleared = _store->markPeerRead(_chatPeer);
    if (_state->unreadMessages >= cleared) _state->unreadMessages -= cleared;
    else _state->unreadMessages = 0;
}

void UIManager::sendCurrentMessage() {
    if (_composeText.length() == 0) return;
    if (_config->isUnconfiguredCallsign(*_state)) {
        showToast("Configura tu indicativo primero");
        return;
    }
    uint8_t seq = _store->enqueueOutgoing(_chatPeer, _composeText.c_str());
    if (seq > 0) {
        _transport->sendAprsMessagePacket(_chatPeer, _composeText.c_str(), seq);
        if (_audio) _audio->play(TonePattern::TX_CLICK);
        showToast("Mensaje enviado");
    }
    _composeText = "";
    _chatScrollOffset = 0;
    _needsFullRedraw = true;
}

void UIManager::startEditingPeer() {
    _editingPeer = true;
    _peerEditBuf = String(_chatPeer);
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
    _needsFullRedraw = true;
}

void UIManager::drawChatInboxView(TFT_eSprite& gfx) {
    uint16_t hdrBg = _editingPeer ? TFT_DARKCYAN : 0x18E3;
    gfx.fillRect(0, 25, 320, 18, hdrBg);
    gfx.setTextSize(1);

    size_t convCount = _store->getConversationCount();
    if (_editingPeer) {
        gfx.setTextColor(TFT_WHITE, hdrBg);
        gfx.setCursor(6, 30);
        gfx.printf("NUEVO CHAT PARA: %s_  (Enter = Abrir)", _peerEditBuf.c_str());
    } else {
        gfx.setTextColor(TFT_YELLOW, hdrBg);
        gfx.setCursor(6, 30);
        gfx.printf("BANDEJA DE MENSAJES (%u chats) - Click TB: Abrir", (unsigned)convCount);
    }

    if (convCount == 0 && !_editingPeer) {
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        gfx.setCursor(12, 74);
        gfx.print("No hay conversaciones guardadas en SD.");
        gfx.setCursor(12, 92);
        gfx.print("Pulsa + NUEVO o Click TB para escribir a un bot");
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
                snprintf(uStr, sizeof(uStr), "%u NUEVO", unread);
                gfx.drawString(uStr, 286, y + 10);
                gfx.setTextDatum(TL_DATUM);
            }

            gfx.setTextSize(1);
            gfx.setTextColor(TFT_LIGHTGREY, bg);
            gfx.setCursor(8, y + 19);
            gfx.printf("%.49s", preview);
        }
    }

    if (_newChatModal) {
        drawNewChatModal(gfx);
    }

    drawBottomButtons(gfx, "+ NUEVO", "BORRAR", "ATRAS", TFT_MAROON);
}

void UIManager::drawMessagingView(TFT_eSprite& gfx) {
    uint16_t hdrBg = _editingPeer ? TFT_DARKCYAN : 0x18E3;
    gfx.fillRect(0, 25, 320, 20, hdrBg);
    gfx.setTextSize(1);

    size_t curLen = _composeText.length();
    size_t rem = (curLen < kMaxChatMsgLen) ? (kMaxChatMsgLen - curLen) : 0;

    if (_editingPeer) {
        gfx.setTextColor(TFT_WHITE, hdrBg);
        gfx.setCursor(6, 31);
        gfx.printf("DESTINATARIO: %s_  (Enter = OK)", _peerEditBuf.c_str());
    } else {
        gfx.setTextColor(TFT_YELLOW, hdrBg);
        gfx.setCursor(6, 31);
        gfx.printf("PARA: %s (TB:Scroll)", _chatPeer);

        char cntBuf[24];
        snprintf(cntBuf, sizeof(cntBuf), "%u/%u (quedan %u)",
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
        int textLen = fullText.length();
        int numLines = max(1, (textLen + kCharsPerLine - 1) / kCharsPerLine);
        if (numLines > 3) numLines = 3;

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
            const char* stTag = (m.status == MsgStatus::ACKED) ? "[ACK OK]" :
                                (m.status == MsgStatus::FAILED) ? "[SIN ACK]" : "[ENVIANDO]";
            gfx.setTextColor(m.status == MsgStatus::FAILED ? TFT_ORANGE : TFT_GREEN, bgCol);
            gfx.setCursor(boxX + 6, boxY + 3);
            gfx.printf("YO -> %s %s", m.peer, stTag);
        } else {
            gfx.setTextColor(TFT_CYAN, bgCol);
            gfx.setCursor(boxX + 6, boxY + 3);
            gfx.print(m.peer);
        }

        gfx.setTextColor(TFT_WHITE, bgCol);
        for (int ln = 0; ln < numLines; ln++) {
            int sStart = ln * kCharsPerLine;
            String chunk = fullText.substring(sStart, min(textLen, sStart + kCharsPerLine));
            gfx.setCursor(boxX + 6, boxY + 13 + ln * 10);
            gfx.print(chunk);
        }

        yBottom = boxY - 4;
    }

    if (peerTotal == 0) {
        gfx.setTextSize(1);
        gfx.setTextColor(TFT_DARKGREY, TFT_BLACK);
        gfx.setCursor(10, 78);
        gfx.printf("Chat directo con %s (historial guardado en SD).", _chatPeer);
        gfx.setCursor(10, 92);
        gfx.print("Escribe el mensaje con el teclado y pulsa Enter.");
    }

    uint16_t boxBorder = _editingPeer ? TFT_DARKGREY :
                         ((rem == 0) ? TFT_RED : ((rem <= 10) ? TFT_YELLOW : TFT_WHITE));
    gfx.drawRect(4, 172, 312, 30, boxBorder);
    if (!_editingPeer && rem == 0) {
        gfx.drawRect(5, 173, 310, 28, TFT_RED);
    }
    gfx.setTextSize(2);
    gfx.setTextColor(_editingPeer ? TFT_DARKGREY : TFT_WHITE, TFT_BLACK);
    gfx.setCursor(8, 179);
    if (_editingPeer) {
        gfx.print("Escribe indicativo arriba");
    } else {
        String disp = _composeText;
        if (disp.length() > 23) disp = disp.substring(disp.length() - 23);
        gfx.print(disp + "_");
    }

    drawBottomButtons(gfx, "DEST.", "ENVIAR", "ATRAS", 0x03E0);
}