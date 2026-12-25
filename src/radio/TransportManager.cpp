#include "TransportManager.h"
#include "pin_config.h"
#include "defaults.h"
#include "core/DebugLog.h"
#include <WiFi.h>
#include <WiFiClient.h>
#include <esp_system.h>
#include <freertos/portmacro.h>
#include <freertos/task.h>
#include <ctime>
#include <cmath>

static WiFiClient aprsClient;
static SemaphoreHandle_t s_netMutex = nullptr;
static bool s_prevWifiConn = false;
static bool s_prevIsConn = false;
static bool s_wasAirborne = false;
static uint32_t s_wifiRetryAttempts = 0;
static uint32_t s_lastWifiTryLogMs = 0;
static uint32_t s_wifiNextRetryGapMs = 12000UL;
static constexpr uint32_t kWifiRetryFastGapMs = 12000UL;
static constexpr uint32_t kWifiRetrySlowGapMs = 25000UL;
static constexpr uint32_t kWifiRetryFastLimit = 6UL;      // 2 barridos de 3 slots
static constexpr uint32_t kWifiQuietLogMs = 300000UL;     // Resumen cada 5 min sin red
static constexpr uint32_t kBeaconCommentEveryN = 3U;      // Comentario completo en RF cada 3 balizas
static constexpr float kAirborneSpeedKmh = 200.0f;
static constexpr float kAirborneAltM = 9000.0f;
static constexpr uint8_t kCadMaxBusyRetries = 4U;
static constexpr uint32_t kBeaconRetryCooldownMs = 30000UL;    // Cooldown anti-rafaga ante fallo real TX
static constexpr uint32_t kBeaconSosRetryCooldownMs = 15000UL;
static constexpr uint32_t kBeaconSosWaitLogMs = 60000UL;       // Recordatorio periodico solo en SOS
static char s_isLineBuf[256];
static size_t s_isLineLen = 0;
static bool s_isLineOverflow = false;
static char s_isLoggedCallsign[12] = "";
static uint32_t s_lastAprsIsRxMs = 0;
static constexpr uint32_t kAprsIsRxTimeoutMs = 90000UL; // 90 s sin trafico ni # aprsc
static portMUX_TYPE s_txAnimMux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool loraRxFlag = false;

struct PendingAck {
    bool active;
    uint32_t sendAtMs;
    char dest[12];
    char ackId[12];
    char line[112];
};
static constexpr size_t kPendingIsAckMax = 8;
static constexpr uint32_t kIsToRfAckDelayMs = 3500UL;
static constexpr int32_t kIsAckExpireMs = 30000;
static portMUX_TYPE s_ackQueueMux = portMUX_INITIALIZER_UNLOCKED;
static PendingAck s_pendingIsAcks[kPendingIsAckMax] = {};

static constexpr size_t kPendingRfAckMax = 8;
static constexpr uint32_t kRfAckDelayMs = 1500UL;       // Margen half-duplex ante digis/iGates
static constexpr int32_t kRfAckExpireMs = 20000;
static portMUX_TYPE s_rfAckQueueMux = portMUX_INITIALIZER_UNLOCKED;
static PendingAck s_pendingRfAcks[kPendingRfAckMax] = {};

static void clearPendingIsAcks() {
    portENTER_CRITICAL(&s_ackQueueMux);
    memset(s_pendingIsAcks, 0, sizeof(s_pendingIsAcks));
    portEXIT_CRITICAL(&s_ackQueueMux);
}

static void clearPendingRfAcks() {
    portENTER_CRITICAL(&s_rfAckQueueMux);
    memset(s_pendingRfAcks, 0, sizeof(s_pendingRfAcks));
    portEXIT_CRITICAL(&s_rfAckQueueMux);
}

// 1 = encolado nuevo, 0 = ya estaba encolado, -1 = cola llena
static int queuePendingAck(PendingAck* queue, size_t maxEntries, portMUX_TYPE& mux,
                           uint32_t delayMs, const char* dest, const char* ackText,
                           const char* fullLine) {
    if (!queue || !dest || !ackText || !fullLine) return -1;
    uint32_t now = millis();
    int res = -1;

    portENTER_CRITICAL(&mux);
    for (size_t i = 0; i < maxEntries; i++) {
        if (queue[i].active &&
            strcasecmp(queue[i].dest, dest) == 0 &&
            strcmp(queue[i].ackId, ackText) == 0) {
            res = 0;
            break;
        }
    }
    if (res < 0) {
        for (size_t i = 0; i < maxEntries; i++) {
            if (!queue[i].active) {
                queue[i].active = true;
                queue[i].sendAtMs = now + delayMs;
                strncpy(queue[i].dest, dest, sizeof(queue[i].dest) - 1);
                queue[i].dest[sizeof(queue[i].dest) - 1] = '\0';
                strncpy(queue[i].ackId, ackText, sizeof(queue[i].ackId) - 1);
                queue[i].ackId[sizeof(queue[i].ackId) - 1] = '\0';
                strncpy(queue[i].line, fullLine, sizeof(queue[i].line) - 1);
                queue[i].line[sizeof(queue[i].line) - 1] = '\0';
                res = 1;
                break;
            }
        }
    }
    portEXIT_CRITICAL(&mux);
    return res;
}

static int queuePendingIsAck(const char* dest, const char* ackText, const char* fullLine) {
    return queuePendingAck(s_pendingIsAcks, kPendingIsAckMax, s_ackQueueMux,
                           kIsToRfAckDelayMs, dest, ackText, fullLine);
}

static int queuePendingRfAck(const char* dest, const char* ackText, const char* fullLine) {
    return queuePendingAck(s_pendingRfAcks, kPendingRfAckMax, s_rfAckQueueMux,
                           kRfAckDelayMs, dest, ackText, fullLine);
}

static bool isFromRfViaIgate(const String& rawLine) {
    int gtIdx = rawLine.indexOf('>');
    int colonIdx = rawLine.indexOf(':', (gtIdx >= 0) ? gtIdx + 1 : 0);
    if (gtIdx < 0 || colonIdx <= gtIdx) return false;
    String path = rawLine.substring(gtIdx + 1, colonIdx);
    return (path.indexOf(",qAR,") >= 0 ||
            path.indexOf(",qAO,") >= 0 ||
            path.indexOf(",qAr,") >= 0);
}

// Valida estrictamente "ack<id>" / "rej<id>" (1..5 digitos, 1..255, sin texto extra)
static bool parseStrictAckRej(const String& body, const char* prefix, uint8_t& outSeq) {
    outSeq = 0;
    size_t pLen = strlen(prefix);
    if ((size_t)body.length() <= pLen || strncmp(body.c_str(), prefix, pLen) != 0) {
        return false;
    }
    const char* p = body.c_str() + pLen;
    size_t digits = 0;
    uint32_t val = 0;
    while (p[digits] != '\0' && p[digits] != ' ' && p[digits] != '\t') {
        if (!isdigit((unsigned char)p[digits]) || digits >= 5) return false;
        val = val * 10U + (uint32_t)(p[digits] - '0');
        digits++;
    }
    if (digits == 0 || val == 0 || val > 255U) return false;
    for (size_t k = digits; p[k] != '\0'; k++) {
        if (p[k] != ' ' && p[k] != '\t') return false;
    }
    outSeq = (uint8_t)val;
    return true;
}

static bool extractTrailingMsgId(String& msgBody, String& outMsgId, uint8_t& outSeq) {
    outMsgId = "";
    outSeq = 0;
    int braceIdx = msgBody.lastIndexOf('{');
    if (braceIdx <= 0) return false;

    const char* idPtr = msgBody.c_str() + braceIdx + 1;
    size_t len = strlen(idPtr);
    while (len > 0 && (idPtr[len - 1] == ' ' || idPtr[len - 1] == '\t')) len--;
    if (len == 0 || len > 5) return false;

    bool allDigits = true;
    uint32_t numVal = 0;
    for (size_t i = 0; i < len; i++) {
        unsigned char ch = (unsigned char)idPtr[i];
        if (!isalnum(ch)) return false;
        if (isdigit(ch)) {
            numVal = numVal * 10U + (uint32_t)(ch - '0');
        } else {
            allDigits = false;
        }
    }

    char idBuf[6];
    memcpy(idBuf, idPtr, len);
    idBuf[len] = '\0';
    outMsgId = String(idBuf);
    if (allDigits && numVal >= 1U && numVal <= 255U) {
        outSeq = (uint8_t)numVal;
    }
    msgBody = msgBody.substring(0, braceIdx);
    return true;
}

static void signalTxAnim(SystemState* state, uint8_t kind, uint8_t chanMask, bool ok) {
    if (!state) return;
    uint32_t now = millis();
    portENTER_CRITICAL(&s_txAnimMux);
    state->txAnimStartMs = now;
    state->txAnimUntilMs = now + 1600UL;
    state->txAnimKind = ok ? kind : 3; // 1=TX normal (arriba), 2=TX ACK (abajo), 3=ERR (X)
    state->txAnimChan = chanMask;      // bit0=RF, bit1=APRS-IS
    portEXIT_CRITICAL(&s_txAnimMux);
}

static void resetAprsClientLocked() {
    aprsClient.stop();
    s_isLineLen = 0;
    s_isLineOverflow = false;
    s_isLoggedCallsign[0] = '\0';
    s_lastAprsIsRxMs = 0;
}

static bool isSendLineLocked(const char* line, SystemState* state) {
    if (!line || !state || !s_netMutex) return false;
    if (!state->wifiEnabled || !state->aprsIsConnected) return false;
    if (xSemaphoreTake(s_netMutex, pdMS_TO_TICKS(250)) != pdTRUE) return false;

    bool ok = false;
    if (state->wifiEnabled && state->aprsIsConnected && aprsClient.connected()) {
        size_t len = strlen(line);
        size_t written = aprsClient.println(line);
        if (written > 0 && written >= len) {
            ok = true;
        } else {
            resetAprsClientLocked();
            state->aprsIsConnected = false;
            s_prevIsConn = false;
        }
    } else {
        resetAprsClientLocked();
        state->aprsIsConnected = false;
        s_prevIsConn = false;
    }

    xSemaphoreGive(s_netMutex);
    return ok;
}

static inline bool isRfOnlyAprsMode(TransportMode m) {
    return (m == TransportMode::LORA_ONLY || m == TransportMode::RF_WIFI_MAP);
}

static const char* unavailableBeaconReason(const SystemState* state, bool radioReady) {
    if (!state) return "estado invalido";
    bool isReady = state->wifiEnabled && state->aprsIsConnected;
    bool rfReady = radioReady && state->loraEnabled;

    if (state->transportMode == TransportMode::WIFI_IS) {
        if (!state->wifiEnabled) return "WiFi OFF";
        if (!state->aprsIsConnected) return "IS sin conexion";
        return nullptr;
    }
    if (isRfOnlyAprsMode(state->transportMode)) {
        if (!radioReady) return "SX1262 no init";
        if (!state->loraEnabled) return "LoRa SLEEP";
        return nullptr;
    }
    // AUTO_HYBRID
    if (!isReady && !rfReady) {
        if (!radioReady) return "IS OFF y SX1262 no init";
        if (!state->loraEnabled) return "IS OFF y LoRa SLEEP";
    }
    return nullptr;
}

static void flushDuePendingIsAcks(SystemState* state) {
    if (!state) return;
    if (!state->wifiEnabled || isRfOnlyAprsMode(state->transportMode)) {
        clearPendingIsAcks();
        return;
    }

    uint32_t now = millis();
    for (size_t attempt = 0; attempt < kPendingIsAckMax; attempt++) {
        char lineBuf[112];
        bool sendNow = false;

        portENTER_CRITICAL(&s_ackQueueMux);
        for (size_t i = 0; i < kPendingIsAckMax; i++) {
            if (!s_pendingIsAcks[i].active) continue;
            int32_t delta = (int32_t)(now - s_pendingIsAcks[i].sendAtMs);
            if (delta < 0) continue;
            if (delta > kIsAckExpireMs) {
                s_pendingIsAcks[i].active = false;
                continue;
            }
            if (!state->aprsIsConnected) continue;
            strncpy(lineBuf, s_pendingIsAcks[i].line, sizeof(lineBuf) - 1);
            lineBuf[sizeof(lineBuf) - 1] = '\0';
            s_pendingIsAcks[i].active = false;
            sendNow = true;
            break;
        }
        portEXIT_CRITICAL(&s_ackQueueMux);

        if (!sendNow) break;
        bool okIs = isSendLineLocked(lineBuf, state);
        DebugLog::recordIsTx(okIs, lineBuf);
        signalTxAnim(state, 2, 0x02, okIs);
    }
}

struct RfHeardPeer {
    char callsign[12];
    uint32_t lastSeenMs;
};

struct ParsedWxDetails {
    bool hasAny = false;
    bool hasTemp = false;
    float tempC = 0.0f;
    bool hasHumidity = false;
    uint8_t humidityPct = 0;
    bool hasPressure = false;
    float pressureHpa = 0.0f;
    bool hasWind = false;
    float windKmh = 0.0f;
    bool hasGust = false;
    float gustKmh = 0.0f;
    bool hasWindDir = false;
    int windDirDeg = 0;
    bool hasRain1h = false;
    float rain1hMm = 0.0f;
    bool hasRain24h = false;
    float rain24hMm = 0.0f;
    bool hasRainMid = false;
    float rainMidMm = 0.0f;
    bool hasSnow24h = false;
    float snow24hCm = 0.0f;
};

static constexpr size_t kRfHeardMax = 24;
static constexpr size_t kIgateRfHeardMax = 32;
static constexpr uint32_t kRfHeardWindowMs = 3600000UL; // 60 min
static portMUX_TYPE s_rfHeardMux = portMUX_INITIALIZER_UNLOCKED;
static RfHeardPeer s_rfHeard[kRfHeardMax] = {};
static RfHeardPeer s_igateRfHeard[kIgateRfHeardMax] = {};

static void copyUpperCall(const char* in, char* out, size_t outLen) {
    if (!out || outLen == 0) return;
    if (!in) { out[0] = '\0'; return; }
    size_t i = 0;
    while (in[i] != '\0' && in[i] != ' ' && i + 1 < outLen) {
        out[i] = (char)toupper((unsigned char)in[i]);
        i++;
    }
    out[i] = '\0';
}

static void extractRootCall(const char* in, char* out, size_t outLen) {
    copyUpperCall(in, out, outLen);
    char* dash = strchr(out, '-');
    if (dash) *dash = '\0';
}

// Bots conocidos (kQuickBots + prefijos de servicio ya soportados en MessageStore).
// Permite mantener canMessage=true aunque balicen con '!' o '/' en vez de '=' o '@'.
static bool isKnownMessagingBot(const char* call) {
    if (!call || call[0] == '\0') return false;
    static const char* const kExactBots[] = {
        "CA2RXU-15", "CA3EAP-12", "SMSGTE", "WXBOT", "WHO-IS", "ANSRVR"
    };
    for (size_t i = 0; i < sizeof(kExactBots) / sizeof(kExactBots[0]); i++) {
        if (strcasecmp(call, kExactBots[i]) == 0) return true;
    }
    if (strncasecmp(call, "WXBOT-", 6) == 0)  return true;
    if (strncasecmp(call, "SMSGTE-", 7) == 0) return true;
    if (strncasecmp(call, "ANSRVR-", 7) == 0) return true;
    if (strncasecmp(call, "WHO-IS-", 7) == 0) return true;
    return false;
}

static void upsertPeerInWindow(RfHeardPeer* table, size_t maxEntries, const char* call) {
    char upper[12];
    copyUpperCall(call, upper, sizeof(upper));
    if (!table || upper[0] == '\0') return;

    uint32_t now = millis();
    portENTER_CRITICAL(&s_rfHeardMux);
    int freeIdx = -1;
    int oldestIdx = 0;
    uint32_t oldestAge = 0;

    for (size_t k = 0; k < maxEntries; k++) {
        if (strcmp(table[k].callsign, upper) == 0) {
            table[k].lastSeenMs = now;
            portEXIT_CRITICAL(&s_rfHeardMux);
            return;
        }
        if (table[k].callsign[0] == '\0' && freeIdx < 0) {
            freeIdx = (int)k;
        } else if (table[k].callsign[0] != '\0') {
            uint32_t age = now - table[k].lastSeenMs;
            if (age >= oldestAge) {
                oldestAge = age;
                oldestIdx = (int)k;
            }
        }
    }

    int slot = (freeIdx >= 0) ? freeIdx : oldestIdx;
    strncpy(table[slot].callsign, upper, sizeof(table[slot].callsign) - 1);
    table[slot].callsign[sizeof(table[slot].callsign) - 1] = '\0';
    table[slot].lastSeenMs = now;
    portEXIT_CRITICAL(&s_rfHeardMux);
}

static bool isPeerInWindow(const RfHeardPeer* table, size_t maxEntries, const char* call) {
    char upper[12];
    copyUpperCall(call, upper, sizeof(upper));
    if (!table || upper[0] == '\0') return false;

    uint32_t now = millis();
    bool found = false;
    portENTER_CRITICAL(&s_rfHeardMux);
    for (size_t k = 0; k < maxEntries; k++) {
        if (strcmp(table[k].callsign, upper) == 0) {
            found = ((now - table[k].lastSeenMs) <= kRfHeardWindowMs);
            break;
        }
    }
    portEXIT_CRITICAL(&s_rfHeardMux);
    return found;
}

static void markHeardOnRf(const char* call) {
    upsertPeerInWindow(s_rfHeard, kRfHeardMax, call);
}

static bool wasRecentlyHeardOnRf(const char* call) {
    return isPeerInWindow(s_rfHeard, kRfHeardMax, call);
}

static void markSeenViaIgateRf(const char* call) {
    upsertPeerInWindow(s_igateRfHeard, kIgateRfHeardMax, call);
}

static void forgetIgateRfPeer(const char* call) {
    char upper[12];
    copyUpperCall(call, upper, sizeof(upper));
    if (upper[0] == '\0') return;
    portENTER_CRITICAL(&s_rfHeardMux);
    for (size_t k = 0; k < kIgateRfHeardMax; k++) {
        if (strcmp(s_igateRfHeard[k].callsign, upper) == 0) {
            s_igateRfHeard[k].callsign[0] = '\0';
            s_igateRfHeard[k].lastSeenMs = 0;
            break;
        }
    }
    portEXIT_CRITICAL(&s_rfHeardMux);
}

static bool wasRecentlySeenViaIgateRf(const char* call) {
    return isPeerInWindow(s_igateRfHeard, kIgateRfHeardMax, call);
}

static bool isAirbornePosition(const SystemState* state) {
    if (!state || !state->hasValidPosition || state->posSource != PositionSource::GPS_LIVE) {
        return false;
    }
    return (state->speedKmh > kAirborneSpeedKmh || state->altitudeM > kAirborneAltM);
}

static const char* resolveRfPath(ConfigManager* config, const SystemState* state, bool isSos) {
    bool airborne = isAirbornePosition(state);
    if (airborne != s_wasAirborne) {
        s_wasAirborne = airborne;
        if (airborne && state) {
            DebugLog::logf(DebugCat::RF, false, "Guard vuelo: path omitido (%.0fkm/h %.0fm)",
                           state->speedKmh, state->altitudeM);
        } else {
            DebugLog::log(DebugCat::RF, false, "Guard vuelo OFF: path normal");
        }
    }
    // En vuelo (>200 km/h o >9000 m) no usar WIDE1-1/WIDE2-1 para evitar saturar digipeaters
    if (airborne) return "";
    if (isSos) return DEFAULT_APRS_SOS_PATH;
    if (config && state) {
        const char* p = config->getAprsPath(state->aprsPathIdx);
        if (p && p[0] != '\0') return p;
    }
    return DEFAULT_APRS_PATH;
}

static String buildRfAprsFrame(const char* srcCall, const char* path, const char* infoPayload) {
    if (path && path[0] != '\0') {
        return String(srcCall) + ">" + String(APRS_TOCALL) + "," + String(path) + ":" + String(infoPayload);
    }
    return String(srcCall) + ">" + String(APRS_TOCALL) + ":" + String(infoPayload);
}

static const char* degToCardinalEs(int deg) {
    static const char* dirs[8] = {"N", "NE", "E", "SE", "S", "SO", "O", "NO"};
    int norm = ((deg % 360) + 360) % 360;
    int idx = ((norm + 22) / 45) & 7;
    return dirs[idx];
}

static bool readFixedDigits(const char* s, size_t count, int& out) {
    int val = 0;
    for (size_t i = 0; i < count; i++) {
        unsigned char ch = (unsigned char)s[i];
        if (!isdigit(ch)) return false;
        val = val * 10 + (ch - '0');
    }
    out = val;
    return true;
}

static bool isFixedDotsOrSpaces(const char* s, size_t count) {
    for (size_t i = 0; i < count; i++) {
        if (s[i] != '.' && s[i] != ' ' && s[i] != '_') return false;
    }
    return true;
}

static void appendToken(char* out, size_t outSize, const char* token) {
    if (!out || outSize == 0 || !token || token[0] == '\0') return;
    size_t curLen = strlen(out);
    if (curLen + 1 >= outSize) return;
    if (curLen > 0) {
        size_t avail = outSize - curLen - 1;
        if (avail < 2) return;
        out[curLen++] = ' ';
        out[curLen] = '\0';
    }
    size_t avail = outSize - curLen - 1;
    strncat(out, token, avail);
}

static void normalizeSpacesAndPrintable(const String& in, char* out, size_t outSize) {
    if (!out || outSize == 0) return;
    size_t o = 0;
    bool pendingSpace = false;

    for (size_t i = 0; i < (size_t)in.length() && o + 1 < outSize; i++) {
        unsigned char ch = (unsigned char)in.charAt((unsigned int)i);
        if (ch <= 32 || ch > 126) {
            if (o > 0) pendingSpace = true;
            continue;
        }
        if (pendingSpace) {
            if (o + 2 >= outSize) break;
            out[o++] = ' ';
            pendingSpace = false;
        }
        out[o++] = (char)ch;
    }
    out[o] = '\0';
}

static void stripDaoAndTelemetry(String& text, bool& hadTelemetry) {
    // 1. Elimina extensiones DAO WGS84 (!wXX! en Base-91 o !Wdd! en digitos)
    for (int i = 0; i + 4 < (int)text.length(); ) {
        if (text.charAt(i) == '!' && text.charAt(i + 4) == '!') {
            char datum = text.charAt(i + 1);
            char b1 = text.charAt(i + 2);
            char b2 = text.charAt(i + 3);
            bool daoB91 = (datum == 'w' && b1 >= 33 && b1 <= 123 && b2 >= 33 && b2 <= 123);
            bool daoDig = (datum == 'W' && isdigit((unsigned char)b1) && isdigit((unsigned char)b2));
            if (daoB91 || daoDig) {
                text.remove(i, 5);
                text = text.substring(0, i) + " " + text.substring(i);
                i++;
                continue;
            }
        }
        i++;
    }

    // 2. Elimina telemetria Base-91 (|...| cerrado o bloque |... truncado al final)
    int searchFrom = 0;
    while (searchFrom < (int)text.length()) {
        int bar = text.indexOf('|', searchFrom);
        if (bar < 0) break;

        int closeBar = text.indexOf('|', bar + 1);
        if (closeBar > bar) {
            int innerLen = closeBar - bar - 1;
            bool validB91 = (innerLen >= 4 && innerLen <= 14);
            for (int k = bar + 1; validB91 && k < closeBar; k++) {
                uint8_t ch = (uint8_t)text.charAt(k);
                if (ch < 33 || ch > 123) validB91 = false;
            }
            if (validB91) {
                hadTelemetry = true;
                text = text.substring(0, bar) + " " + text.substring(closeBar + 1);
                searchFrom = bar + 1;
                continue;
            }
            searchFrom = closeBar;
            continue;
        }

        // Bloque sin '|' de cierre al final de la trama (ej. |'Q$zz)
        int tailLen = (int)text.length() - bar - 1;
        bool validTail = (tailLen >= 4 && tailLen <= 14);
        for (int k = bar + 1; validTail && k < (int)text.length(); k++) {
            uint8_t ch = (uint8_t)text.charAt(k);
            if (ch < 33 || ch > 123) validTail = false;
        }
        if (validTail) {
            hadTelemetry = true;
            text = text.substring(0, bar);
        }
        break;
    }
}

static void extractAndRemoveAltitude(String& text, bool& hasAlt, int& altM) {
    int pos = text.indexOf("/A=");
    if (pos < 0 || pos + 9 > (int)text.length()) return;

    const char* num = text.c_str() + pos + 3;
    int altFt = 0;
    bool ok = false;
    if (num[0] == '-') {
        int mag = 0;
        if (readFixedDigits(num + 1, 5, mag)) {
            altFt = -mag;
            ok = true;
        }
    } else {
        ok = readFixedDigits(num, 6, altFt);
    }

    if (ok && altFt >= -1500 && altFt <= 150000) {
        if (!hasAlt) {
            hasAlt = true;
            altM = (int)round(altFt * 0.3048f);
        }
        text = text.substring(0, pos) + " " + text.substring(pos + 9);
    }
}

static void parseLeadingCourseSpeed(String& text, bool& hasCourse, int& courseDeg,
                                    bool& hasSpeed, float& speedKmh) {
    text.trim();
    if (text.length() < 7 || text.charAt(3) != '/') return;

    const char* p = text.c_str();
    int ccc = 0;
    int sss = 0;
    if (!readFixedDigits(p, 3, ccc) || !readFixedDigits(p + 4, 3, sss)) return;
    if (ccc < 0 || ccc > 360 || sss < 0 || sss > 999) return;

    if (text.length() > 7) {
        char next = text.charAt(7);
        if (next != ' ' && next != '/' && next != '!' && next != '|') return;
    }

    text = text.substring(7);
    if (sss > 0) {
        hasSpeed = true;
        speedKmh = sss * 1.852f; // En reportes no-WX la velocidad viene en nudos
        if (ccc >= 1 && ccc <= 360) {
            hasCourse = true;
            courseDeg = ccc % 360;
        }
    }
}

static void parseLeadingPhgRng(String& text, char* outBadge, size_t outSize) {
    if (!outBadge || outSize == 0) return;
    outBadge[0] = '\0';
    text.trim();
    if (text.length() < 7) return;

    if (text.length() > 7) {
        char next = text.charAt(7);
        if (next != ' ' && next != '/' && next != '!' && next != '|') return;
    }

    const char* p = text.c_str();
    if (strncmp(p, "PHG", 3) == 0) {
        int val = 0;
        if (readFixedDigits(p + 3, 4, val)) {
            static const uint8_t kPhgWatts[10] = {0, 1, 4, 9, 16, 25, 36, 49, 64, 81};
            int pIdx = val / 1000;
            int gIdx = (val / 10) % 10;
            if (pIdx >= 1 && pIdx <= 9) {
                snprintf(outBadge, outSize, "%uW/%ddB", (unsigned)kPhgWatts[pIdx], gIdx);
            }
            text = text.substring(7);
        }
    } else if (strncmp(p, "RNG", 3) == 0) {
        int miles = 0;
        if (readFixedDigits(p + 3, 4, miles)) {
            int km = (int)round(miles * 1.60934f);
            if (km > 0) {
                snprintf(outBadge, outSize, "R:%dkm", km);
            }
            text = text.substring(7);
        }
    }
}

static void parseWeatherDetails(const char* infoStr, bool allowLeadingWind,
                                ParsedWxDetails& d, size_t& outConsumed) {
    outConsumed = 0;
    if (!infoStr) return;

    size_t len = strlen(infoStr);
    size_t i = 0;
    while (i < len && infoStr[i] == ' ') i++;

    bool sawSlashWind = false;
    bool expectWindS = false;
    bool sawTemp = false;
    bool sawGust = false;
    bool sawRain = false;
    bool sawHum = false;
    bool sawBaro = false;

    // Prefijo opcional ccc/sss (direccion en grados / velocidad en mph en reportes WX)
    if (allowLeadingWind && i + 7 <= len && infoStr[i + 3] == '/') {
        const char* wp = infoStr + i;
        bool dirDigits = false;
        bool spdDigits = false;
        int ccc = 0;
        int sss = 0;

        bool dirOk = (dirDigits = readFixedDigits(wp, 3, ccc)) || isFixedDotsOrSpaces(wp, 3);
        bool spdOk = (spdDigits = readFixedDigits(wp + 4, 3, sss)) || isFixedDotsOrSpaces(wp + 4, 3);
        if (dirOk && spdOk) {
            if (dirDigits && ccc >= 1 && ccc <= 360) {
                d.windDirDeg = ccc % 360;
                d.hasWindDir = true;
            }
            if (spdDigits && sss >= 0 && sss <= 250) {
                d.windKmh = sss * 1.60934f;
                d.hasWind = true;
                d.hasAny = true;
            }
            sawSlashWind = true;
            i += 7;
        }
    }

    // Parseo secuencial estricto de etiquetas WX APRS (sin strstr libre sobre comentarios)
    while (i < len) {
        char tag = infoStr[i];

        if (tag == 'c' && i + 4 <= len) {
            int val = 0;
            if (isFixedDotsOrSpaces(infoStr + i + 1, 3)) {
                i += 4;
                expectWindS = true;
                continue;
            }
            if (readFixedDigits(infoStr + i + 1, 3, val)) {
                if (val >= 1 && val <= 360) {
                    d.windDirDeg = val % 360;
                    d.hasWindDir = true;
                }
                i += 4;
                expectWindS = true;
                continue;
            }
            break;
        }

        if (tag == 's' && i + 4 <= len) {
            bool isWindSpeed = expectWindS ||
                               (!sawSlashWind && !sawTemp && !sawGust && !sawRain &&
                                !sawHum && !sawBaro && !d.hasWind);
            expectWindS = false;
            int val = 0;
            if (isFixedDotsOrSpaces(infoStr + i + 1, 3)) {
                i += 4;
                continue;
            }
            if (readFixedDigits(infoStr + i + 1, 3, val)) {
                if (isWindSpeed) {
                    if (val >= 0 && val <= 250) {
                        d.windKmh = val * 1.60934f;
                        d.hasWind = true;
                        d.hasAny = true;
                    }
                } else {
                    if (val >= 0 && val <= 999) {
                        d.snow24hCm = val * 2.54f; // En reportes de posicion, sNNN es nieve 24h (pulg.)
                        d.hasSnow24h = true;
                        d.hasAny = true;
                    }
                }
                i += 4;
                continue;
            }
            break;
        }

        expectWindS = false;

        if (tag == 'g' && i + 4 <= len) {
            int val = 0;
            if (isFixedDotsOrSpaces(infoStr + i + 1, 3)) {
                i += 4;
                sawGust = true;
                continue;
            }
            if (readFixedDigits(infoStr + i + 1, 3, val)) {
                if (val >= 0 && val <= 250) {
                    d.gustKmh = val * 1.60934f;
                    d.hasGust = true;
                    d.hasAny = true;
                }
                i += 4;
                sawGust = true;
                continue;
            }
            break;
        }

        if (tag == 't' && i + 4 <= len) {
            int tempF = 0;
            bool ok = false;
            if (isFixedDotsOrSpaces(infoStr + i + 1, 3)) {
                i += 4;
                sawTemp = true;
                continue;
            }
            if (infoStr[i + 1] == '-') {
                int mag = 0;
                if (readFixedDigits(infoStr + i + 2, 2, mag)) {
                    tempF = -mag;
                    ok = true;
                }
            } else {
                ok = readFixedDigits(infoStr + i + 1, 3, tempF);
            }
            if (ok) {
                if (tempF >= -100 && tempF <= 160) {
                    d.tempC = (tempF - 32.0f) * 5.0f / 9.0f;
                    d.hasTemp = true;
                    d.hasAny = true;
                }
                i += 4;
                sawTemp = true;
                continue;
            }
            break;
        }

        if ((tag == 'r' || tag == 'p' || tag == 'P') && i + 4 <= len) {
            int val = 0;
            if (isFixedDotsOrSpaces(infoStr + i + 1, 3)) {
                i += 4;
                sawRain = true;
                continue;
            }
            if (readFixedDigits(infoStr + i + 1, 3, val)) {
                if (val >= 0 && val <= 999) {
                    float mm = val * 0.254f; // Centesimas de pulgada -> mm
                    if (tag == 'r') { d.rain1hMm = mm;  d.hasRain1h = true; }
                    else if (tag == 'p') { d.rain24hMm = mm; d.hasRain24h = true; }
                    else { d.rainMidMm = mm; d.hasRainMid = true; }
                    d.hasAny = true;
                }
                i += 4;
                sawRain = true;
                continue;
            }
            break;
        }

        if (tag == 'h' && i + 3 <= len) {
            int val = 0;
            if (isFixedDotsOrSpaces(infoStr + i + 1, 2)) {
                i += 3;
                sawHum = true;
                continue;
            }
            if (readFixedDigits(infoStr + i + 1, 2, val)) {
                if (val >= 0 && val <= 100) {
                    d.humidityPct = (val == 0) ? 100 : (uint8_t)val;
                    d.hasHumidity = true;
                    d.hasAny = true;
                }
                i += 3;
                sawHum = true;
                continue;
            }
            break;
        }

        if (tag == 'b' && i + 6 <= len) {
            int val = 0;
            if (isFixedDotsOrSpaces(infoStr + i + 1, 5)) {
                i += 6;
                sawBaro = true;
                continue;
            }
            if (readFixedDigits(infoStr + i + 1, 5, val)) {
                float hpa = val / 10.0f;
                if (hpa >= 800.0f && hpa <= 1100.0f) {
                    d.pressureHpa = hpa;
                    d.hasPressure = true;
                    d.hasAny = true;
                }
                i += 6;
                sawBaro = true;
                continue;
            }
            break;
        }

        if ((tag == 'l' || tag == 'L' || tag == '#') && i + 4 <= len) {
            int dummy = 0;
            if (isFixedDotsOrSpaces(infoStr + i + 1, 3) || readFixedDigits(infoStr + i + 1, 3, dummy)) {
                i += 4;
                continue;
            }
            break;
        }

        break;
    }

    outConsumed = i;
}

static bool isLeadingWxEquipCode(const String& tail, int& outSkipLen) {
    outSkipLen = 0;
    if (tail.length() == 0 || tail.charAt(0) == ' ') return false;

    int sp = tail.indexOf(' ');
    int tokLen = (sp >= 0) ? sp : (int)tail.length();
    if (tokLen < 2 || tokLen > 8) return false;

    char c0 = tail.charAt(0);
    // Codigo tipico de unidad meteorologica pegado tras la presion (ej. eMB50, eVP2, eCWOP)
    if (c0 == 'e' && tokLen >= 3) {
        for (int i = 1; i < tokLen; i++) {
            unsigned char ch = (unsigned char)tail.charAt(i);
            if (!isupper(ch) && !isdigit(ch) && ch != '_' && ch != '-') return false;
        }
        outSkipLen = (sp >= 0) ? (sp + 1) : tokLen;
        return true;
    }
    // Codigo corto tipo X1d
    if (c0 == 'X' && tokLen >= 2 && tokLen <= 4) {
        bool hasDigit = false;
        for (int i = 1; i < tokLen; i++) {
            unsigned char ch = (unsigned char)tail.charAt(i);
            if (isdigit(ch)) hasDigit = true;
            else if (!isalpha(ch)) return false;
        }
        if (hasDigit) {
            outSkipLen = (sp >= 0) ? (sp + 1) : tokLen;
            return true;
        }
    }
    return false;
}

static void formatWxComment(const ParsedWxDetails& d, bool hasAlt, int altM,
                            const char* cleanTail, bool hadTelemetry,
                            char* out, size_t outSize) {
    out[0] = '\0';
    char tok[28];

    if (d.hasTemp) {
        snprintf(tok, sizeof(tok), "%.1fC", d.tempC);
        appendToken(out, outSize, tok);
    }
    if (d.hasHumidity) {
        snprintf(tok, sizeof(tok), "%u%%", (unsigned)d.humidityPct);
        appendToken(out, outSize, tok);
    }
    if (d.hasPressure) {
        snprintf(tok, sizeof(tok), "%.0fhPa", d.pressureHpa);
        appendToken(out, outSize, tok);
    }
    bool showWind = d.hasWind && d.windKmh >= 0.5f;
    bool showGust = d.hasGust && d.gustKmh >= 0.5f && (!d.hasWind || d.gustKmh > d.windKmh + 0.5f);
    if (showWind) {
        snprintf(tok, sizeof(tok), "V:%.0fk", d.windKmh);
        appendToken(out, outSize, tok);
    }
    if (showGust) {
        snprintf(tok, sizeof(tok), "R:%.0fk", d.gustKmh);
        appendToken(out, outSize, tok);
    }
    if (d.hasWindDir && (showWind || showGust)) {
        appendToken(out, outSize, degToCardinalEs(d.windDirDeg));
    }
    if (d.hasRain1h && d.rain1hMm >= 0.1f) {
        snprintf(tok, sizeof(tok), "L1:%.1f", d.rain1hMm);
        appendToken(out, outSize, tok);
    }
    if (d.hasRain24h && d.rain24hMm >= 0.1f) {
        snprintf(tok, sizeof(tok), "L24:%.1f", d.rain24hMm);
        appendToken(out, outSize, tok);
    } else if (d.hasRainMid && d.rainMidMm >= 0.1f) {
        snprintf(tok, sizeof(tok), "Ll:%.1f", d.rainMidMm);
        appendToken(out, outSize, tok);
    }
    if (d.hasSnow24h && d.snow24hCm >= 0.5f) {
        snprintf(tok, sizeof(tok), "N:%.0fcm", d.snow24hCm);
        appendToken(out, outSize, tok);
    }
    if (hasAlt) {
        snprintf(tok, sizeof(tok), "%dm", altM);
        appendToken(out, outSize, tok);
    }
    if (cleanTail && cleanTail[0] != '\0') {
        appendToken(out, outSize, cleanTail);
    }
    if (out[0] == '\0' && hadTelemetry) {
        appendToken(out, outSize, "[TLM]");
    }
}

static void IRAM_ATTR onLoraDio1Rise() {
    loraRxFlag = true;
}

bool TransportManager::begin(SemaphoreHandle_t spiMutex, SPIClass* spi,
                             MessageStore* store, SystemState* state, ConfigManager* config) {
    _spiMutex = spiMutex;
    _store = store;
    _state = state;
    _config = config;

    if (!s_netMutex) {
        s_netMutex = xSemaphoreCreateMutex();
    }
    s_prevWifiConn = false;
    s_prevIsConn = false;
    s_wasAirborne = false;
    s_wifiRetryAttempts = 0;
    s_lastWifiTryLogMs = 0;
    s_wifiNextRetryGapMs = kWifiRetryFastGapMs;
    s_isLineLen = 0;
    s_isLineOverflow = false;
    _lastBeaconMs = 0;
    _lastBeaconAttemptMs = 0;
    _lastBeaconWaitLogMs = 0;
    _beaconWaitActive = false;
    _beaconTrackInit = false;
    _lastScheduledTransport = _state->transportMode;
    _lastScheduledIsConn = false;
    _lastScheduledLoraEn = _state->loraEnabled;

    DebugLog::logf(DebugCat::SYS, false, "FW v%s", FW_VERSION);

    Module* mod = new Module(LORA_CS_PIN, LORA_DIO1_PIN, LORA_RST_PIN, LORA_BUSY_PIN, *spi);
    _radio = new SX1262(mod);

    bool ok = false;
    int16_t rc = -999;
    int16_t boostRc = -999;
    float freqMhz = _config->getLoRaFreqMhz(_state->loraFreqIdx);
    int8_t pwrDbm = _config->getLoRaPowerDbm(_state->loraPowerIdx);

    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        rc = (int16_t)_radio->begin(freqMhz, LORA_BW_KHZ, LORA_SF, LORA_CR,
                                    LORA_SYNC_WORD, pwrDbm, 8, 1.8f);
        if (rc == RADIOLIB_ERR_NONE) {
            _radio->setDio2AsRfSwitch(true);
            _radio->setCurrentLimit(140.0f);
            boostRc = (int16_t)_radio->setRxBoostedGainMode(true);
            _radio->setCRC(true);
            _radio->setDio1Action(onLoraDio1Rise);
            if (_state->loraEnabled) {
                _radio->startReceive();
            } else {
                _radio->sleep();
            }
            loraRxFlag = false;
            ok = true;
        }
        xSemaphoreGive(_spiMutex);
    }

    DebugLog::setLoraInitStatus(rc, boostRc);
    DebugLog::logf(DebugCat::RF, !ok, "Cfg %.3f BW%.0f SF%d CR%d SW:0x%02X %ddBm",
                   freqMhz, (float)LORA_BW_KHZ, (int)LORA_SF, (int)LORA_CR,
                   (unsigned)LORA_SYNC_WORD, (int)pwrDbm);

    if (_state->wifiEnabled) {
        WiFi.mode(WIFI_STA);
        configTime(0, 0, NTP_SERVER_1, NTP_SERVER_2);
        DebugLog::log(DebugCat::IS, false, "WiFi iniciado");
    } else {
        WiFi.mode(WIFI_OFF);
        DebugLog::log(DebugCat::IS, false, "WiFi OFF (Solo RF)");
    }

    return ok;
}

void TransportManager::applyRadioConfig() {
    if (!_radio || !_spiMutex || !_config) return;
    float freqMhz = _config->getLoRaFreqMhz(_state->loraFreqIdx);
    int8_t pwrDbm = _config->getLoRaPowerDbm(_state->loraPowerIdx);
    int16_t boostRc = -999;

    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(300)) == pdTRUE) {
        _radio->standby();
        _radio->setFrequency(freqMhz);
        _radio->setOutputPower(pwrDbm);
        boostRc = (int16_t)_radio->setRxBoostedGainMode(true);
        if (_state->loraEnabled) {
            _radio->startReceive();
        } else {
            _radio->sleep();
        }
        loraRxFlag = false;
        xSemaphoreGive(_spiMutex);
    }

    DebugLog::logf(DebugCat::RF, (boostRc != RADIOLIB_ERR_NONE),
                   "ReCfg %.3fMHz %ddBm B:%d", freqMhz, (int)pwrDbm, boostRc);
}

void TransportManager::setLoraPower(bool enable) {
    _state->loraEnabled = enable;
    if (!enable) {
        clearPendingRfAcks();
    }
    if (!_radio || !_spiMutex) return;
    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(300)) == pdTRUE) {
        if (enable) {
            _radio->standby();
            _radio->setRxBoostedGainMode(true);
            _radio->startReceive();
            loraRxFlag = false;
        } else {
            _radio->sleep();
        }
        xSemaphoreGive(_spiMutex);
    }
    DebugLog::logf(DebugCat::RF, false, "LoRa %s", enable ? "RX ON" : "SLEEP");
}

void TransportManager::setWifiPower(bool enable) {
    if (!enable) {
        clearPendingIsAcks();
        _state->wifiEnabled = false;
        _state->aprsIsConnected = false;
        _state->wifiConnected = false;
        s_prevWifiConn = false;
        s_prevIsConn = false;

        if (s_netMutex && xSemaphoreTake(s_netMutex, pdMS_TO_TICKS(2500)) == pdTRUE) {
            resetAprsClientLocked();
            xSemaphoreGive(s_netMutex);
        } else if (!s_netMutex) {
            resetAprsClientLocked();
        }

        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
        DebugLog::log(DebugCat::IS, false, "WiFi apagado");
    } else {
        s_prevWifiConn = false;
        s_prevIsConn = false;
        s_wifiRetryAttempts = 0;
        s_lastWifiTryLogMs = 0;
        s_wifiNextRetryGapMs = kWifiRetryFastGapMs;
        WiFi.mode(WIFI_STA);
        configTime(0, 0, NTP_SERVER_1, NTP_SERVER_2);
        _lastWifiAttemptMs = 0;
        _state->wifiEnabled = true;
        DebugLog::log(DebugCat::IS, false, "WiFi encendido");
    }
}

String TransportManager::formatAprsLat(double lat) {
    char hemi = (lat >= 0.0) ? 'N' : 'S';
    double absLat = fabs(lat);
    int deg = (int)floor(absLat);
    double mins = (absLat - deg) * 60.0;
    char buf[16];
    snprintf(buf, sizeof(buf), "%02d%05.2f%c", deg, mins, hemi);
    return String(buf);
}

String TransportManager::formatAprsLon(double lon) {
    char hemi = (lon >= 0.0) ? 'E' : 'W';
    double absLon = fabs(lon);
    int deg = (int)floor(absLon);
    double mins = (absLon - deg) * 60.0;
    char buf[16];
    snprintf(buf, sizeof(buf), "%03d%05.2f%c", deg, mins, hemi);
    return String(buf);
}

void TransportManager::setBatteryTelemetry(uint16_t mv) {
    _batteryMv = mv;
}

bool TransportManager::transmitLoraAx25(const String& aprsPayload, bool bypassCad) {
    if (!_radio) {
        DebugLog::log(DebugCat::RF, true, "TX omitido: SX1262 no init");
        return false;
    }
    if (!_state->loraEnabled) {
        DebugLog::log(DebugCat::RF, true, "TX omitido: LoRa SLEEP");
        return false;
    }
    if (_state->transportMode == TransportMode::WIFI_IS) return false;

    uint8_t buf[256];
    buf[0] = '<';
    buf[1] = 0xFF;
    buf[2] = 0x01;
    size_t len = min(aprsPayload.length(), sizeof(buf) - 4);
    memcpy(&buf[3], aprsPayload.c_str(), len);

    bool sent = false;
    int16_t rc = -999;
    uint8_t cadBusyCount = 0;
    bool cadErr = false;
    int16_t cadErrCode = 0;
    bool cadForced = false;
    bool lockTimedOut = false;

    // Ventana ajustada a SF12 (~2.5-3.9 s en aire): 4 intentos x 700-1200 ms (~2.8-4.8 s)
    static const uint16_t kCadBaseDelayMs[kCadMaxBusyRetries] = {700, 700, 700, 700};
    static const uint16_t kCadJitterMs[kCadMaxBusyRetries]    = {500, 500, 500, 500};

    // CAD / Listen-Before-Talk en SX1262 (sin retener _spiMutex durante los backoff)
    for (uint8_t attempt = 0; attempt <= kCadMaxBusyRetries; attempt++) {
        bool needWait = false;
        uint32_t waitMs = 0;

        if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(1500)) != pdTRUE) {
            lockTimedOut = true;
            break;
        }

        bool clearToTx = bypassCad || (attempt == kCadMaxBusyRetries);
        if (!clearToTx) {
            int16_t cadRc = (int16_t)_radio->scanChannel();
            if (cadRc == RADIOLIB_LORA_DETECTED) {
                cadBusyCount++;
                // Restaura RX y limpia CAD_DONE antes de liberar SPI durante el backoff
                _radio->startReceive();
                loraRxFlag = false;
                needWait = true;
                waitMs = kCadBaseDelayMs[attempt] + (esp_random() % (kCadJitterMs[attempt] + 1U));
            } else if (cadRc == RADIOLIB_CHANNEL_FREE || cadRc == RADIOLIB_ERR_NONE) {
                clearToTx = true;
            } else {
                // Error inesperado de CAD: no bloquea TX, continua en modo directo
                cadErr = true;
                cadErrCode = cadRc;
                clearToTx = true;
            }
        } else if (!bypassCad && attempt == kCadMaxBusyRetries) {
            cadForced = true;
        }

        if (clearToTx) {
            rc = (int16_t)_radio->transmit(buf, len + 3);
            _radio->startReceive();
            loraRxFlag = false; // Limpia TX_DONE tras volver a RX para evitar falsa lectura en Core 1
            xSemaphoreGive(_spiMutex);
            if (rc == RADIOLIB_ERR_NONE) {
                _state->loraTxCount++;
                sent = true;
            }
            break;
        }

        xSemaphoreGive(_spiMutex);
        if (needWait) {
            vTaskDelay(pdMS_TO_TICKS(waitMs));
        }
    }

    if (cadErr) {
        DebugLog::logf(DebugCat::RF, true, "CAD err %d -> TX directo", cadErrCode);
    } else if (cadBusyCount > 0) {
        DebugLog::logf(DebugCat::RF, false, "CAD ocupado x%u -> %s",
                       (unsigned)cadBusyCount, cadForced ? "TX forzado" : "TX libre");
    }
    if (lockTimedOut) {
        DebugLog::log(DebugCat::RF, true, "TX omitido: SPI ocupado");
    }

    DebugLog::recordRfTx(sent, rc, aprsPayload.c_str());
    return sent;
}

bool TransportManager::sendPositionBeacon(bool isSos, const char* customComment) {
    if (!_state->hasValidPosition) return false;
    if (_config && _config->isUnconfiguredCallsign(*_state)) return false;

    String latStr = formatAprsLat(_state->lat);
    String lonStr = formatAprsLon(_state->lon);
    char sym = isSos ? '!' : _state->activeSymbol;

    char cmtBuf[64];
    if (isSos) {
        snprintf(cmtBuf, sizeof(cmtBuf), "EMERGENCY SOS - %s", _state->aprsComment);
    } else if (customComment && customComment[0] != '\0') {
        strncpy(cmtBuf, customComment, sizeof(cmtBuf) - 1);
        cmtBuf[sizeof(cmtBuf) - 1] = '\0';
    } else {
        strncpy(cmtBuf, _state->aprsComment, sizeof(cmtBuf) - 1);
        cmtBuf[sizeof(cmtBuf) - 1] = '\0';
    }

    // Rumbo/velocidad APRS (ccc/sss en grados/nudos) solo con GPS en vivo y en movimiento
    char csBuf[10] = "";
    if (_state->posSource == PositionSource::GPS_LIVE &&
        _state->operatingMode != OperatingMode::FIXED &&
        _state->speedKmh >= 4.0f) {
        int knots = (int)lroundf(_state->speedKmh / 1.852f);
        if (knots < 1) knots = 1;
        if (knots > 999) knots = 999;
        float normHdg = fmodf(fmodf(_state->lastValidHeading, 360.0f) + 360.0f, 360.0f);
        int hdg = (int)lroundf(normHdg);
        if (hdg <= 0 || hdg > 360) hdg = 360; // APRS 1.0.1: 360 = Norte (000 = desconocido)
        snprintf(csBuf, sizeof(csBuf), "%03d/%03d", hdg, knots);
    }

    // Telemetria compacta de bateria (bajo USB el ADC lee el riel de 5V, no la celda Li-Po)
    char batFull[12] = "";
    char batShort[16] = "";
    if (_state->externalPower) {
        strncpy(batFull, " USB", sizeof(batFull) - 1);
        strncpy(batShort, " USB", sizeof(batShort) - 1);
    } else if (_batteryMv > 2000U) {
        snprintf(batFull, sizeof(batFull), " %.2fV", _batteryMv / 1000.0f);
        snprintf(batShort, sizeof(batShort), " %.2fV %u%%",
                 _batteryMv / 1000.0f, (unsigned)_state->batteryPct);
    }

    int altFeet = (int)round(_state->altitudeM * 3.28084f);
    long altClamped = (long)constrain(altFeet, -999, 999999);

    char infoFull[148];
    snprintf(infoFull, sizeof(infoFull), "!%s/%s%c%s/A=%06ld %s%s",
             latStr.c_str(), lonStr.c_str(), sym, csBuf, altClamped, cmtBuf, batFull);

    char infoCompact[88];
    snprintf(infoCompact, sizeof(infoCompact), "!%s/%s%c%s/A=%06ld%s",
             latStr.c_str(), lonStr.c_str(), sym, csBuf, altClamped, batShort);

    bool okRf = false;
    bool okIs = false;

    // Intenta APRS-IS primero bajo s_netMutex; en IS siempre sale comentario completo
    bool tryIs = !isRfOnlyAprsMode(_state->transportMode) &&
                 _state->wifiEnabled && _state->aprsIsConnected;
    if (tryIs) {
        String isPkt = String(_state->activeCallsign) + ">" + String(APRS_TOCALL) + ",TCPIP*:" + String(infoFull);
        okIs = isSendLineLocked(isPkt.c_str(), _state);
        DebugLog::recordIsTx(okIs, isPkt.c_str());
    }

    // En AUTO_HYBRID las balizas normales salen solo por IS si hay conexion; RF entra como respaldo o en SOS
    bool sendRf = isRfOnlyAprsMode(_state->transportMode) ||
                  (_state->transportMode == TransportMode::AUTO_HYBRID && (isSos || !okIs));
    if (sendRf) {
        bool hasCustom = (customComment && customComment[0] != '\0');
        bool fullOnRf = isSos || hasCustom || ((_rfBeaconTxCount % kBeaconCommentEveryN) == 0);
        const char* path = resolveRfPath(_config, _state, isSos);
        String packet = buildRfAprsFrame(_state->activeCallsign, path, fullOnRf ? infoFull : infoCompact);
        okRf = transmitLoraAx25(packet, isSos);
        if (okRf) {
            _rfBeaconTxCount++;
        }
    }

    uint8_t okMask = (okRf ? 0x01 : 0x00) | (okIs ? 0x02 : 0x00);
    uint8_t attemptMask = (sendRf ? 0x01 : 0x00) | (tryIs ? 0x02 : 0x00);
    if (attemptMask == 0) {
        attemptMask = (_state->transportMode == TransportMode::WIFI_IS) ? 0x02 : 0x01;
    }

    if (okRf || okIs) {
        signalTxAnim(_state, 1, okMask, true);
        uint32_t okNow = millis();
        _lastBeaconMs = (okNow == 0) ? 1UL : okNow;
        _lastBeaconAttemptMs = 0;
        _lastBeaconWaitLogMs = 0;
        _beaconWaitActive = false;
        _lastBeaconLat = _state->lat;
        _lastBeaconLon = _state->lon;
        _lastBeaconHeading = _state->lastValidHeading;
    } else {
        uint32_t failNow = millis();
        _lastBeaconAttemptMs = (failNow == 0) ? 1UL : failNow;
        signalTxAnim(_state, 1, attemptMask, false);
        bool actuallyTried = tryIs || (sendRf && _radio != nullptr && _state->loraEnabled);
        const char* skipReason = actuallyTried ? nullptr : unavailableBeaconReason(_state, _radio != nullptr);
        if (skipReason) {
            DebugLog::logf(DebugCat::SYS, isSos, "Baliza omitida: %s", skipReason);
        } else {
            DebugLog::logf(DebugCat::SYS, true, "Baliza fallida (modo=%d L=%d IS=%d)",
                           (int)_state->transportMode,
                           (int)_state->loraEnabled,
                           (int)_state->aprsIsConnected);
        }
    }
    return (okRf || okIs);
}

bool TransportManager::sendAprsMessagePacket(const char* addressee, const char* text, uint8_t seqNum) {
    if (_config && _config->isUnconfiguredCallsign(*_state)) return false;

    char paddedDest[10];
    snprintf(paddedDest, sizeof(paddedDest), "%-9.9s", addressee);
    for (int i = 0; i < 9; i++) paddedDest[i] = (char)toupper((unsigned char)paddedDest[i]);

    char payload[128];
    snprintf(payload, sizeof(payload), ":%s:%s{%02u", paddedDest, text, seqNum);

    bool peerOnRf = wasRecentlyHeardOnRf(addressee);
    bool okRf = false;
    bool okIs = false;

    // Intenta APRS-IS primero bajo s_netMutex; si falla o se cerro, cae a RF en AUTO_HYBRID
    bool tryIs = !isRfOnlyAprsMode(_state->transportMode) &&
                 _state->wifiEnabled && _state->aprsIsConnected;
    if (tryIs) {
        String isPkt = String(_state->activeCallsign) + ">" + String(APRS_TOCALL) + ",TCPIP*:" + String(payload);
        okIs = isSendLineLocked(isPkt.c_str(), _state);
        DebugLog::recordIsTx(okIs, isPkt.c_str());
    }

    // En AUTO_HYBRID: bots/estaciones de internet salen solo por IS; vecinos vistos por RF (o sin IS) salen por RF
    bool sendRf = isRfOnlyAprsMode(_state->transportMode) ||
                  (_state->transportMode == TransportMode::AUTO_HYBRID && (!okIs || peerOnRf));
    if (sendRf) {
        const char* path = resolveRfPath(_config, _state, false);
        String rfPkt = buildRfAprsFrame(_state->activeCallsign, path, payload);
        okRf = transmitLoraAx25(rfPkt);
    }
    uint8_t okMask = (okRf ? 0x01 : 0x00) | (okIs ? 0x02 : 0x00);
    uint8_t attemptMask = (sendRf ? 0x01 : 0x00) | (tryIs ? 0x02 : 0x00);
    if (attemptMask == 0) {
        attemptMask = (_state->transportMode == TransportMode::WIFI_IS) ? 0x02 : 0x01;
    }
    signalTxAnim(_state, 1, (okRf || okIs) ? okMask : attemptMask, (okRf || okIs));
    return (okRf || okIs);
}

bool TransportManager::isPeerUsingRfBackoff(const char* addressee) const {
    if (!_state) return true;
    if (isRfOnlyAprsMode(_state->transportMode)) return true;
    if (!_state->wifiEnabled || !_state->aprsIsConnected) return true;
    if (!addressee || addressee[0] == '\0') return true;
    if (wasRecentlyHeardOnRf(addressee)) return true;
    if (wasRecentlySeenViaIgateRf(addressee)) return true;
    return false;
}

void TransportManager::flushDuePendingRfAcks() {
    if (!_state || !_radio || !_state->loraEnabled ||
        _state->transportMode == TransportMode::WIFI_IS) {
        clearPendingRfAcks();
        return;
    }

    uint32_t now = millis();
    char lineBuf[112];
    bool sendNow = false;

    portENTER_CRITICAL(&s_rfAckQueueMux);
    for (size_t i = 0; i < kPendingRfAckMax; i++) {
        if (!s_pendingRfAcks[i].active) continue;
        int32_t delta = (int32_t)(now - s_pendingRfAcks[i].sendAtMs);
        if (delta < 0) continue;
        if (delta > kRfAckExpireMs) {
            s_pendingRfAcks[i].active = false;
            continue;
        }
        strncpy(lineBuf, s_pendingRfAcks[i].line, sizeof(lineBuf) - 1);
        lineBuf[sizeof(lineBuf) - 1] = '\0';
        s_pendingRfAcks[i].active = false;
        sendNow = true;
        break; // Max 1 ACK RF por iteracion para no monopolizar el bus/aire
    }
    portEXIT_CRITICAL(&s_rfAckQueueMux);

    if (sendNow) {
        bool okRf = transmitLoraAx25(String(lineBuf));
        signalTxAnim(_state, 2, 0x01, okRf);
    }
}

void TransportManager::checkBeaconSchedule() {
    if (!_state->hasValidPosition) return;
    if (_config && _config->isUnconfiguredCallsign(*_state)) return;

    uint32_t now = millis();
    bool isConn = _state->wifiEnabled && _state->aprsIsConnected;

    // Detecta transiciones de transporte/canal para disparar baliza pendiente de inmediato
    if (!_beaconTrackInit) {
        _beaconTrackInit = true;
        _lastScheduledTransport = _state->transportMode;
        _lastScheduledIsConn = isConn;
        _lastScheduledLoraEn = _state->loraEnabled;
    } else {
        bool modeChanged = (_state->transportMode != _lastScheduledTransport);
        bool isCameUp = (!_lastScheduledIsConn && isConn);
        bool loraCameUp = (!_lastScheduledLoraEn && _state->loraEnabled);
        if (modeChanged || isCameUp || loraCameUp) {
            _lastBeaconAttemptMs = 0;
            _lastBeaconWaitLogMs = 0;
            _beaconWaitActive = false;
        }
        _lastScheduledTransport = _state->transportMode;
        _lastScheduledIsConn = isConn;
        _lastScheduledLoraEn = _state->loraEnabled;
    }

    if (_lastBeaconMs == 0 && now < 8000UL) return;

    bool due = false;
    bool sendAsSos = _state->sosActive;
    if (sendAsSos) {
        due = (_lastBeaconMs == 0 || (now - _lastBeaconMs >= 60000UL));
    } else if (!_state->smartBeaconing || _state->operatingMode == OperatingMode::FIXED) {
        uint32_t interval = (_state->operatingMode == OperatingMode::FIXED) ? 600000UL : BEACON_INTERVAL_MS;
        due = (_lastBeaconMs == 0 || (now - _lastBeaconMs >= interval));
    } else {
        float spd = _state->speedKmh;
        uint32_t intervalMs = 180000UL;
        float turnThreshold = 32.0f;

        if (_state->operatingMode == OperatingMode::WALK) {
            intervalMs = (spd > 2.0f) ? 60000UL : 180000UL;
            turnThreshold = 40.0f;
        } else if (_state->operatingMode == OperatingMode::BIKE) {
            intervalMs = (spd > 8.0f) ? 35000UL : 120000UL;
            turnThreshold = 30.0f;
        } else if (_state->operatingMode == OperatingMode::DRIVE) {
            if (spd >= 70.0f) intervalMs = 20000UL;
            else if (spd >= 25.0f) intervalMs = 35000UL;
            else intervalMs = 120000UL;
            turnThreshold = 25.0f;
        }

        float hdgDiff = fabs(fmod(_state->lastValidHeading - _lastBeaconHeading + 540.0f, 360.0f) - 180.0f);
        bool turnTrigger = (spd >= 5.0f) && (hdgDiff >= turnThreshold) && (now - _lastBeaconMs >= 15000UL);
        due = (_lastBeaconMs == 0 || (now - _lastBeaconMs >= intervalMs) || turnTrigger);
    }

    if (!due) return;

    // Sin canal TX disponible: registra aviso unico (o cada 60 s en SOS) sin martillar ni animar error
    const char* waitReason = unavailableBeaconReason(_state, _radio != nullptr);
    if (waitReason) {
        bool shouldLog = !_beaconWaitActive ||
                         (sendAsSos && (_lastBeaconWaitLogMs == 0 || (now - _lastBeaconWaitLogMs >= kBeaconSosWaitLogMs)));
        if (shouldLog) {
            _beaconWaitActive = true;
            _lastBeaconWaitLogMs = (now == 0) ? 1UL : now;
            DebugLog::logf(DebugCat::SYS, sendAsSos, "Baliza en espera: %s", waitReason);
        }
        return;
    }

    _beaconWaitActive = false;
    _lastBeaconWaitLogMs = 0;

    // Cooldown anti-rafaga ante fallos reales de TX (socket roto, SPI ocupado, error SX1262)
    uint32_t retryCooldown = sendAsSos ? kBeaconSosRetryCooldownMs : kBeaconRetryCooldownMs;
    if (_lastBeaconAttemptMs != 0 && (now - _lastBeaconAttemptMs < retryCooldown)) {
        return;
    }

    sendPositionBeacon(sendAsSos, nullptr);
}

void TransportManager::loopRadio() {
    if (_state->radioConfigDirty) {
        _state->radioConfigDirty = false;
        applyRadioConfig();
    }

    if (!_radio || !_state->loraEnabled) {
        clearPendingRfAcks();
        return;
    }
    flushDuePendingRfAcks();
    if (!loraRxFlag) return;

    uint8_t rxBuf[256];
    size_t rxLen = 0;
    int16_t rssi = 0;
    float rssiF = 0.0f;
    float snr = 0.0f;
    int16_t rxRc = RADIOLIB_ERR_NONE;
    bool gotErr = false;

    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(150)) == pdTRUE) {
        // Re-verifica dentro de _spiMutex: Core 0 puede haber consumido TX_DONE/CAD_DONE mientras esperabamos
        if (!loraRxFlag) {
            xSemaphoreGive(_spiMutex);
            return;
        }
        loraRxFlag = false;
        rxLen = _radio->getPacketLength();
        if (rxLen > 0 && rxLen < sizeof(rxBuf)) {
            rxRc = (int16_t)_radio->readData(rxBuf, rxLen);
            rssiF = _radio->getRSSI();
            snr = _radio->getSNR();
            if (rxRc == RADIOLIB_ERR_NONE) {
                rssi = (int16_t)rssiF;
            } else {
                gotErr = true;
                rxLen = 0;
            }
        } else if (rxLen >= sizeof(rxBuf)) {
            rxRc = -5;
            gotErr = true;
            rxLen = 0;
        }
        _radio->startReceive();
        xSemaphoreGive(_spiMutex);
    } else {
        return;
    }

    if (gotErr) {
        char errDetail[48];
        if (rxRc == -5) {
            snprintf(errDetail, sizeof(errDetail), "LoRa RX len overflow");
        } else {
            snprintf(errDetail, sizeof(errDetail), "LoRa RX %.0fdBm S%.1f", rssiF, snr);
        }
        DebugLog::recordRfError(rxRc, errDetail);
        return;
    }

    if (rxLen > 0) {
        bool hasLoRaHeader = (rxLen > 3 && rxBuf[0] == '<' && rxBuf[1] == 0xFF && rxBuf[2] == 0x01);
        rxBuf[rxLen] = '\0';
        if (hasLoRaHeader) {
            _state->loraRxCount++;
            _state->lastLoRaRssi = rssi;
            _state->lastLoRaSnr = snr;
            DebugLog::recordRfRx(rssiF, snr, (const char*)&rxBuf[3]);
            processIncomingAprsLine(String((char*)&rxBuf[3]), false, rssi, snr);
        } else {
            DebugLog::logf(DebugCat::RF, false, "RAW(%u) %.0fdBm S%.1f %s",
                           (unsigned)rxLen, rssiF, snr, (const char*)rxBuf);
        }
    }
}

void TransportManager::loopNetwork() {
    if (!_state->wifiEnabled || !s_netMutex) {
        clearPendingIsAcks();
        return;
    }

    uint32_t now = millis();
    if (WiFi.status() != WL_CONNECTED) {
        bool logDrop = false;
        if (s_prevWifiConn) {
            s_prevWifiConn = false;
            logDrop = true;
        }
        if (s_prevIsConn || _state->aprsIsConnected) {
            if (xSemaphoreTake(s_netMutex, pdMS_TO_TICKS(100)) == pdTRUE) {
                resetAprsClientLocked();
                xSemaphoreGive(s_netMutex);
            }
        }
        _state->wifiConnected = false;
        _state->aprsIsConnected = false;
        s_prevIsConn = false;
        if (logDrop) {
            DebugLog::log(DebugCat::IS, true, "WiFi desconectado");
        }

        if (!_state->wifiScanInProgress &&
            (_lastWifiAttemptMs == 0 || (now - _lastWifiAttemptMs > s_wifiNextRetryGapMs))) {
            _lastWifiAttemptMs = now;
            uint8_t prevSlot = _state->activeWifiSlot;
            for (int offset = 1; offset <= 3; offset++) {
                uint8_t slot = (prevSlot + offset) % 3;
                if (strlen(_state->wifiSsids[slot]) > 0) {
                    if (slot != prevSlot) {
                        WiFi.disconnect(false);
                    }
                    _state->activeWifiSlot = slot;
                    s_wifiRetryAttempts++;
                    s_wifiNextRetryGapMs = (s_wifiRetryAttempts > kWifiRetryFastLimit)
                                               ? kWifiRetrySlowGapMs
                                               : kWifiRetryFastGapMs;
                    if (s_wifiRetryAttempts <= 3UL) {
                        s_lastWifiTryLogMs = now;
                        DebugLog::logf(DebugCat::IS, false, "WiFi try R%u %.18s",
                                       slot + 1, _state->wifiSsids[slot]);
                    } else if (now - s_lastWifiTryLogMs >= kWifiQuietLogMs) {
                        s_lastWifiTryLogMs = now;
                        DebugLog::logf(DebugCat::IS, false, "WiFi sin red (%lu intentos)",
                                       (unsigned long)s_wifiRetryAttempts);
                    }
                    WiFi.begin(_state->wifiSsids[slot], _state->wifiPasses[slot]);
                    break;
                }
            }
        }
        return;
    }

    _state->wifiConnected = true;
    _state->wifiRssi = (int8_t)WiFi.RSSI();
    if (!s_prevWifiConn) {
        s_prevWifiConn = true;
        s_wifiRetryAttempts = 0;
        s_lastWifiTryLogMs = 0;
        s_wifiNextRetryGapMs = kWifiRetryFastGapMs;
        DebugLog::logf(DebugCat::IS, false, "WiFi OK S%u %ddBm",
                       _state->activeWifiSlot + 1, _state->wifiRssi);
    }

    if (isRfOnlyAprsMode(_state->transportMode)) {
        clearPendingIsAcks();
        if (s_prevIsConn || _state->aprsIsConnected) {
            if (xSemaphoreTake(s_netMutex, pdMS_TO_TICKS(150)) == pdTRUE) {
                resetAprsClientLocked();
                xSemaphoreGive(s_netMutex);
            }
        }
        _state->aprsIsConnected = false;
        s_prevIsConn = false;
        return;
    }

    if (_config && _config->isUnconfiguredCallsign(*_state)) {
        return;
    }

    // 1. Chequeo de estado, reconexion y keepalive bajo s_netMutex (logs siempre fuera del mutex)
    bool needConnect = false;
    bool logIsLost = false;
    bool logPingFail = false;
    bool logRxTimeout = false;
    bool logCallChange = false;

    if (xSemaphoreTake(s_netMutex, pdMS_TO_TICKS(150)) != pdTRUE) {
        return;
    }

    if (!_state->wifiEnabled || isRfOnlyAprsMode(_state->transportMode)) {
        resetAprsClientLocked();
        _state->aprsIsConnected = false;
        s_prevIsConn = false;
        xSemaphoreGive(s_netMutex);
        return;
    }

    if (!aprsClient.connected()) {
        resetAprsClientLocked();
        if (s_prevIsConn) {
            s_prevIsConn = false;
            logIsLost = true;
        }
        _state->aprsIsConnected = false;
        if (now - _lastAprsIsAttemptMs > 10000UL) {
            _lastAprsIsAttemptMs = now;
            needConnect = true;
        }
    } else if (s_isLoggedCallsign[0] != '\0' &&
               strcasecmp(s_isLoggedCallsign, _state->activeCallsign) != 0) {
        // Cambio de indicativo/SSID activo: reconectar APRS-IS con la nueva identidad
        resetAprsClientLocked();
        _state->aprsIsConnected = false;
        s_prevIsConn = false;
        _lastAprsIsAttemptMs = now;
        needConnect = true;
        logCallChange = true;
    } else if (s_lastAprsIsRxMs != 0 && (now - s_lastAprsIsRxMs) > kAprsIsRxTimeoutMs) {
        // Detecta socket APRS-IS "sordo" en lectura (TCP abierto sin # aprsc ni tramas)
        resetAprsClientLocked();
        _state->aprsIsConnected = false;
        s_prevIsConn = false;
        _lastAprsIsAttemptMs = now;
        logRxTimeout = true;
    } else {
        _state->aprsIsConnected = true;
        if (now - _lastAprsIsPingMs > 45000UL) {
            _lastAprsIsPingMs = now;
            const char* ping = "# CA3EAP T-Deck keepalive";
            size_t written = aprsClient.println(ping);
            if (written < strlen(ping)) {
                resetAprsClientLocked();
                _state->aprsIsConnected = false;
                s_prevIsConn = false;
                logPingFail = true;
            }
        }
    }

    if (needConnect) {
        const char* server = _config ? _config->getAprsIsServer(_state->aprsIsServerIdx) : "rotate.aprs2.net";
        bool connOk = false;
        if (aprsClient.connect(server, APRSIS_PORT, 2000)) {
            double fLat = _state->hasValidPosition ? _state->lat : _state->manualLat;
            double fLon = _state->hasValidPosition ? _state->lon : _state->manualLon;

            char rootCall[12];
            extractRootCall(_state->baseCallsign, rootCall, sizeof(rootCall));

            // Incluye g/ para recibir mensajes dirigidos a nuestro indicativo activo, base y raiz
            // sin SSID incluso si el bot no emite posicion dentro de APRSIS_FILTER_KM.
            char gFilter[48];
            snprintf(gFilter, sizeof(gFilter), "g/%s", _state->activeCallsign);
            if (_state->baseCallsign[0] != '\0' &&
                strcasecmp(_state->baseCallsign, _state->activeCallsign) != 0) {
                size_t cur = strlen(gFilter);
                snprintf(gFilter + cur, sizeof(gFilter) - cur, "/%s", _state->baseCallsign);
            }
            if (rootCall[0] != '\0' &&
                strcasecmp(rootCall, _state->activeCallsign) != 0 &&
                strcasecmp(rootCall, _state->baseCallsign) != 0) {
                size_t cur = strlen(gFilter);
                snprintf(gFilter + cur, sizeof(gFilter) - cur, "/%s", rootCall);
            }

            char login[192];
            snprintf(login, sizeof(login), "user %s pass %u vers CA3EAP-T-Deck %s filter r/%.3f/%.3f/%d %s",
                     _state->activeCallsign, _state->aprsPasscode, FW_VERSION, fLat, fLon, APRSIS_FILTER_KM, gFilter);
            size_t written = aprsClient.println(login);
            if (written >= strlen(login)) {
                s_isLineLen = 0;
                s_isLineOverflow = false;
                strncpy(s_isLoggedCallsign, _state->activeCallsign, sizeof(s_isLoggedCallsign) - 1);
                s_isLoggedCallsign[sizeof(s_isLoggedCallsign) - 1] = '\0';
                _state->aprsIsConnected = true;
                s_prevIsConn = true;
                uint32_t loginNow = millis();
                _lastAprsIsPingMs = loginNow;
                s_lastAprsIsRxMs = (loginNow == 0) ? 1 : loginNow;
                connOk = true;
            } else {
                resetAprsClientLocked();
            }
        } else {
            resetAprsClientLocked();
        }
        xSemaphoreGive(s_netMutex);
        if (logCallChange) {
            DebugLog::logf(DebugCat::IS, false, "IS re-login %s", _state->activeCallsign);
        } else if (logIsLost) {
            DebugLog::log(DebugCat::IS, true, "APRS-IS desconectado");
        }
        DebugLog::logf(DebugCat::IS, !connOk, "IS %s %s", connOk ? "OK" : "FAIL", server);
        return;
    }

    xSemaphoreGive(s_netMutex);

    if (logIsLost) {
        DebugLog::log(DebugCat::IS, true, "APRS-IS desconectado");
        return;
    }
    if (logRxTimeout) {
        DebugLog::log(DebugCat::IS, true, "APRS-IS RX timeout -> reconect");
        return;
    }
    if (logPingFail) {
        DebugLog::log(DebugCat::IS, true, "APRS-IS keepalive ERR");
        return;
    }
    if (!_state->aprsIsConnected) {
        return;
    }

    // Envia ACKs retrasados (IS -> RF qAR/qAO) que ya cumplieron su ventana de 3.5 s
    flushDuePendingIsAcks(_state);

    // 2. Lectura byte-a-byte no bloqueante (hasta 8 lineas por ciclo; libera s_netMutex antes de procesar)
    for (int lineIter = 0; lineIter < 8; lineIter++) {
        bool gotLine = false;
        String lineOut;

        if (xSemaphoreTake(s_netMutex, pdMS_TO_TICKS(100)) != pdTRUE) break;
        if (!_state->wifiEnabled || isRfOnlyAprsMode(_state->transportMode) ||
            !_state->aprsIsConnected || !aprsClient.connected()) {
            resetAprsClientLocked();
            _state->aprsIsConnected = false;
            s_prevIsConn = false;
            xSemaphoreGive(s_netMutex);
            break;
        }

        bool sawRxData = false;
        while (aprsClient.available() > 0) {
            int b = aprsClient.read();
            if (b < 0) break;
            sawRxData = true;
            char ch = (char)b;
            if (ch == '\r') continue;
            if (ch == '\n') {
                if (!s_isLineOverflow && s_isLineLen > 0) {
                    s_isLineBuf[s_isLineLen] = '\0';
                    lineOut = String(s_isLineBuf);
                    gotLine = true;
                }
                s_isLineLen = 0;
                s_isLineOverflow = false;
                if (gotLine) break;
                continue;
            }
            if (!s_isLineOverflow) {
                if (s_isLineLen + 1 < sizeof(s_isLineBuf)) {
                    s_isLineBuf[s_isLineLen++] = ch;
                } else {
                    s_isLineOverflow = true;
                    s_isLineLen = 0;
                }
            }
        }
        if (sawRxData) {
            uint32_t rxNow = millis();
            s_lastAprsIsRxMs = (rxNow == 0) ? 1 : rxNow;
        }
        xSemaphoreGive(s_netMutex);

        if (!gotLine) break;
        lineOut.trim();
        if (lineOut.length() > 0 && !lineOut.startsWith("#")) {
            processIncomingAprsLine(lineOut, true, 0, 0.0f);
        }
    }
}

void TransportManager::parseWeatherFields(const char* infoStr, WeatherData& wx) {
    ParsedWxDetails d{};
    size_t consumed = 0;
    parseWeatherDetails(infoStr, true, d, consumed);
    if (d.hasTemp)     { wx.tempC = d.tempC;             wx.hasTemp = true; }
    if (d.hasHumidity) { wx.humidityPct = d.humidityPct; wx.hasHumidity = true; }
    if (d.hasPressure) { wx.pressureHpa = d.pressureHpa; wx.hasPressure = true; }
    if (d.hasWind)     { wx.windKmh = d.windKmh;         wx.hasWind = true; }
}

void TransportManager::processIncomingAprsLine(const String& rawLine, bool fromInternet, int16_t rssi, float snr) {
    String workLine = rawLine;
    int gtIdx = -1;
    int colonIdx = -1;
    String outerSender;
    String sender;
    String info;
    char dti = 0;

    // Desenvuelve trafico APRS de terceros (DTI '}') hasta 2 niveles (iGates LoRa APLRG1)
    for (int unwrap = 0; unwrap < 3; unwrap++) {
        gtIdx = workLine.indexOf('>');
        colonIdx = workLine.indexOf(':', gtIdx + 1);
        if (gtIdx <= 0 || colonIdx <= gtIdx) return;

        sender = workLine.substring(0, gtIdx);
        sender.trim();
        sender.toUpperCase();
        if (unwrap == 0) {
            outerSender = sender;
            if (sender == String(_state->activeCallsign)) return;
        }

        info = workLine.substring(colonIdx + 1);
        if (info.length() == 0) return;

        dti = info.charAt(0);
        if (dti == '}') {
            workLine = info.substring(1);
            continue;
        }
        break;
    }
    if (sender == String(_state->activeCallsign)) return;
    if (dti == '}') return;

    // Registra solo el emisor RF real (no estaciones de internet envueltas en '}')
    if (!fromInternet && outerSender.length() > 0 && outerSender != String(_state->activeCallsign)) {
        markHeardOnRf(outerSender.c_str());
    }

    // 1. Mensajes APRS (:DESTINATARIO:texto{seq)
    if (dti == ':' && info.length() >= 11 && info.charAt(10) == ':') {
        String dest = info.substring(1, 10);
        dest.trim();
        dest.toUpperCase();

        char rootCall[12];
        extractRootCall(_state->baseCallsign, rootCall, sizeof(rootCall));
        bool destIsMe = (dest == String(_state->activeCallsign)) ||
                        (dest == String(_state->baseCallsign)) ||
                        (rootCall[0] != '\0' && dest == String(rootCall));

        if (destIsMe) {
            if (fromInternet) {
                DebugLog::recordIsRx(rawLine.c_str());
                if (isFromRfViaIgate(rawLine)) {
                    markSeenViaIgateRf(sender.c_str());
                } else {
                    forgetIgateRfPeer(sender.c_str());
                }
            } else {
                // Si el mensaje entro por RF (incluso via '}'), recuerda al remitente para responder por RF
                markHeardOnRf(sender.c_str());
            }

            // Si nos escribe o confirma ACK/REJ, sabemos con certeza que admite mensajeria APRS
            _store->markStationCanMessage(sender.c_str());

            String msgBody = info.substring(11);
            uint8_t ackSeq = 0;
            if (parseStrictAckRej(msgBody, "ack", ackSeq)) {
                if (_store->markAcked(sender.c_str(), ackSeq)) {
                    _state->ackJustReceived = true;
                }
                return;
            }
            if (parseStrictAckRej(msgBody, "rej", ackSeq)) {
                _store->markRejected(sender.c_str(), ackSeq);
                return;
            }

            uint8_t rxSeq = 0;
            String rxMsgId = "";
            extractTrailingMsgId(msgBody, rxMsgId, rxSeq);
            while (msgBody.length() > 0 && (msgBody.endsWith(" ") || msgBody.endsWith("\t"))) {
                msgBody.remove(msgBody.length() - 1);
            }

            bool isNewMsg = _store->recordIncoming(sender.c_str(), msgBody.c_str(), rxSeq, rxMsgId.c_str());
            if (isNewMsg) {
                _state->unreadMessages++;
                strncpy(_state->lastMsgSender, sender.c_str(), sizeof(_state->lastMsgSender) - 1);
                _state->lastMsgSender[sizeof(_state->lastMsgSender) - 1] = '\0';
                _state->hasNewIncomingMsg = true;
            } else {
                DebugLog::logf(fromInternet ? DebugCat::IS : DebugCat::RF, false,
                               "MSG DUP omit %s{%s", sender.c_str(),
                               rxMsgId.length() > 0 ? rxMsgId.c_str() : "-");
            }

            // El ACK se responde siempre (incluso en duplicados) para detener reintentos del emisor
            if (rxMsgId.length() > 0) {
                char ackText[16];
                snprintf(ackText, sizeof(ackText), "ack%s", rxMsgId.c_str());
                char paddedSender[10];
                snprintf(paddedSender, sizeof(paddedSender), "%-9.9s", sender.c_str());
                String ackPayload = ":" + String(paddedSender) + ":" + String(ackText);

                if (!fromInternet) {
                    if (_state->loraEnabled && _state->transportMode != TransportMode::WIFI_IS) {
                        const char* path = resolveRfPath(_config, _state, false);
                        String ackRf = buildRfAprsFrame(_state->activeCallsign, path, ackPayload.c_str());
                        int qRes = queuePendingRfAck(sender.c_str(), ackText, ackRf.c_str());
                        if (qRes == 1) {
                            DebugLog::logf(DebugCat::RF, false, "RF ACK cola %s %s", sender.c_str(), ackText);
                        } else if (qRes < 0) {
                            bool okRf = transmitLoraAx25(ackRf);
                            signalTxAnim(_state, 2, 0x01, okRf);
                        }
                    }
                } else if (_state->wifiEnabled && _state->aprsIsConnected) {
                    String ackIs = String(_state->activeCallsign) + ">" + String(APRS_TOCALL) +
                                   ",TCPIP*:" + ackPayload;
                    if (isFromRfViaIgate(rawLine)) {
                        int qRes = queuePendingIsAck(sender.c_str(), ackText, ackIs.c_str());
                        if (qRes == 1) {
                            DebugLog::logf(DebugCat::IS, false, "IS ACK cola %s %s", sender.c_str(), ackText);
                        } else if (qRes < 0) {
                            bool okIs = isSendLineLocked(ackIs.c_str(), _state);
                            DebugLog::recordIsTx(okIs, ackIs.c_str());
                            signalTxAnim(_state, 2, 0x02, okIs);
                        }
                    } else {
                        bool okIs = isSendLineLocked(ackIs.c_str(), _state);
                        DebugLog::recordIsTx(okIs, ackIs.c_str());
                        signalTxAnim(_state, 2, 0x02, okIs);
                    }
                }
            }
        }
        return;
    }

    // 2. Posicion sin compresion o comprimida Base-91 (!, =, /, @) u Objeto (;)
    int posOffset = -1;
    bool isObj = false;
    String entityName = sender;

    if (dti == '!' || dti == '=') {
        posOffset = 1;
    } else if ((dti == '/' || dti == '@') && info.length() >= 21) {
        posOffset = 8;
    } else if (dti == ';' && info.length() >= 31 && info.charAt(10) == '*') {
        entityName = info.substring(1, 10);
        entityName.trim();
        entityName.toUpperCase();
        posOffset = 18;
        isObj = true;
    }

    bool parsedPos = false;
    bool usedBase91 = false;
    double lat = 0.0;
    double lon = 0.0;
    char sym = '-';
    uint8_t compC = ' ';
    uint8_t compS = ' ';
    uint8_t compT = ' ';
    String rawComment = "";

    // 2a. Formato sin compresion (DDMM.MMN/DDDMM.MMEs)
    if (posOffset >= 0 && info.length() >= posOffset + 19) {
        String posPart = info.substring(posOffset, posOffset + 19);
        char latHemi = posPart.charAt(7);
        char lonHemi = posPart.charAt(17);

        if ((latHemi == 'N' || latHemi == 'S') && (lonHemi == 'E' || lonHemi == 'W') &&
            isdigit((unsigned char)posPart.charAt(0)) && isdigit((unsigned char)posPart.charAt(1)) &&
            isdigit((unsigned char)posPart.charAt(9)) && isdigit((unsigned char)posPart.charAt(10))) {
            double latDeg = posPart.substring(0, 2).toDouble();
            double latMin = posPart.substring(2, 7).toDouble();
            lat = latDeg + (latMin / 60.0);
            if (latHemi == 'S') lat = -lat;

            double lonDeg = posPart.substring(9, 12).toDouble();
            double lonMin = posPart.substring(12, 17).toDouble();
            lon = lonDeg + (lonMin / 60.0);
            if (lonHemi == 'W') lon = -lon;

            sym = posPart.charAt(18);
            rawComment = info.substring(posOffset + 19);
            parsedPos = (lat >= -90.0 && lat <= 90.0 && lon >= -180.0 && lon <= 180.0);
        }
    }

    // 2b. Fallback: Formato comprimido Base-91 (13 bytes: table + yyyy + xxxx + sym + cs + t)
    if (!parsedPos && posOffset >= 0 && info.length() >= posOffset + 13) {
        char tbl = info.charAt(posOffset);
        bool validTbl = (tbl == '/' || tbl == '\\' ||
                         (tbl >= 'A' && tbl <= 'Z') ||
                         (tbl >= '0' && tbl <= '9'));
        bool validB91 = true;
        for (int i = 1; i <= 8; i++) {
            uint8_t ch = (uint8_t)info.charAt(posOffset + i);
            if (ch < 33 || ch > 123) {
                validB91 = false;
                break;
            }
        }
        if (validTbl && validB91) {
            int32_t y = (int32_t)(info.charAt(posOffset + 1) - 33) * 753571L +
                        (int32_t)(info.charAt(posOffset + 2) - 33) * 8281L +
                        (int32_t)(info.charAt(posOffset + 3) - 33) * 91L +
                        (int32_t)(info.charAt(posOffset + 4) - 33);
            int32_t x = (int32_t)(info.charAt(posOffset + 5) - 33) * 753571L +
                        (int32_t)(info.charAt(posOffset + 6) - 33) * 8281L +
                        (int32_t)(info.charAt(posOffset + 7) - 33) * 91L +
                        (int32_t)(info.charAt(posOffset + 8) - 33);
            double cLat = 90.0 - ((double)y / 380926.0);
            double cLon = -180.0 + ((double)x / 190463.0);
            if (cLat >= -90.0 && cLat <= 90.0 && cLon >= -180.0 && cLon <= 180.0) {
                lat = cLat;
                lon = cLon;
                sym = info.charAt(posOffset + 9);
                compC = (uint8_t)info.charAt(posOffset + 10);
                compS = (uint8_t)info.charAt(posOffset + 11);
                compT = (uint8_t)info.charAt(posOffset + 12);
                rawComment = info.substring(posOffset + 13);
                parsedPos = true;
                usedBase91 = true;
            }
        }
    }

    if (!parsedPos) {
        if (!fromInternet) {
            DebugLog::logf(DebugCat::RF, false, "Sin decod DTI '%c' %s", dti, sender.c_str());
        }
        return;
    }

    // 3. Formateo legible de comentario, WX, altitud, rumbo/velocidad y limpieza DAO/TLM
    bool isWx = (sym == '_');
    bool hasAlt = false;
    int altM = 0;
    bool hasCourse = false;
    int courseDeg = 0;
    bool hasSpeed = false;
    float speedKmh = 0.0f;
    bool hadTelemetry = false;
    ParsedWxDetails wxDetails{};

    if (usedBase91 && compC >= 33 && compC <= 122 && compS >= 33 && compS <= 122) {
        bool isCompressedAlt = (compT >= 33) && (((compT - 33) & 0x18) == 0x10);
        if (isCompressedAlt) {
            int csVal = (int)(compC - 33) * 91 + (int)(compS - 33);
            double altFt = pow(1.002, (double)csVal);
            if (altFt >= -1500.0 && altFt <= 150000.0) {
                hasAlt = true;
                altM = (int)round(altFt * 0.3048);
            }
        } else {
            int dir = ((int)(compC - 33) * 4) % 360;
            float knots = powf(1.08f, (float)(compS - 33)) - 1.0f;
            if (knots >= 0.0f && knots <= 220.0f) {
                float kmh = knots * 1.852f;
                if (isWx) {
                    wxDetails.hasWind = true;
                    wxDetails.windKmh = kmh;
                    wxDetails.hasAny = true;
                    if (knots >= 0.5f) {
                        wxDetails.hasWindDir = true;
                        wxDetails.windDirDeg = dir;
                    }
                } else if (kmh >= 1.5f) {
                    hasSpeed = true;
                    speedKmh = kmh;
                    hasCourse = true;
                    courseDeg = dir;
                }
            }
        }
    }

    char formattedComment[80];
    formattedComment[0] = '\0';

    if (isWx) {
        size_t consumed = 0;
        parseWeatherDetails(rawComment.c_str(), true, wxDetails, consumed);

        String tail = rawComment.substring((unsigned int)consumed);
        extractAndRemoveAltitude(tail, hasAlt, altM);

        // Omite solo codigos de equipo pegados (ej. eMB50, X1d) sin recortar palabras como LoRa o iGate
        int skipLen = 0;
        if (consumed > 0 && isLeadingWxEquipCode(tail, skipLen)) {
            tail = (skipLen < (int)tail.length()) ? tail.substring(skipLen) : "";
        }

        stripDaoAndTelemetry(tail, hadTelemetry);
        char cleanTail[64];
        normalizeSpacesAndPrintable(tail, cleanTail, sizeof(cleanTail));
        formatWxComment(wxDetails, hasAlt, altM, cleanTail, hadTelemetry,
                        formattedComment, sizeof(formattedComment));
    } else {
        String work = rawComment;
        stripDaoAndTelemetry(work, hadTelemetry);
        extractAndRemoveAltitude(work, hasAlt, altM);
        char phgRngBadge[16];
        phgRngBadge[0] = '\0';
        if (!usedBase91) {
            parseLeadingCourseSpeed(work, hasCourse, courseDeg, hasSpeed, speedKmh);
            parseLeadingPhgRng(work, phgRngBadge, sizeof(phgRngBadge));
        }

        char cleanTail[72];
        normalizeSpacesAndPrintable(work, cleanTail, sizeof(cleanTail));

        char tok[24];
        if (hasSpeed && speedKmh >= 1.5f) {
            if (hasCourse) {
                snprintf(tok, sizeof(tok), "%s %.0fkm/h", degToCardinalEs(courseDeg), speedKmh);
            } else {
                snprintf(tok, sizeof(tok), "%.0fkm/h", speedKmh);
            }
            appendToken(formattedComment, sizeof(formattedComment), tok);
        }
        if (hasAlt) {
            snprintf(tok, sizeof(tok), "%dm", altM);
            appendToken(formattedComment, sizeof(formattedComment), tok);
        }
        if (phgRngBadge[0] != '\0') {
            appendToken(formattedComment, sizeof(formattedComment), phgRngBadge);
        }
        if (cleanTail[0] != '\0') {
            appendToken(formattedComment, sizeof(formattedComment), cleanTail);
        }
        if (formattedComment[0] == '\0' && hadTelemetry) {
            appendToken(formattedComment, sizeof(formattedComment), "[TLM]");
        }
    }

    StationInfo st{};
    strncpy(st.callsign, entityName.c_str(), sizeof(st.callsign) - 1);
    st.callsign[sizeof(st.callsign) - 1] = '\0';
    strncpy(st.comment, formattedComment, sizeof(st.comment) - 1);
    st.comment[sizeof(st.comment) - 1] = '\0';
    st.symbol = sym;
    st.lat = lat;
    st.lon = lon;
    st.distanceKm = -1.0f;
    st.rssi = rssi;
    st.snr = snr;
    st.viaInternet = fromInternet;
    st.canMessage = (dti == '=' || dti == '@') || isKnownMessagingBot(entityName.c_str());
    st.isObject = isObj;
    st.isWx = isWx;
    st.lastSeenMs = millis();

    if (_state->hasValidPosition) {
        double dLat = radians(st.lat - _state->lat);
        double dLon = radians(st.lon - _state->lon);
        double a = sin(dLat / 2) * sin(dLat / 2) +
                   cos(radians(_state->lat)) * cos(radians(st.lat)) * sin(dLon / 2) * sin(dLon / 2);
        st.distanceKm = (float)(6371.0 * 2.0 * atan2(sqrt(a), sqrt(1.0 - a)));

        double y = sin(dLon) * cos(radians(st.lat));
        double x = cos(radians(_state->lat)) * sin(radians(st.lat)) -
                   sin(radians(_state->lat)) * cos(radians(st.lat)) * cos(dLon);
        st.bearingDeg = fmod((degrees(atan2(y, x)) + 360.0), 360.0);
    }

    if (fromInternet) {
        if (isFromRfViaIgate(rawLine)) {
            markSeenViaIgateRf(entityName.c_str());
        } else if (!isObj) {
            forgetIgateRfPeer(entityName.c_str());
        }
    }

    _store->upsertStation(st);

    if (st.isWx && (!_state->localWx.valid || st.distanceKm < _state->localWx.distanceKm ||
                    (millis() - _state->localWx.updatedMs > 900000UL))) {
        WeatherData wx{};
        wx.valid = true;
        strncpy(wx.callsign, st.callsign, sizeof(wx.callsign) - 1);
        wx.callsign[sizeof(wx.callsign) - 1] = '\0';
        wx.distanceKm = st.distanceKm;
        wx.viaInternet = fromInternet;
        wx.updatedMs = millis();
        if (wxDetails.hasTemp)     { wx.tempC = wxDetails.tempC;             wx.hasTemp = true; }
        if (wxDetails.hasHumidity) { wx.humidityPct = wxDetails.humidityPct; wx.hasHumidity = true; }
        if (wxDetails.hasPressure) { wx.pressureHpa = wxDetails.pressureHpa; wx.hasPressure = true; }
        if (wxDetails.hasWind)     { wx.windKmh = wxDetails.windKmh;         wx.hasWind = true; }
        if (wx.hasTemp || wx.hasPressure || wx.hasHumidity) {
            _state->localWx = wx;
        }
    }
}