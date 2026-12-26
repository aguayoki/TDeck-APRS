#include "MessageStore.h"
#include "DebugLog.h"
#include <Preferences.h>
#include <SD.h>
#include <esp_system.h>
#include <cmath>
#include <cstring>
#include <cstdlib>
#include <ctime>
#include <cctype>

bool MessageStore::begin() {
    _mutex = xSemaphoreCreateMutex();
    _stations = (StationInfo*)ps_malloc(MAX_STATIONS * sizeof(StationInfo));
    _messages = (AprsMessage*)ps_malloc(MAX_MESSAGES * sizeof(AprsMessage));
    _msgUnread = (bool*)ps_malloc(MAX_MESSAGES * sizeof(bool));
    _recentRx = (RecentRxEntry*)ps_malloc(MAX_RECENT_RX * sizeof(RecentRxEntry));

    if (!_stations) _stations = (StationInfo*)malloc(MAX_STATIONS * sizeof(StationInfo));
    if (!_messages) _messages = (AprsMessage*)malloc(MAX_MESSAGES * sizeof(AprsMessage));
    if (!_msgUnread) _msgUnread = (bool*)malloc(MAX_MESSAGES * sizeof(bool));
    if (!_recentRx) _recentRx = (RecentRxEntry*)malloc(MAX_RECENT_RX * sizeof(RecentRxEntry));

    if (_stations) memset(_stations, 0, MAX_STATIONS * sizeof(StationInfo));
    if (_messages) memset(_messages, 0, MAX_MESSAGES * sizeof(AprsMessage));
    if (_msgUnread) memset(_msgUnread, 0, MAX_MESSAGES * sizeof(bool));
    if (_recentRx) memset(_recentRx, 0, MAX_RECENT_RX * sizeof(RecentRxEntry));
    _lastRfRetryTxMs = 0;
    _lastIsRetryTxMs = 0;

    // Siembra _nextSeq UNA sola vez en el arranque (salto +17 coprimo a 99)
    // para evitar reusar {01 tras reinicios sin escribir NVS en cada mensaje TX.
    Preferences msgPrefs;
    if (msgPrefs.begin("3eap_msg", false)) {
        uint8_t savedSeq = msgPrefs.getUChar("next_seq", 0);
        if (savedSeq >= 1 && savedSeq <= 99) {
            _nextSeq = (uint8_t)(((savedSeq - 1U + 17U) % 99U) + 1U);
        } else {
            _nextSeq = (uint8_t)((esp_random() % 99U) + 1U);
        }
        msgPrefs.putUChar("next_seq", _nextSeq);
        msgPrefs.end();
    } else {
        _nextSeq = (uint8_t)((esp_random() % 99U) + 1U);
    }

    return (_mutex != nullptr && _stations != nullptr && _messages != nullptr);
}

void MessageStore::bindSd(SemaphoreHandle_t spiMutex, bool sdMounted) {
    _spiMutex = spiMutex;
    _sdMounted = sdMounted;
    if (_sdMounted) {
        loadHistoryFromSd();
    }
}

void MessageStore::sanitizeField(const char* in, char* out, size_t len) {
    size_t j = 0;
    for (size_t i = 0; in[i] != '\0' && j + 1 < len; i++) {
        char c = in[i];
        if (c == '\t' || c == '\r' || c == '\n') c = ' ';
        out[j++] = c;
    }
    out[j] = '\0';
}

static uint32_t resolveEpochUtc(uint32_t explicitEpoch) {
    if (explicitEpoch >= 1700000000UL) {
        return explicitEpoch;
    }
    if (explicitEpoch == 0) {
        time_t sysNow = time(nullptr);
        if (sysNow >= 1700000000L && (uint64_t)sysNow <= 0xFFFFFFFFULL) {
            return (uint32_t)sysNow;
        }
    }
    return 0U;
}

void MessageStore::appendMessageToSd(const AprsMessage& msg) {
    if (!_sdMounted || !_spiMutex) return;
    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(400)) != pdTRUE) {
        DebugLog::log(DebugCat::SYS, true, "Msg SD busy (append)");
        return;
    }

    if (!SD.exists("/msgs")) {
        SD.mkdir("/msgs");
    }

    bool ok = false;
    File f = SD.open("/msgs/history.tsv", FILE_APPEND);
    if (f) {
        char cleanPeer[12];
        char cleanText[68];
        sanitizeField(msg.peer, cleanPeer, sizeof(cleanPeer));
        sanitizeField(msg.text, cleanText, sizeof(cleanText));
        char row[128];
        int n = snprintf(row, sizeof(row), "%c\t%s\t%u\t%lu\t%s\n",
                         msg.outgoing ? 'O' : 'I',
                         cleanPeer,
                         (unsigned)msg.status,
                         (unsigned long)msg.epochUtc,
                         cleanText);
        if (n > 0 && (size_t)n < sizeof(row)) {
            size_t toWrite = (size_t)n;
            ok = (f.write((const uint8_t*)row, toWrite) == toWrite);
        }
        f.flush();
        f.close();
    }

    xSemaphoreGive(_spiMutex);
    if (!ok) {
        DebugLog::log(DebugCat::SYS, true, "Msg SD append err");
    }
}

void MessageStore::rewriteHistoryToSd() {
    if (!_sdMounted || !_spiMutex || !_mutex) return;

    AprsMessage* snapshot = (AprsMessage*)ps_malloc(MAX_MESSAGES * sizeof(AprsMessage));
    if (!snapshot) snapshot = (AprsMessage*)malloc(MAX_MESSAGES * sizeof(AprsMessage));
    if (!snapshot) return;

    bool gotSnap = false;
    size_t count = 0;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(150)) == pdTRUE) {
        count = _messageCount;
        if (count > 0) {
            memcpy(snapshot, _messages, count * sizeof(AprsMessage));
        }
        xSemaphoreGive(_mutex);
        gotSnap = true;
    }

    if (!gotSnap) {
        free(snapshot);
        DebugLog::log(DebugCat::SYS, true, "Msg mutex busy (rewrite)");
        return;
    }

    bool ok = false;
    bool mutexTaken = false;
    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(600)) == pdTRUE) {
        mutexTaken = true;
        if (count == 0) {
            if (SD.exists("/msgs/history.tsv.tmp")) SD.remove("/msgs/history.tsv.tmp");
            if (SD.exists("/msgs/history.tsv")) SD.remove("/msgs/history.tsv");
            ok = true;
        } else {
            if (!SD.exists("/msgs")) {
                SD.mkdir("/msgs");
            }
            const char* tmpPath = "/msgs/history.tsv.tmp";
            const char* dstPath = "/msgs/history.tsv";
            if (SD.exists(tmpPath)) SD.remove(tmpPath);
            File f = SD.open(tmpPath, FILE_WRITE);
            if (f) {
                bool writeOk = true;
                for (size_t i = 0; i < count; i++) {
                    char cleanPeer[12];
                    char cleanText[68];
                    sanitizeField(snapshot[i].peer, cleanPeer, sizeof(cleanPeer));
                    sanitizeField(snapshot[i].text, cleanText, sizeof(cleanText));
                    char row[128];
                    int n = snprintf(row, sizeof(row), "%c\t%s\t%u\t%lu\t%s\n",
                                     snapshot[i].outgoing ? 'O' : 'I',
                                     cleanPeer,
                                     (unsigned)snapshot[i].status,
                                     (unsigned long)snapshot[i].epochUtc,
                                     cleanText);
                    if (n <= 0 || (size_t)n >= sizeof(row)) { writeOk = false; break; }
                    size_t toWrite = (size_t)n;
                    if (f.write((const uint8_t*)row, toWrite) != toWrite) {
                        writeOk = false;
                        break;
                    }
                }
                f.flush();
                f.close();
                if (writeOk) {
                    if (SD.exists(dstPath)) SD.remove(dstPath);
                    ok = SD.rename(tmpPath, dstPath);
                }
                if (!ok) {
                    if (SD.exists(tmpPath)) SD.remove(tmpPath);
                }
            }
        }
        xSemaphoreGive(_spiMutex);
    }

    free(snapshot);
    if (!ok) {
        DebugLog::log(DebugCat::SYS, true,
                      mutexTaken ? "Msg SD rewrite err" : "Msg SD busy (rewrite)");
    }
}

static bool parseHistoryLine(char* line, AprsMessage& out) {
    size_t len = strlen(line);
    while (len > 0 && (line[len - 1] == '\r' || line[len - 1] == '\n' || line[len - 1] == ' ')) {
        line[--len] = '\0';
    }
    if (len < 5) return false;

    char* t1 = strchr(line, '\t');
    char* t2 = t1 ? strchr(t1 + 1, '\t') : nullptr;
    char* t3 = t2 ? strchr(t2 + 1, '\t') : nullptr;
    if (!t1 || !t2 || !t3) return false;
    char* t4 = strchr(t3 + 1, '\t');

    *t1 = '\0';
    *t2 = '\0';
    *t3 = '\0';

    bool isFiveCol = false;
    uint32_t parsedEpoch = 0U;
    if (t4) {
        // Verifica estrictamente que el 4o campo sea un epoch decimal (1..10 digitos)
        size_t eLen = (size_t)(t4 - (t3 + 1));
        if (eLen >= 1 && eLen <= 10) {
            bool allDigits = true;
            for (size_t i = 0; i < eLen; i++) {
                if (!isdigit((unsigned char)t3[1 + i])) {
                    allDigits = false;
                    break;
                }
            }
            if (allDigits) {
                *t4 = '\0';
                unsigned long long val = strtoull(t3 + 1, nullptr, 10);
                if (val <= 0xFFFFFFFFULL) {
                    isFiveCol = true;
                    parsedEpoch = (val >= 1700000000ULL) ? (uint32_t)val : 0U;
                } else {
                    *t4 = '\t';
                }
            }
        }
    }

    memset(&out, 0, sizeof(out));
    out.outgoing = (line[0] == 'O');
    strncpy(out.peer, t1 + 1, sizeof(out.peer) - 1);
    out.peer[sizeof(out.peer) - 1] = '\0';
    out.status = (MsgStatus)atoi(t2 + 1);
    if (out.outgoing && out.status == MsgStatus::PENDING) {
        out.status = MsgStatus::ACKED;
    }
    out.epochUtc = parsedEpoch;
    const char* textPtr = isFiveCol ? (t4 + 1) : (t3 + 1);
    strncpy(out.text, textPtr, sizeof(out.text) - 1);
    out.text[sizeof(out.text) - 1] = '\0';
    return true;
}

void MessageStore::loadHistoryFromSd() {
    if (!_sdMounted || !_spiMutex || !_mutex) return;

    AprsMessage* loaded = (AprsMessage*)ps_malloc(MAX_MESSAGES * sizeof(AprsMessage));
    if (!loaded) loaded = (AprsMessage*)malloc(MAX_MESSAGES * sizeof(AprsMessage));
    if (!loaded) return;

    size_t loadedCount = 0;
    bool fileOpened = false;

    // Lee a snapshot local sosteniendo SOLO _spiMutex (evita anidar _mutex dentro de _spiMutex)
    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        File f;
        if (SD.exists("/msgs/history.tsv")) {
            f = SD.open("/msgs/history.tsv", FILE_READ);
        }
        if (f && !f.isDirectory()) {
            fileOpened = true;
            uint8_t chunk[256];
            char lineBuf[160];
            size_t lineLen = 0;
            bool lineOverflow = false;

            while (f.available() > 0) {
                size_t got = f.read(chunk, sizeof(chunk));
                if (got == 0) break;
                for (size_t k = 0; k < got; k++) {
                    char ch = (char)chunk[k];
                    if (ch == '\n') {
                        if (!lineOverflow && lineLen > 0) {
                            lineBuf[lineLen] = '\0';
                            AprsMessage m{};
                            if (parseHistoryLine(lineBuf, m)) {
                                if (loadedCount >= MAX_MESSAGES) {
                                    memmove(loaded, loaded + 1, (MAX_MESSAGES - 1) * sizeof(AprsMessage));
                                    loadedCount = MAX_MESSAGES - 1;
                                }
                                loaded[loadedCount++] = m;
                            }
                        }
                        lineLen = 0;
                        lineOverflow = false;
                    } else if (ch != '\r' && !lineOverflow) {
                        if (lineLen + 1 < sizeof(lineBuf)) {
                            lineBuf[lineLen++] = ch;
                        } else {
                            lineOverflow = true;
                            lineLen = 0;
                        }
                    }
                }
            }
            if (!lineOverflow && lineLen > 0) {
                lineBuf[lineLen] = '\0';
                AprsMessage m{};
                if (parseHistoryLine(lineBuf, m)) {
                    if (loadedCount >= MAX_MESSAGES) {
                        memmove(loaded, loaded + 1, (MAX_MESSAGES - 1) * sizeof(AprsMessage));
                        loadedCount = MAX_MESSAGES - 1;
                    }
                    loaded[loadedCount++] = m;
                }
            }
        }
        if (f) f.close();
        xSemaphoreGive(_spiMutex);
    }

    if (fileOpened && xSemaphoreTake(_mutex, pdMS_TO_TICKS(200)) == pdTRUE) {
        _messageCount = loadedCount;
        if (loadedCount > 0) {
            memcpy(_messages, loaded, loadedCount * sizeof(AprsMessage));
        }
        memset(_msgUnread, 0, MAX_MESSAGES * sizeof(bool));
        xSemaphoreGive(_mutex);
    }

    free(loaded);
}

void MessageStore::upsertStation(const StationInfo& st) {
    if (!_mutex || !_stations) return;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(50)) != pdTRUE) return;

    int foundIdx = -1;
    for (size_t i = 0; i < _stationCount; i++) {
        if (strcasecmp(_stations[i].callsign, st.callsign) == 0) {
            foundIdx = (int)i;
            break;
        }
    }

    if (foundIdx >= 0) {
        bool hadMsg = _stations[foundIdx].canMessage;
        _stations[foundIdx] = st;
        if (hadMsg) _stations[foundIdx].canMessage = true;
    } else {
        if (_stationCount < MAX_STATIONS) {
            _stations[_stationCount++] = st;
        } else {
            size_t oldestIdx = 0;
            for (size_t i = 1; i < MAX_STATIONS; i++) {
                if (_stations[i].lastSeenMs < _stations[oldestIdx].lastSeenMs) {
                    oldestIdx = i;
                }
            }
            _stations[oldestIdx] = st;
        }
    }

    for (size_t i = 1; i < _stationCount; i++) {
        StationInfo key = _stations[i];
        float keyDist = (key.distanceKm >= 0.0f) ? key.distanceKm : 999999.0f;
        int j = (int)i - 1;
        while (j >= 0) {
            float curDist = (_stations[j].distanceKm >= 0.0f) ? _stations[j].distanceKm : 999999.0f;
            if (curDist <= keyDist) break;
            _stations[j + 1] = _stations[j];
            j--;
        }
        _stations[j + 1] = key;
    }

    xSemaphoreGive(_mutex);
}

void MessageStore::refreshDistances(double myLat, double myLon) {
    if (!_mutex || !_stations) return;
    if (fabs(myLat) < 0.001 && fabs(myLon) < 0.001) return;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(30)) != pdTRUE) return;

    for (size_t i = 0; i < _stationCount; i++) {
        double dLat = radians(_stations[i].lat - myLat);
        double dLon = radians(_stations[i].lon - myLon);
        double a = sin(dLat / 2) * sin(dLat / 2) +
                   cos(radians(myLat)) * cos(radians(_stations[i].lat)) * sin(dLon / 2) * sin(dLon / 2);
        _stations[i].distanceKm = (float)(6371.0 * 2.0 * atan2(sqrt(a), sqrt(1.0 - a)));

        double y = sin(dLon) * cos(radians(_stations[i].lat));
        double x = cos(radians(myLat)) * sin(radians(_stations[i].lat)) -
                   sin(radians(myLat)) * cos(radians(_stations[i].lat)) * cos(dLon);
        _stations[i].bearingDeg = fmod((degrees(atan2(y, x)) + 360.0), 360.0);
    }

    xSemaphoreGive(_mutex);
}

size_t MessageStore::getStationCount() {
    if (!_mutex) return 0;
    size_t c = 0;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        c = _stationCount;
        xSemaphoreGive(_mutex);
    }
    return c;
}

bool MessageStore::getStation(size_t idx, StationInfo& out) {
    if (!_mutex || !_stations) return false;
    bool ok = false;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        if (idx < _stationCount) {
            out = _stations[idx];
            ok = true;
        }
        xSemaphoreGive(_mutex);
    }
    return ok;
}

void MessageStore::markStationCanMessage(const char* callsign) {
    if (!_mutex || !_stations || !callsign || callsign[0] == '\0') return;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(30)) != pdTRUE) return;
    for (size_t i = 0; i < _stationCount; i++) {
        if (strcasecmp(_stations[i].callsign, callsign) == 0) {
            _stations[i].canMessage = true;
            break;
        }
    }
    xSemaphoreGive(_mutex);
}

bool MessageStore::findStation(const char* callsign, StationInfo& out) {
    if (!_mutex || !_stations) return false;
    bool ok = false;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        for (size_t i = 0; i < _stationCount; i++) {
            if (strcasecmp(_stations[i].callsign, callsign) == 0) {
                out = _stations[i];
                ok = true;
                break;
            }
        }
        xSemaphoreGive(_mutex);
    }
    return ok;
}

bool MessageStore::getLatestStationBySource(bool viaInternet, StationInfo& out) {
    if (!_mutex || !_stations) return false;
    bool ok = false;
    uint32_t newest = 0;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        for (size_t i = 0; i < _stationCount; i++) {
            if (_stations[i].viaInternet == viaInternet && _stations[i].lastSeenMs >= newest) {
                newest = _stations[i].lastSeenMs;
                out = _stations[i];
                ok = true;
            }
        }
        xSemaphoreGive(_mutex);
    }
    return ok;
}

uint8_t MessageStore::enqueueOutgoing(const char* peer, const char* text, uint32_t epochUtc) {
    if (!_mutex || !_messages) return 0;
    uint8_t seq = 0;
    AprsMessage msgCopy{};

    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        seq = _nextSeq++;
        if (_nextSeq > 99) _nextSeq = 1;

        uint32_t now = millis();
        if (now == 0) now = 1;

        AprsMessage m{};
        strncpy(m.peer, peer, sizeof(m.peer) - 1);
        m.peer[sizeof(m.peer) - 1] = '\0';
        for (size_t i = 0; m.peer[i]; i++) m.peer[i] = (char)toupper((unsigned char)m.peer[i]);
        strncpy(m.text, text, sizeof(m.text) - 1);
        m.text[sizeof(m.text) - 1] = '\0';
        m.seqNum = seq;
        m.outgoing = true;
        m.status = MsgStatus::PENDING;
        m.retries = 0;
        m.timestampMs = now;
        m.epochUtc = resolveEpochUtc(epochUtc);
        // 35 s inicial para superar la ventana antiduplicados (~30 s) de APRS-IS
        m.nextRetryMs = now + 35000UL;

        if (_messageCount >= MAX_MESSAGES) {
            memmove(_messages, _messages + 1, (MAX_MESSAGES - 1) * sizeof(AprsMessage));
            memmove(_msgUnread, _msgUnread + 1, (MAX_MESSAGES - 1) * sizeof(bool));
            _messageCount = MAX_MESSAGES - 1;
        }
        _messages[_messageCount] = m;
        _msgUnread[_messageCount] = false;
        _messageCount++;
        msgCopy = m;

        xSemaphoreGive(_mutex);
        appendMessageToSd(msgCopy);
    }
    return seq;
}

bool MessageStore::recordIncoming(const char* peer, const char* text, uint8_t seqNum, const char* rxMsgId, uint32_t epochUtc) {
    if (!_mutex || !_messages || !peer || !text) return false;
    AprsMessage msgCopy{};
    bool inserted = false;

    char cleanPeer[12];
    strncpy(cleanPeer, peer, sizeof(cleanPeer) - 1);
    cleanPeer[sizeof(cleanPeer) - 1] = '\0';
    for (size_t i = 0; cleanPeer[i]; i++) cleanPeer[i] = (char)toupper((unsigned char)cleanPeer[i]);

    char cleanText[68];
    strncpy(cleanText, text, sizeof(cleanText) - 1);
    cleanText[sizeof(cleanText) - 1] = '\0';

    char cleanId[6];
    cleanId[0] = '\0';
    if (rxMsgId && rxMsgId[0] != '\0') {
        strncpy(cleanId, rxMsgId, sizeof(cleanId) - 1);
        cleanId[sizeof(cleanId) - 1] = '\0';
    } else if (seqNum > 0) {
        snprintf(cleanId, sizeof(cleanId), "%u", (unsigned)seqNum);
    }

    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        uint32_t now = millis();
        if (now == 0) now = 1; // timestampMs == 0 se reserva para entradas cargadas desde SD

        bool isDuplicate = false;

        // 1. Deduplicacion por (peer, msgId, text) en ventana de 10 min (incluye IDs alfanumericos)
        if (cleanId[0] != '\0' && _recentRx) {
            for (size_t i = 0; i < MAX_RECENT_RX; i++) {
                const RecentRxEntry& r = _recentRx[i];
                if (r.tsMs != 0 &&
                    (now - r.tsMs) < DEDUP_ID_WINDOW_MS &&
                    r.msgId[0] != '\0' &&
                    strcasecmp(r.peer, cleanPeer) == 0 &&
                    strcmp(r.msgId, cleanId) == 0 &&
                    strcmp(r.text, cleanText) == 0) {
                    isDuplicate = true;
                    break;
                }
            }
        }

        // 2. Respaldo sobre el historial en RAM (ultimos 64):
        //    - con seqNum > 0: 10 min (si no habia _recentRx)
        //    - sin msgId: 60 s por (peer, text)
        if (!isDuplicate) {
            int stopIdx = (int)_messageCount - 64;
            if (stopIdx < 0) stopIdx = 0;
            for (int i = (int)_messageCount - 1; i >= stopIdx; i--) {
                const AprsMessage& hm = _messages[i];
                if (hm.outgoing || hm.timestampMs == 0) continue;
                if (strcasecmp(hm.peer, cleanPeer) != 0) continue;
                if (strcmp(hm.text, cleanText) != 0) continue;

                uint32_t age = now - hm.timestampMs;
                if (cleanId[0] != '\0') {
                    if (seqNum > 0 && hm.seqNum == seqNum && age < DEDUP_ID_WINDOW_MS) {
                        isDuplicate = true;
                        break;
                    }
                } else if (age < DEDUP_TEXT_WINDOW_MS) {
                    isDuplicate = true;
                    break;
                }
            }
        }

        if (!isDuplicate) {
            if (_recentRx) {
                RecentRxEntry& slot = _recentRx[_recentRxIdx];
                strncpy(slot.peer, cleanPeer, sizeof(slot.peer) - 1);
                slot.peer[sizeof(slot.peer) - 1] = '\0';
                strncpy(slot.msgId, cleanId, sizeof(slot.msgId) - 1);
                slot.msgId[sizeof(slot.msgId) - 1] = '\0';
                strncpy(slot.text, cleanText, sizeof(slot.text) - 1);
                slot.text[sizeof(slot.text) - 1] = '\0';
                slot.tsMs = now;
                _recentRxIdx = (_recentRxIdx + 1) % MAX_RECENT_RX;
            }

            AprsMessage m{};
            strncpy(m.peer, cleanPeer, sizeof(m.peer) - 1);
            m.peer[sizeof(m.peer) - 1] = '\0';
            strncpy(m.text, cleanText, sizeof(m.text) - 1);
            m.text[sizeof(m.text) - 1] = '\0';
            m.seqNum = seqNum;
            m.outgoing = false;
            m.status = MsgStatus::RECEIVED;
            m.timestampMs = now;
            m.epochUtc = resolveEpochUtc(epochUtc);

            if (_messageCount >= MAX_MESSAGES) {
                memmove(_messages, _messages + 1, (MAX_MESSAGES - 1) * sizeof(AprsMessage));
                memmove(_msgUnread, _msgUnread + 1, (MAX_MESSAGES - 1) * sizeof(bool));
                _messageCount = MAX_MESSAGES - 1;
            }
            _messages[_messageCount] = m;
            _msgUnread[_messageCount] = true;
            _messageCount++;
            msgCopy = m;
            inserted = true;
        }

        xSemaphoreGive(_mutex);
    }

    if (inserted) {
        appendMessageToSd(msgCopy);
    }
    return inserted;
}

bool MessageStore::markAcked(const char* peer, uint8_t seqNum) {
    if (!_mutex || !_messages || !peer || peer[0] == '\0') return false;
    bool changed = false;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(30)) == pdTRUE) {
        for (int i = (int)_messageCount - 1; i >= 0; i--) {
            if (_messages[i].outgoing && _messages[i].seqNum == seqNum &&
                (peerMatches(_messages[i].peer, peer) || peerMatches(peer, _messages[i].peer))) {
                if (_messages[i].status != MsgStatus::ACKED) {
                    _messages[i].status = MsgStatus::ACKED;
                    changed = true;
                }
                break;
            }
        }
        xSemaphoreGive(_mutex);
    }
    return changed;
}

void MessageStore::markRejected(const char* peer, uint8_t seqNum) {
    if (!_mutex || !_messages || !peer || peer[0] == '\0') return;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(30)) == pdTRUE) {
        for (int i = (int)_messageCount - 1; i >= 0; i--) {
            if (_messages[i].outgoing && _messages[i].seqNum == seqNum &&
                (peerMatches(_messages[i].peer, peer) || peerMatches(peer, _messages[i].peer))) {
                _messages[i].status = MsgStatus::FAILED;
                break;
            }
        }
        xSemaphoreGive(_mutex);
    }
}

bool MessageStore::getNextDueRetry(AprsMessage& out, bool (*isRfPeerCb)(const char*)) {
    if (!_mutex || !_messages) return false;
    bool found = false;
    uint32_t now = millis();
    if (now == 0) now = 1;

    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(30)) == pdTRUE) {
        for (size_t i = 0; i < _messageCount; i++) {
            if (!_messages[i].outgoing ||
                _messages[i].status != MsgStatus::PENDING ||
                (int32_t)(now - _messages[i].nextRetryMs) < 0) {
                continue;
            }

            if (_messages[i].retries >= 3) {
                _messages[i].status = MsgStatus::FAILED;
                continue;
            }

            bool useRf = isRfPeerCb ? isRfPeerCb(_messages[i].peer) : true;

            // En rutas RF/iGate el primer reintento espera 60 s desde el envio inicial
            // sin consumir intentos (los ACKs en doble iGate tardan 13-25 s).
            if (useRf && _messages[i].retries == 0 && _messages[i].timestampMs != 0) {
                uint32_t elapsed = now - _messages[i].timestampMs;
                if (elapsed < RF_RETRY_INITIAL_MS) {
                    _messages[i].nextRetryMs = _messages[i].timestampMs + RF_RETRY_INITIAL_MS;
                    continue;
                }
            }

            // Espaciado minimo entre reintentos para evitar rafagas (8 s en RF, 2 s en IS)
            uint32_t lastTxMs = useRf ? _lastRfRetryTxMs : _lastIsRetryTxMs;
            uint32_t minGapMs = useRf ? RF_MIN_RETRY_GAP_MS : IS_MIN_RETRY_GAP_MS;
            if (lastTxMs != 0 && (now - lastTxMs) < minGapMs) {
                continue;
            }

            _messages[i].retries++;
            // Backoff: IS puro 35/70/120 s (~5.75 min), rutas RF/iGate 60/120/180 s (9 min)
            static const uint32_t kIsRetryDelaysMs[3] = {70000UL, 120000UL, 120000UL};
            static const uint32_t kRfRetryDelaysMs[3] = {120000UL, 180000UL, 180000UL};
            const uint32_t* delays = useRf ? kRfRetryDelaysMs : kIsRetryDelaysMs;
            _messages[i].nextRetryMs = now + delays[_messages[i].retries - 1];

            if (useRf) _lastRfRetryTxMs = now;
            else _lastIsRetryTxMs = now;

            out = _messages[i];
            found = true;
            break;
        }
        xSemaphoreGive(_mutex);
    }
    return found;
}

size_t MessageStore::getMessageCount() {
    if (!_mutex) return 0;
    size_t c = 0;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        c = _messageCount;
        xSemaphoreGive(_mutex);
    }
    return c;
}

bool MessageStore::getMessage(size_t idx, AprsMessage& out) {
    if (!_mutex || !_messages) return false;
    bool ok = false;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(20)) == pdTRUE) {
        if (idx < _messageCount) {
            out = _messages[idx];
            ok = true;
        }
        xSemaphoreGive(_mutex);
    }
    return ok;
}

bool MessageStore::peerMatches(const char* msgPeer, const char* filterPeer) {
    if (!msgPeer || !filterPeer) return false;
    if (strcasecmp(msgPeer, filterPeer) == 0) return true;

    // WHO-IS contiene un guion en el nombre base, pero se agrupa bajo "WHO-IS" en bandeja
    if (strcasecmp(filterPeer, "WHO-IS") == 0 &&
        strncasecmp(msgPeer, "WHO-IS-", 7) == 0) {
        return true;
    }

    if (strchr(filterPeer, '-') == nullptr) {
        char root[12];
        strncpy(root, msgPeer, sizeof(root) - 1);
        root[sizeof(root) - 1] = '\0';
        char* dash = strchr(root, '-');
        if (dash) *dash = '\0';
        if (strcasecmp(root, filterPeer) == 0) return true;
    }
    return false;
}

void MessageStore::normalizeConversationPeer(const char* rawPeer, char* outPeer, size_t len) {
    strncpy(outPeer, rawPeer, len - 1);
    outPeer[len - 1] = '\0';

    if (strncasecmp(outPeer, "WXBOT-", 6) == 0) strcpy(outPeer, "WXBOT");
    else if (strncasecmp(outPeer, "SMSGTE-", 7) == 0) strcpy(outPeer, "SMSGTE");
    else if (strncasecmp(outPeer, "ANSRVR-", 7) == 0) strcpy(outPeer, "ANSRVR");
    else if (strncasecmp(outPeer, "WHO-IS-", 7) == 0) strcpy(outPeer, "WHO-IS");
    else if (strncasecmp(outPeer, "APSPOT-", 7) == 0) strcpy(outPeer, "APSPOT");
}

size_t MessageStore::getConversationCount() {
    if (!_mutex || !_messages) return 0;
    char peers[32][12];
    size_t count = 0;

    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(30)) == pdTRUE) {
        for (int i = (int)_messageCount - 1; i >= 0; i--) {
            char norm[12];
            normalizeConversationPeer(_messages[i].peer, norm, sizeof(norm));
            bool exists = false;
            for (size_t p = 0; p < count; p++) {
                if (strcasecmp(peers[p], norm) == 0) {
                    exists = true;
                    break;
                }
            }
            if (!exists && count < 32) {
                strcpy(peers[count++], norm);
            }
        }
        xSemaphoreGive(_mutex);
    }
    return count;
}

bool MessageStore::getConversationSummary(size_t convIdx, char* outPeer, size_t peerLen,
                                          char* outPreview, size_t prevLen, uint16_t& outUnread) {
    if (!_mutex || !_messages) return false;
    char peers[32][12];
    char previews[32][44];
    uint16_t unread[32] = {0};
    size_t count = 0;
    bool ok = false;

    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(30)) == pdTRUE) {
        // Iterar desde el más reciente hacia atrás para ordenar la bandeja por actividad reciente
        for (int i = (int)_messageCount - 1; i >= 0; i--) {
            char norm[12];
            normalizeConversationPeer(_messages[i].peer, norm, sizeof(norm));
            int found = -1;
            for (size_t p = 0; p < count; p++) {
                if (strcasecmp(peers[p], norm) == 0) {
                    found = (int)p;
                    break;
                }
            }
            if (found < 0 && count < 32) {
                found = (int)count;
                strcpy(peers[count], norm);
                snprintf(previews[count], sizeof(previews[0]), "%s%s",
                         _messages[i].outgoing ? "Yo: " : "",
                         _messages[i].text);
                count++;
            }
            if (found >= 0 && _msgUnread[i]) {
                unread[found]++;
            }
        }
        if (convIdx < count) {
            strncpy(outPeer, peers[convIdx], peerLen - 1);
            outPeer[peerLen - 1] = '\0';
            strncpy(outPreview, previews[convIdx], prevLen - 1);
            outPreview[prevLen - 1] = '\0';
            outUnread = unread[convIdx];
            ok = true;
        }
        xSemaphoreGive(_mutex);
    }
    return ok;
}

size_t MessageStore::getPeerMessageCount(const char* peer) {
    if (!_mutex || !_messages) return 0;
    size_t count = 0;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(25)) == pdTRUE) {
        for (size_t i = 0; i < _messageCount; i++) {
            if (peerMatches(_messages[i].peer, peer)) {
                count++;
            }
        }
        xSemaphoreGive(_mutex);
    }
    return count;
}

bool MessageStore::getPeerMessage(const char* peer, size_t idx, AprsMessage& out) {
    if (!_mutex || !_messages) return false;
    bool ok = false;
    size_t seen = 0;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(25)) == pdTRUE) {
        for (size_t i = 0; i < _messageCount; i++) {
            if (peerMatches(_messages[i].peer, peer)) {
                if (seen == idx) {
                    out = _messages[i];
                    ok = true;
                    break;
                }
                seen++;
            }
        }
        xSemaphoreGive(_mutex);
    }
    return ok;
}

uint16_t MessageStore::markPeerRead(const char* peer) {
    if (!_mutex || !_messages) return 0;
    uint16_t cleared = 0;
    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(25)) == pdTRUE) {
        for (size_t i = 0; i < _messageCount; i++) {
            if (peerMatches(_messages[i].peer, peer) && _msgUnread[i]) {
                _msgUnread[i] = false;
                cleared++;
            }
        }
        xSemaphoreGive(_mutex);
    }
    return cleared;
}

uint16_t MessageStore::deleteConversation(const char* peer) {
    if (!_mutex || !_messages) return 0;
    uint16_t clearedUnread = 0;
    bool changed = false;

    if (xSemaphoreTake(_mutex, pdMS_TO_TICKS(80)) == pdTRUE) {
        size_t writeIdx = 0;
        for (size_t readIdx = 0; readIdx < _messageCount; readIdx++) {
            if (peerMatches(_messages[readIdx].peer, peer)) {
                if (_msgUnread[readIdx]) clearedUnread++;
                changed = true;
            } else {
                if (writeIdx != readIdx) {
                    _messages[writeIdx] = _messages[readIdx];
                    _msgUnread[writeIdx] = _msgUnread[readIdx];
                }
                writeIdx++;
            }
        }
        _messageCount = writeIdx;
        xSemaphoreGive(_mutex);
    }

    if (changed) {
        rewriteHistoryToSd();
    }
    return clearedUnread;
}