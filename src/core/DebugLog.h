#pragma once
#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <stddef.h>
#include <stdint.h>

// Control por preprocesador opcional desde platformio.ini / scripts/set_version.py:
//   -DENABLE_AUTO_DEBUG_LOG=1  -> fuerza volcado automatico SD + buffer RTC_NOINIT_ATTR
//   -DENABLE_AUTO_DEBUG_LOG=0  -> excluye por completo el codigo y buffers (0 B extra)
// Si no se define, se activa en tiempo de compilacion SOLO cuando FW_VERSION
// contiene "-dev" o "-beta".
#if !defined(ENABLE_AUTO_DEBUG_LOG) || (ENABLE_AUTO_DEBUG_LOG != 0)
  #define AUTO_DEBUG_LOG_COMPILED 1
#else
  #define AUTO_DEBUG_LOG_COMPILED 0
#endif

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

    // Auto-log por lotes en MicroSD + ring-buffer RTC_NOINIT_ATTR (solo builds -dev / -beta)
    static bool isAutoLogEnabled();
    static bool isAutoLogActive();
    static void beginSession(bool savePrevRtc, const char* rstLabel);
    static void initSdAutoLog(SemaphoreHandle_t spiMutex, bool sdMounted,
                              bool isAbnormalReset, const char* rstLabel,
                              uint32_t freeIntKb, uint32_t freePsKb);
    static void flushAutoLogToSd(uint8_t batteryPct, bool externalPower);
};
