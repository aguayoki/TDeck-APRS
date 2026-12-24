#include "DebugLog.h"
#include "defaults.h"
#include <SD.h>
#include <esp_attr.h>
#include <esp_heap_caps.h>
#include <freertos/portmacro.h>
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#if defined(ENABLE_AUTO_DEBUG_LOG)
static constexpr bool kAutoLogEnabled = (ENABLE_AUTO_DEBUG_LOG != 0);
#else
// Evaluacion C++11 constexpr sobre FW_VERSION (evita #if con literales de cadena)
static constexpr char asciiLower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : c;
}

static constexpr bool startsWithCI(const char* s, const char* prefix) {
    return (*prefix == '\0') ? true
         : ((*s == '\0') ? false
         : ((asciiLower(*s) == asciiLower(*prefix)) && startsWithCI(s + 1, prefix + 1)));
}

static constexpr bool containsCI(const char* s, const char* needle) {
    return (*s == '\0') ? false
         : (startsWithCI(s, needle) || containsCI(s + 1, needle));
}

static constexpr bool kAutoLogEnabled =
    containsCI(FW_VERSION, "-dev") || containsCI(FW_VERSION, "-beta");
#endif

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

#if AUTO_DEBUG_LOG_COMPILED
static constexpr uint32_t kRtcMagic = 0x3E4A7D11UL;
static constexpr size_t kRtcBufSize = 3056U;               // 16 B hdr + 3056 B data = 3072 B (3 KB en RTC Slow RAM)
static constexpr size_t kSdBatchCap = 4096U;               // Buffer de lotes en PSRAM (fallback malloc 2048 B)
static constexpr size_t kSdBatchCapFallback = 2048U;
static constexpr size_t kSdFlushHighWater = 2048U;         // Vuelca temprano al juntar >= 2 KB
static constexpr uint32_t kSdFlushIntervalMs = 45000UL;
static constexpr uint32_t kSdFlushMinGapMs = 3000UL;
static constexpr uint32_t kAutoLogMaxFileBytes = 131072UL; // 128 KB por archivo
static constexpr size_t kAutoLogMaxFiles = 5U;             // Max 640 KB totales en /debug
static constexpr uint8_t kAutoLogMinBatPct = 15U;          // Pausa escrituras SD sin USB si bateria <= 15%
static constexpr uint8_t kMaxSdFailStreak = 3U;

struct RtcCrashLog {
    uint32_t magic;
    uint32_t writePos;
    uint32_t totalBytes;
    uint32_t crc32;
    char data[kRtcBufSize];
};

// Conservado entre reinicios PANIC / WDT / TASK_WDT / INT_WDT / BROWNOUT / SW
RTC_NOINIT_ATTR static RtcCrashLog s_rtcLog;

static bool s_rtcReady = false;
static char* s_prevCrashSnap = nullptr;
static size_t s_prevCrashLen = 0;
static bool s_prevCrashSaveRequested = false;

static SemaphoreHandle_t s_sdSpiMutex = nullptr;
static bool s_sdMounted = false;
static bool s_sdAutoActive = false;
static bool s_sdAutoDisabledByError = false;
static bool s_sdLowBatLogged = false;
static uint8_t s_sdFailStreak = 0;

static char* s_sdBatchBuf = nullptr;
static size_t s_sdBatchCap = 0;
static size_t s_sdBatchLen = 0;
static uint32_t s_sdDroppedLines = 0;
static char* s_sdFlushScratch = nullptr;
static uint32_t s_lastSdFlushMs = 0;

static char s_activeAutoPath[32] = "";
static uint32_t s_activeAutoSizeBytes = 0;

// Tabla CRC32 compacta por nibble (64 B en Flash)
static const uint32_t kCrc32Nibble[16] = {
    0x00000000UL, 0x1DB71064UL, 0x3B6E20C8UL, 0x26D930ACUL,
    0x76DC4190UL, 0x6B6B51F4UL, 0x4DB26158UL, 0x5005713CUL,
    0xEDB88320UL, 0xF00F9344UL, 0xD6D6A3E8UL, 0xCB61B38CUL,
    0x9B64C2B0UL, 0x86D3D2D4UL, 0xA00AE278UL, 0xBDBDF21CUL
};

static char catChar(DebugCat cat) {
    switch (cat) {
        case DebugCat::RF:  return 'R';
        case DebugCat::IS:  return 'I';
        case DebugCat::GPS: return 'G';
        default:            return 'S';
    }
}

static uint32_t crc32Update(uint32_t crc, const uint8_t* data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        uint8_t b = data[i];
        crc = (crc >> 4) ^ kCrc32Nibble[(crc ^ b) & 0x0FU];
        crc = (crc >> 4) ^ kCrc32Nibble[(crc ^ (b >> 4)) & 0x0FU];
    }
    return crc;
}

static uint32_t computeRtcCrc(const RtcCrashLog& r) {
    uint32_t crc = 0xFFFFFFFFUL;
    crc = crc32Update(crc, (const uint8_t*)&r.writePos, sizeof(r.writePos));
    crc = crc32Update(crc, (const uint8_t*)&r.totalBytes, sizeof(r.totalBytes));
    crc = crc32Update(crc, (const uint8_t*)r.data, kRtcBufSize);
    return crc ^ 0xFFFFFFFFUL;
}

static void rtcResetLocked() {
    s_rtcLog.magic = kRtcMagic;
    s_rtcLog.writePos = 0;
    s_rtcLog.totalBytes = 0;
    memset(s_rtcLog.data, 0, kRtcBufSize);
    s_rtcLog.crc32 = computeRtcCrc(s_rtcLog);
}

static void rtcAppendLocked(const char* line, size_t len) {
    if (!s_rtcReady || !line || len == 0) return;
    if (len > kRtcBufSize) {
        line += (len - kRtcBufSize);
        len = kRtcBufSize;
    }
    for (size_t i = 0; i < len; i++) {
        s_rtcLog.data[s_rtcLog.writePos] = line[i];
        s_rtcLog.writePos++;
        if (s_rtcLog.writePos >= kRtcBufSize) s_rtcLog.writePos = 0;
    }
    size_t nextTotal = (size_t)s_rtcLog.totalBytes + len;
    s_rtcLog.totalBytes = (nextTotal >= kRtcBufSize) ? (uint32_t)kRtcBufSize : (uint32_t)nextTotal;
    s_rtcLog.crc32 = computeRtcCrc(s_rtcLog);
}

static void* allocPrefPsram(size_t bytes) {
    void* p = ps_malloc(bytes);
    if (!p) p = malloc(bytes);
    return p;
}

static bool parseAutoLogIndex(const char* rawName, uint16_t& outIdx) {
    outIdx = 0;
    if (!rawName) return false;
    const char* slash = strrchr(rawName, '/');
    const char* base = slash ? (slash + 1) : rawName;
    if (strlen(base) != 13) return false; // "auto_0001.log"
    if (strncasecmp(base, "auto_", 5) != 0) return false;
    if (strcasecmp(base + 9, ".log") != 0) return false;
    uint32_t val = 0;
    for (int i = 5; i < 9; i++) {
        if (!isdigit((unsigned char)base[i])) return false;
        val = val * 10U + (uint32_t)(base[i] - '0');
    }
    if (val == 0 || val > 9999U) return false;
    outIdx = (uint16_t)val;
    return true;
}

static void sortIndicesAsc(uint16_t* arr, size_t n) {
    for (size_t i = 1; i < n; i++) {
        uint16_t key = arr[i];
        size_t j = i;
        while (j > 0 && arr[j - 1] > key) {
            arr[j] = arr[j - 1];
            j--;
        }
        arr[j] = key;
    }
}

// Requiere tener tomado s_sdSpiMutex
static size_t listAutoLogIndicesLocked(uint16_t* outArr, size_t maxOut, uint16_t& outMaxIdx) {
    size_t count = 0;
    outMaxIdx = 0;

    if (!SD.exists("/debug")) return 0;
    File dir = SD.open("/debug");
    if (!dir || !dir.isDirectory()) {
        if (dir) dir.close();
        return 0;
    }

    File entry = dir.openNextFile();
    while (entry) {
        if (!entry.isDirectory()) {
            uint16_t idx = 0;
            if (parseAutoLogIndex(entry.name(), idx)) {
                if (idx > outMaxIdx) outMaxIdx = idx;
                if (count < maxOut) {
                    outArr[count++] = idx;
                } else {
                    size_t maxPos = 0;
                    for (size_t k = 1; k < maxOut; k++) {
                        if (outArr[k] > outArr[maxPos]) maxPos = k;
                    }
                    if (idx < outArr[maxPos]) outArr[maxPos] = idx;
                }
            }
        }
        entry.close();
        entry = dir.openNextFile();
    }
    dir.close();

    sortIndicesAsc(outArr, count);
    return count;
}

// Requiere tener tomado s_sdSpiMutex
static void pruneAutoLogsLocked(size_t keepCount) {
    uint16_t indices[32];
    uint16_t dummyMax = 0;
    size_t count = listAutoLogIndicesLocked(indices, 32, dummyMax);
    if (count <= keepCount) return;

    size_t toDelete = count - keepCount;
    for (size_t i = 0; i < toDelete; i++) {
        char path[32];
        snprintf(path, sizeof(path), "/debug/auto_%04u.log", (unsigned)indices[i]);
        if (SD.exists(path)) {
            SD.remove(path);
        }
    }
}

// Requiere tener tomado s_sdSpiMutex
static bool openNewAutoLogLocked(const char* hdrReason, const char* rstLabel,
                                 uint32_t freeIntKb, uint32_t freePsKb) {
    if (!SD.exists("/debug")) {
        if (!SD.mkdir("/debug")) return false;
    }

    uint16_t indices[32];
    uint16_t maxIdx = 0;
    listAutoLogIndicesLocked(indices, 32, maxIdx);

    if (kAutoLogMaxFiles > 1) {
        pruneAutoLogsLocked(kAutoLogMaxFiles - 1);
    }

    uint16_t nextIdx = (uint16_t)((maxIdx >= 9999U) ? 1U : (maxIdx + 1U));
    char path[32];
    snprintf(path, sizeof(path), "/debug/auto_%04u.log", (unsigned)nextIdx);
    if (SD.exists(path)) SD.remove(path);

    File f = SD.open(path, FILE_WRITE);
    if (!f) return false;

    char hdr[192];
    int n = snprintf(hdr, sizeof(hdr),
                     "# CA3EAP T-Deck AutoLog (%s)\n"
                     "# FW=v%s RST=%s RAMi=%luK PS=%luK\n\n",
                     hdrReason ? hdrReason : "boot",
                     FW_VERSION,
                     rstLabel ? rstLabel : "?",
                     (unsigned long)freeIntKb,
                     (unsigned long)freePsKb);
    bool ok = false;
    if (n > 0) {
        size_t len = min((size_t)n, sizeof(hdr) - 1);
        ok = (f.write((const uint8_t*)hdr, len) == len);
        s_activeAutoSizeBytes = ok ? (uint32_t)len : 0;
    }
    f.flush();
    f.close();

    if (ok) {
        strncpy(s_activeAutoPath, path, sizeof(s_activeAutoPath) - 1);
        s_activeAutoPath[sizeof(s_activeAutoPath) - 1] = '\0';
    } else {
        if (SD.exists(path)) SD.remove(path);
        s_activeAutoPath[0] = '\0';
        s_activeAutoSizeBytes = 0;
    }
    return ok;
}

// Requiere tener tomado s_sdSpiMutex
static bool writeCrashFileAtomicLocked(const char* dstPath, const char* rstLabel,
                                       const char* body, size_t bodyLen) {
    if (!dstPath || !body || bodyLen == 0) return false;
    if (!SD.exists("/debug")) {
        if (!SD.mkdir("/debug")) return false;
    }

    char tmpPath[40];
    snprintf(tmpPath, sizeof(tmpPath), "%s.tmp", dstPath);
    if (SD.exists(tmpPath)) SD.remove(tmpPath);

    File f = SD.open(tmpPath, FILE_WRITE);
    if (!f) return false;

    char hdr[192];
    int n = snprintf(hdr, sizeof(hdr),
                     "# CA3EAP T-Deck RTC Snapshot (sesion previa)\n"
                     "# FW=v%s NextBootRST=%s Bytes=%u\n\n",
                     FW_VERSION,
                     rstLabel ? rstLabel : "?",
                     (unsigned)bodyLen);
    bool ok = true;
    if (n > 0) {
        size_t hLen = min((size_t)n, sizeof(hdr) - 1);
        ok = (f.write((const uint8_t*)hdr, hLen) == hLen);
    }
    if (ok) {
        ok = (f.write((const uint8_t*)body, bodyLen) == bodyLen);
    }
    f.flush();
    f.close();

    if (ok) {
        if (SD.exists(dstPath)) SD.remove(dstPath);
        ok = SD.rename(tmpPath, dstPath);
    }
    if (!ok && SD.exists(tmpPath)) {
        SD.remove(tmpPath);
    }
    return ok;
}
#endif // AUTO_DEBUG_LOG_COMPILED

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

bool DebugLog::isAutoLogEnabled() {
    return kAutoLogEnabled;
}

bool DebugLog::isAutoLogActive() {
#if AUTO_DEBUG_LOG_COMPILED
    return kAutoLogEnabled && s_sdAutoActive && !s_sdAutoDisabledByError;
#else
    return false;
#endif
}

void DebugLog::beginSession(bool savePrevRtc, const char* rstLabel) {
#if AUTO_DEBUG_LOG_COMPILED
    (void)rstLabel;
    if (!kAutoLogEnabled) return;

    s_prevCrashSaveRequested = savePrevRtc;

    // 1. Verifica e inspecciona el buffer RTC previo ANTES de registrar el nuevo arranque
    char* captured = nullptr;
    size_t capturedLen = 0;

    bool rtcValid = (s_rtcLog.magic == kRtcMagic) &&
                    (s_rtcLog.writePos < kRtcBufSize) &&
                    (s_rtcLog.totalBytes > 0) &&
                    (s_rtcLog.totalBytes <= kRtcBufSize) &&
                    (s_rtcLog.crc32 == computeRtcCrc(s_rtcLog));

    if (rtcValid && savePrevRtc) {
        size_t total = (size_t)s_rtcLog.totalBytes;
        captured = (char*)allocPrefPsram(total + 1);
        if (captured) {
            if (total < kRtcBufSize) {
                memcpy(captured, s_rtcLog.data, total);
                capturedLen = total;
            } else {
                // Buffer envuelto: lee en orden cronologico (writePos -> fin -> 0..writePos-1)
                size_t pos = (size_t)s_rtcLog.writePos;
                size_t firstPart = kRtcBufSize - pos;
                memcpy(captured, s_rtcLog.data + pos, firstPart);
                if (pos > 0) {
                    memcpy(captured + firstPart, s_rtcLog.data, pos);
                }
                capturedLen = kRtcBufSize;
                // Descarta la primera linea truncada si existe un salto de linea inicial
                const char* nl = (const char*)memchr(captured, '\n', capturedLen);
                if (nl && (size_t)(nl - captured + 1) < capturedLen) {
                    size_t skip = (size_t)(nl - captured + 1);
                    memmove(captured, captured + skip, capturedLen - skip);
                    capturedLen -= skip;
                }
            }
            captured[capturedLen] = '\0';
        }
    }

    // 2. Prepara buffer de lotes SD en PSRAM (o fallback malloc)
    if (!s_sdBatchBuf) {
        s_sdBatchBuf = (char*)ps_malloc(kSdBatchCap);
        if (s_sdBatchBuf) {
            s_sdBatchCap = kSdBatchCap;
        } else {
            s_sdBatchBuf = (char*)malloc(kSdBatchCapFallback);
            s_sdBatchCap = s_sdBatchBuf ? kSdBatchCapFallback : 0;
        }
    }

    portENTER_CRITICAL(&s_mux);
    s_prevCrashSnap = captured;
    s_prevCrashLen = capturedLen;
    s_sdBatchLen = 0;
    s_sdDroppedLines = 0;
    rtcResetLocked();
    s_rtcReady = true;
    portEXIT_CRITICAL(&s_mux);
#else
    (void)savePrevRtc;
    (void)rstLabel;
#endif
}

void DebugLog::initSdAutoLog(SemaphoreHandle_t spiMutex, bool sdMounted,
                             bool isAbnormalReset, const char* rstLabel,
                             uint32_t freeIntKb, uint32_t freePsKb) {
#if AUTO_DEBUG_LOG_COMPILED
    if (!kAutoLogEnabled) return;

    s_sdSpiMutex = spiMutex;
    s_sdMounted = sdMounted;
    s_sdAutoActive = false;
    s_sdAutoDisabledByError = false;
    s_sdFailStreak = 0;
    s_sdLowBatLogged = false;
    s_lastSdFlushMs = millis();

    char* crashBody = nullptr;
    size_t crashLen = 0;
    bool prevSaveReq = false;
    portENTER_CRITICAL(&s_mux);
    crashBody = s_prevCrashSnap;
    crashLen = s_prevCrashLen;
    prevSaveReq = s_prevCrashSaveRequested;
    s_prevCrashSnap = nullptr;
    s_prevCrashLen = 0;
    portEXIT_CRITICAL(&s_mux);

    if (!sdMounted || !spiMutex) {
        if (crashBody) free(crashBody);
        return;
    }

    if (!s_sdFlushScratch && s_sdBatchCap > 0) {
        s_sdFlushScratch = (char*)allocPrefPsram(s_sdBatchCap);
    }
    if (!s_sdBatchBuf || !s_sdFlushScratch) {
        if (crashBody) free(crashBody);
        return;
    }

    bool savedCrash = false;
    bool savedSwPrev = false;
    bool fileReady = false;
    char activeName[32] = "";

    if (xSemaphoreTake(spiMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        if (!SD.exists("/debug")) {
            SD.mkdir("/debug");
        }

        // 1. Volcar snapshot RTC previo sin pisar crash_last.txt en un reset manual SW
        if (crashBody && crashLen > 0 && prevSaveReq) {
            if (isAbnormalReset) {
                savedCrash = writeCrashFileAtomicLocked("/debug/crash_last.txt", rstLabel, crashBody, crashLen);
            } else {
                savedSwPrev = writeCrashFileAtomicLocked("/debug/prev_rst.txt", rstLabel, crashBody, crashLen);
            }
        }

        // 2. Abrir o continuar /debug/auto_XXXX.log (reinicio anomalo siempre abre archivo nuevo)
        uint16_t indices[32];
        uint16_t maxIdx = 0;
        size_t count = listAutoLogIndicesLocked(indices, 32, maxIdx);

        if (!isAbnormalReset && count > 0) {
            uint16_t latestIdx = indices[count - 1];
            char latestPath[32];
            snprintf(latestPath, sizeof(latestPath), "/debug/auto_%04u.log", (unsigned)latestIdx);
            File f = SD.open(latestPath, FILE_APPEND);
            if (f) {
                uint32_t sz = (uint32_t)f.size();
                if (sz < kAutoLogMaxFileBytes) {
                    char banner[160];
                    int n = snprintf(banner, sizeof(banner),
                                     "\n# === BOOT FW=v%s RST=%s RAMi=%luK PS=%luK ===\n",
                                     FW_VERSION,
                                     rstLabel ? rstLabel : "?",
                                     (unsigned long)freeIntKb,
                                     (unsigned long)freePsKb);
                    if (n > 0) {
                        size_t bLen = min((size_t)n, sizeof(banner) - 1);
                        if (f.write((const uint8_t*)banner, bLen) == bLen) {
                            sz += (uint32_t)bLen;
                            strncpy(s_activeAutoPath, latestPath, sizeof(s_activeAutoPath) - 1);
                            s_activeAutoPath[sizeof(s_activeAutoPath) - 1] = '\0';
                            s_activeAutoSizeBytes = sz;
                            fileReady = true;
                        }
                    }
                }
                f.flush();
                f.close();
            }
        }

        if (!fileReady) {
            const char* reason = isAbnormalReset ? "crash-boot" : "boot";
            fileReady = openNewAutoLogLocked(reason, rstLabel, freeIntKb, freePsKb);
        }

        if (fileReady) {
            pruneAutoLogsLocked(kAutoLogMaxFiles);
            strncpy(activeName, s_activeAutoPath, sizeof(activeName) - 1);
            activeName[sizeof(activeName) - 1] = '\0';
        }
        xSemaphoreGive(spiMutex);
    }

    if (crashBody) free(crashBody);

    s_sdAutoActive = fileReady;
    if (savedCrash) {
        log(DebugCat::SYS, true, "Crash RTC -> /debug/crash_last.txt");
    } else if (savedSwPrev) {
        log(DebugCat::SYS, false, "Sesion SW -> /debug/prev_rst.txt");
    }
    if (fileReady) {
        const char* base = strrchr(activeName, '/');
        logf(DebugCat::SYS, false, "AutoLog SD ON: %s", base ? (base + 1) : activeName);
    } else {
        log(DebugCat::SYS, true, "AutoLog SD init ERR");
    }
#else
    (void)spiMutex; (void)sdMounted; (void)isAbnormalReset;
    (void)rstLabel; (void)freeIntKb; (void)freePsKb;
#endif
}

void DebugLog::flushAutoLogToSd(uint8_t batteryPct, bool externalPower) {
#if AUTO_DEBUG_LOG_COMPILED
    if (!kAutoLogEnabled || !s_sdAutoActive || s_sdAutoDisabledByError) return;
    if (!s_sdMounted || !s_sdSpiMutex || !s_sdBatchBuf || !s_sdFlushScratch) return;

    uint32_t now = millis();
    size_t pending = 0;
    uint32_t dropped = 0;
    portENTER_CRITICAL(&s_mux);
    pending = s_sdBatchLen;
    dropped = s_sdDroppedLines;
    portEXIT_CRITICAL(&s_mux);

    if (pending == 0 && dropped == 0) return;

    uint32_t elapsed = now - s_lastSdFlushMs;
    bool duePeriodic = (elapsed >= kSdFlushIntervalMs);
    bool dueHighWater = (pending >= kSdFlushHighWater) && (elapsed >= kSdFlushMinGapMs);
    if (!duePeriodic && !dueHighWater) return;

    // Evita escrituras SD en bateria critica sin cargador (evita agravar BROWNOUT)
    if (!externalPower && batteryPct > 0 && batteryPct <= kAutoLogMinBatPct) {
        if (!s_sdLowBatLogged) {
            s_sdLowBatLogged = true;
            log(DebugCat::SYS, true, "AutoLog SD pausa (bat baja)");
        }
        return;
    }
    s_sdLowBatLogged = false;

    // Peek sin vaciar s_sdBatchBuf (si _spiMutex esta ocupado, no se pierde nada)
    size_t snapLen = 0;
    uint32_t snapDropped = 0;
    portENTER_CRITICAL(&s_mux);
    snapLen = s_sdBatchLen;
    snapDropped = s_sdDroppedLines;
    if (snapLen > 0) {
        memcpy(s_sdFlushScratch, s_sdBatchBuf, snapLen);
    }
    portEXIT_CRITICAL(&s_mux);

    if (snapLen == 0 && snapDropped == 0) return;

    if (xSemaphoreTake(s_sdSpiMutex, pdMS_TO_TICKS(100)) != pdTRUE) {
        return;
    }

    char dropHdr[64];
    size_t dropHdrLen = 0;
    if (snapDropped > 0) {
        int n = snprintf(dropHdr, sizeof(dropHdr), "# [WARN] dropped=%lu lines\n",
                         (unsigned long)snapDropped);
        if (n > 0) dropHdrLen = min((size_t)n, sizeof(dropHdr) - 1);
    }

    size_t totalWrite = dropHdrLen + snapLen;
    bool writeOk = false;

    if (s_activeAutoPath[0] == '\0' ||
        (s_activeAutoSizeBytes > 0 &&
         (s_activeAutoSizeBytes + (uint32_t)totalWrite) > kAutoLogMaxFileBytes)) {
        uint32_t freeIntKb = (uint32_t)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024U);
        uint32_t freePsKb = (uint32_t)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024U);
        openNewAutoLogLocked("rotate", "RUN", freeIntKb, freePsKb);
    }

    if (s_activeAutoPath[0] != '\0') {
        File f = SD.open(s_activeAutoPath, FILE_APPEND);
        if (f) {
            bool ok = true;
            if (dropHdrLen > 0) {
                ok = (f.write((const uint8_t*)dropHdr, dropHdrLen) == dropHdrLen);
            }
            if (ok && snapLen > 0) {
                ok = (f.write((const uint8_t*)s_sdFlushScratch, snapLen) == snapLen);
            }
            f.flush();
            if (ok) {
                s_activeAutoSizeBytes = (uint32_t)f.size();
                writeOk = true;
            }
            f.close();
        }
    }

    xSemaphoreGive(s_sdSpiMutex);

    if (writeOk) {
        portENTER_CRITICAL(&s_mux);
        if (snapLen > 0 && s_sdBatchLen >= snapLen) {
            size_t rem = s_sdBatchLen - snapLen;
            if (rem > 0) {
                memmove(s_sdBatchBuf, s_sdBatchBuf + snapLen, rem);
            }
            s_sdBatchLen = rem;
        }
        if (s_sdDroppedLines >= snapDropped) {
            s_sdDroppedLines -= snapDropped;
        } else {
            s_sdDroppedLines = 0;
        }
        portEXIT_CRITICAL(&s_mux);
        s_sdFailStreak = 0;
        s_lastSdFlushMs = now;
    } else {
        s_lastSdFlushMs = now;
        if (++s_sdFailStreak >= kMaxSdFailStreak) {
            s_sdAutoDisabledByError = true;
            log(DebugCat::SYS, true, "AutoLog SD OFF (err x3)");
        }
    }
#else
    (void)batteryPct;
    (void)externalPower;
#endif
}

void DebugLog::log(DebugCat cat, bool isError, const char* msg) {
    if (!msg) return;

    DebugEntry e{};
    e.ms = millis();
    e.cat = cat;
    e.isError = isError;
    sanitizePacket(msg, e.text, sizeof(e.text));

#if AUTO_DEBUG_LOG_COMPILED
    char lineBuf[160];
    size_t lineLen = 0;
    if (kAutoLogEnabled) {
        int n = snprintf(lineBuf, sizeof(lineBuf), "[%lu][%c]%s %s\n",
                         (unsigned long)(e.ms / 1000UL),
                         catChar(cat),
                         isError ? "[ERR]" : "",
                         e.text);
        if (n > 0) lineLen = min((size_t)n, sizeof(lineBuf) - 1);
    }
#endif

    bool doSerial = false;
    portENTER_CRITICAL(&s_mux);
    s_entries[s_head] = e;
    s_head = (s_head + 1) % kMaxEntries;
    if (s_count < kMaxEntries) s_count++;
    s_version++;
    doSerial = s_stats.mirrorToSerial;

#if AUTO_DEBUG_LOG_COMPILED
    if (kAutoLogEnabled && lineLen > 0) {
        rtcAppendLocked(lineBuf, lineLen);
        if (s_sdBatchBuf && s_sdBatchCap > 0 && !s_sdAutoDisabledByError) {
            if (lineLen <= (s_sdBatchCap - s_sdBatchLen)) {
                memcpy(s_sdBatchBuf + s_sdBatchLen, lineBuf, lineLen);
                s_sdBatchLen += lineLen;
            } else {
                s_sdDroppedLines++;
            }
        }
    }
#endif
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
