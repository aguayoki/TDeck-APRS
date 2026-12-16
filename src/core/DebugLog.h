#pragma once
#include <Arduino.h>
#include <stddef.h>
#include <stdint.h>

enum class DebugCat : uint8_t {
    SYS = 0,
    RF  = 1,
    IS  = 2,
    GPS = 3
};

enum class DebugFilter : uint8_t {
    ALL = 0,
    RF  = 1,
    IS  = 2,
    GPS = 3,
    ERR = 4
};

struct DebugEntry {
    uint32_t ms;
    DebugCat cat;
    bool isError;
    char text[120];
};

struct DebugStats {
    int16_t loraInitCode;
    int16_t rxBoostCode;
    uint32_t rfRxOk;
    uint32_t rfRxErr;
    uint32_t rfTxOk;
    uint32_t rfTxErr;
    uint32_t isTxOk;
    uint32_t isRxOk;
    float lastRssi;
    float lastSnr;
    int16_t lastErrCode;
    bool hasLastRx;
    uint32_t lastRxMs;
    bool mirrorToSerial;
};

class DebugLog {
public:
    static constexpr size_t kMaxEntries = 48;

    static void log(DebugCat cat, bool isError, const char* msg);
    static void logf(DebugCat cat, bool isError, const char* fmt, ...) __attribute__((format(printf, 3, 4)));

    static void setLoraInitStatus(int16_t initCode, int16_t boostCode);
    static void recordRfRx(float rssi, float snr, const char* rawPacket);
    static void recordRfError(int16_t errCode, const char* detail);
    static void recordRfTx(bool ok, int16_t errCode, const char* rawPacket);
    static void recordIsTx(bool ok, const char* rawPacket);
    static void recordIsRx(const char* rawPacket);
    static void setMirrorToSerial(bool enabled);

    static void clear();
    static size_t getFilteredCount(DebugFilter filter);
    static bool getFilteredEntry(DebugFilter filter, size_t idxFromOldest, DebugEntry& out);
    static DebugStats getStats();
    static uint32_t getVersion();
};