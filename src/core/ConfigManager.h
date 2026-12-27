#pragma once
#include "types.h"
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

class ConfigManager {
public:
    static constexpr uint8_t kLoRaFreqCount   = 4;
    static constexpr uint8_t kLoRaPowerCount  = 4;
    static constexpr uint8_t kAprsPathCount   = 2;
    static constexpr uint8_t kAprsServerCount = 4;
    static constexpr uint8_t kBeaconEveryNMax = 3;

    void load(SystemState& state);
    void save(const SystemState& state);
    void bindSd(SemaphoreHandle_t spiMutex, bool sdMounted);
    bool syncWithSd(SystemState& state, bool forceImportFromSd = false);
    bool exportToSd(const SystemState& state);

    void applyOperatingMode(SystemState& state);
    uint16_t computeAprsPasscode(const char* callsign);
    bool isUnconfiguredCallsign(const SystemState& state);

    // Tablas estrictas de radio UHF y red APRS
    float getLoRaFreqMhz(uint8_t idx);
    const char* getLoRaFreqLabel(uint8_t idx);
    int8_t getLoRaPowerDbm(uint8_t idx);
    const char* getLoRaPowerLabel(uint8_t idx);
    const char* getAprsPath(uint8_t idx);
    const char* getAprsPathLabel(uint8_t idx);
    const char* getAprsIsServer(uint8_t idx);
    static uint8_t getMaxCommentLen(uint8_t beaconFieldsMask);

    // Conversión bidireccional Coordenadas <-> Maidenhead (6 caracteres)
    void latLonToMaidenhead(double lat, double lon, char* out7);
    bool maidenheadToLatLon(const char* grid, double& outLat, double& outLon);

private:
    SemaphoreHandle_t _spiMutex = nullptr;
    bool _sdMounted = false;

    bool parseJsonString(const String& json, const char* key, char* out, size_t maxLen);
    bool parseJsonDouble(const String& json, const char* key, double& out);
    bool parseJsonInt(const String& json, const char* key, int& out);
    bool parseJsonBool(const String& json, const char* key, bool& out);
    void writeJsonEscaped(Print& out, const char* str);
};