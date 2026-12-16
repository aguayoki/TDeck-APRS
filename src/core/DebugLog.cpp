#include "DebugLog.h"
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static DebugEntry s_entries[DebugLog::kMaxEntries];
static size_t s_head = 0;
static size_t s_count = 0;
static uint32_t s_version = 1;

static DebugStats s_stats = {
    -999,   // loraInitCode (sin reportar)
    -999,   // rxBoostCode (sin reportar)
    0, 0,   // rfRxOk, rfRxErr
    0, 0,   // rfTxOk, rfTxErr
    0, 0,   // isTxOk, isRxOk
    0.0f,   // lastRssi
    0.0f,   // lastSnr
    0,      // lastErrCode
    false,  // hasLastRx
    0,      // lastRxMs
    true    // mirrorToSerial
};

static const char* catName(DebugCat cat) {
    switch (cat) {
        case DebugCat::RF:  return "RF";
        case DebugCat::IS:  return "IS";
        case DebugCat::GPS: return "GPS";
        default:            return "SYS";
    }
}

static bool matchesFilter(const DebugEntry& e, DebugFilter filter) {
    switch (filter) {
        case DebugFilter::RF:  return e.cat == DebugCat::RF;
        case DebugFilter::IS:  return e.cat == DebugCat::IS;
        case DebugFilter::GPS: return e.cat == DebugCat::GPS;
        case DebugFilter::ERR: return e.isError;
        default:               return true;
    }
}

static void sanitizePacket(const char* in, char* out, size_t outLen) {
    if (!out || outLen == 0) return;
    if (!in) { out[0] = '\0'; return; }

    size_t i = 0;
    size_t o = 0;

    // Convierte cabecera binaria LoRa APRS (0x3C 0xFF 0x01) en etiqueta legible
    if ((uint8_t)in[0] == 0x3C && (uint8_t)in[1] == 0xFF && (uint8_t)in[2] == 0x01) {
        if (outLen > 6) {
            memcpy(out, "<LoRa>", 6);
            o = 6;
            i = 3;
        }
    }

    while (in[i] != '\0' && o + 1 < outLen) {
        uint8_t ch = (uint8_t)in[i++];
        if (ch == '\r' || ch == '\n') continue;
        out[o++] = (ch >= 32 && ch <= 126) ? (char)ch : '.';
    }
    out[o] = '\0';
}

void DebugLog::log(DebugCat cat, bool isError, const char* msg) {
    if (!msg) return;

    DebugEntry e{};
    e.ms = millis();
    e.cat = cat;
    e.isError = isError;
    sanitizePacket(msg, e.text, sizeof(e.text));

    bool doSerial = false;
    portENTER_CRITICAL(&s_mux);
    s_entries[s_head] = e;
    s_head = (s_head + 1) % kMaxEntries;
    if (s_count < kMaxEntries) s_count++;
    s_version++;
    doSerial = s_stats.mirrorToSerial;
    portEXIT_CRITICAL(&s_mux);

    if (doSerial && Serial) {
        Serial.printf("[%lu][%s]%s %s\n",
                      (unsigned long)(e.ms / 1000UL),
                      catName(cat),
                      isError ? "[ERR]" : "",
                      e.text);
    }
}

void DebugLog::logf(DebugCat cat, bool isError, const char* fmt, ...) {
    char buf[120];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    log(cat, isError, buf);
}

void DebugLog::setLoraInitStatus(int16_t initCode, int16_t boostCode) {
    portENTER_CRITICAL(&s_mux);
    s_stats.loraInitCode = initCode;
    s_stats.rxBoostCode = boostCode;
    s_version++;
    portEXIT_CRITICAL(&s_mux);

    logf(DebugCat::RF, (initCode != 0 || boostCode != 0),
         "Init SX1262=%d RxBoost=%d", initCode, boostCode);
}

void DebugLog::recordRfRx(float rssi, float snr, const char* rawPacket) {
    portENTER_CRITICAL(&s_mux);
    s_stats.rfRxOk++;
    s_stats.lastRssi = rssi;
    s_stats.lastSnr = snr;
    s_stats.hasLastRx = true;
    s_stats.lastRxMs = millis();
    s_version++;
    portEXIT_CRITICAL(&s_mux);

    char clean[100];
    sanitizePacket(rawPacket, clean, sizeof(clean));
    logf(DebugCat::RF, false, "RX %.0fdBm S%.1f %s", rssi, snr, clean);
}

void DebugLog::recordRfError(int16_t errCode, const char* detail) {
    portENTER_CRITICAL(&s_mux);
    s_stats.rfRxErr++;
    s_stats.lastErrCode = errCode;
    s_version++;
    portEXIT_CRITICAL(&s_mux);

    logf(DebugCat::RF, true, "ERR %d %s", errCode, detail ? detail : "");
}

void DebugLog::recordRfTx(bool ok, int16_t errCode, const char* rawPacket) {
    portENTER_CRITICAL(&s_mux);
    if (ok) s_stats.rfTxOk++;
    else {
        s_stats.rfTxErr++;
        s_stats.lastErrCode = errCode;
    }
    s_version++;
    portEXIT_CRITICAL(&s_mux);

    char clean[100];
    sanitizePacket(rawPacket, clean, sizeof(clean));
    if (ok) logf(DebugCat::RF, false, "TX OK %s", clean);
    else    logf(DebugCat::RF, true, "TX ERR %d %s", errCode, clean);
}

void DebugLog::recordIsTx(bool ok, const char* rawPacket) {
    portENTER_CRITICAL(&s_mux);
    if (ok) s_stats.isTxOk++;
    s_version++;
    portEXIT_CRITICAL(&s_mux);

    char clean[100];
    sanitizePacket(rawPacket, clean, sizeof(clean));
    logf(DebugCat::IS, !ok, "TX %s %s", ok ? "OK" : "ERR", clean);
}

void DebugLog::recordIsRx(const char* rawPacket) {
    portENTER_CRITICAL(&s_mux);
    s_stats.isRxOk++;
    s_version++;
    portEXIT_CRITICAL(&s_mux);

    char clean[100];
    sanitizePacket(rawPacket, clean, sizeof(clean));
    logf(DebugCat::IS, false, "RX %s", clean);
}

void DebugLog::setMirrorToSerial(bool enabled) {
    portENTER_CRITICAL(&s_mux);
    s_stats.mirrorToSerial = enabled;
    portEXIT_CRITICAL(&s_mux);
}

void DebugLog::clear() {
    portENTER_CRITICAL(&s_mux);
    s_head = 0;
    s_count = 0;
    s_version++;
    portEXIT_CRITICAL(&s_mux);
}

size_t DebugLog::getFilteredCount(DebugFilter filter) {
    size_t matched = 0;
    portENTER_CRITICAL(&s_mux);
    size_t start = (s_head + kMaxEntries - s_count) % kMaxEntries;
    for (size_t i = 0; i < s_count; i++) {
        if (matchesFilter(s_entries[(start + i) % kMaxEntries], filter)) {
            matched++;
        }
    }
    portEXIT_CRITICAL(&s_mux);
    return matched;
}

bool DebugLog::getFilteredEntry(DebugFilter filter, size_t idxFromOldest, DebugEntry& out) {
    bool found = false;
    portENTER_CRITICAL(&s_mux);
    size_t start = (s_head + kMaxEntries - s_count) % kMaxEntries;
    size_t seen = 0;
    for (size_t i = 0; i < s_count; i++) {
        const DebugEntry& e = s_entries[(start + i) % kMaxEntries];
        if (!matchesFilter(e, filter)) continue;
        if (seen == idxFromOldest) {
            out = e;
            found = true;
            break;
        }
        seen++;
    }
    portEXIT_CRITICAL(&s_mux);
    return found;
}

DebugStats DebugLog::getStats() {
    DebugStats copy{};
    portENTER_CRITICAL(&s_mux);
    copy = s_stats;
    portEXIT_CRITICAL(&s_mux);
    return copy;
}

uint32_t DebugLog::getVersion() {
    uint32_t v;
    portENTER_CRITICAL(&s_mux);
    v = s_version;
    portEXIT_CRITICAL(&s_mux);
    return v;
}