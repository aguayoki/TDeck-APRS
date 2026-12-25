#pragma once
#include "types.h"
#include "core/MessageStore.h"
#include "core/ConfigManager.h"
#include <SPI.h>
#include <RadioLib.h>
#include <freertos/semphr.h>

class TransportManager {
public:
    bool begin(SemaphoreHandle_t spiMutex, SPIClass* spi,
               MessageStore* store, SystemState* state, ConfigManager* config);
    void loopRadio();
    void loopNetwork();
    void checkBeaconSchedule();

    void applyRadioConfig();
    void setLoraPower(bool enable);
    void setWifiPower(bool enable);

    bool sendPositionBeacon(bool isSos = false, const char* customComment = nullptr);
    bool sendAprsMessagePacket(const char* addressee, const char* text, uint8_t seqNum);
    bool isPeerUsingRfBackoff(const char* addressee) const;
    void setBatteryTelemetry(uint16_t mv);

private:
    SemaphoreHandle_t _spiMutex = nullptr;
    MessageStore* _store = nullptr;
    SystemState* _state = nullptr;
    ConfigManager* _config = nullptr;
    SX1262* _radio = nullptr;

    uint32_t _lastBeaconMs = 0;
    uint32_t _lastBeaconAttemptMs = 0;
    uint32_t _lastBeaconWaitLogMs = 0;
    bool _beaconWaitActive = false;
    bool _beaconTrackInit = false;
    TransportMode _lastScheduledTransport = TransportMode::LORA_ONLY;
    bool _lastScheduledIsConn = false;
    bool _lastScheduledLoraEn = false;
    uint32_t _rfBeaconTxCount = 0;
    uint16_t _batteryMv = 0;
    double _lastBeaconLat = 0.0;
    double _lastBeaconLon = 0.0;
    float _lastBeaconHeading = 0.0f;

    uint32_t _lastWifiAttemptMs = 0;
    uint32_t _lastAprsIsAttemptMs = 0;
    uint32_t _lastAprsIsPingMs = 0;

    bool transmitLoraAx25(const String& aprsPayload, bool bypassCad = false);
    void flushDuePendingRfAcks();
    void processIncomingAprsLine(const String& rawLine, bool fromInternet, int16_t rssi, float snr);
    void parseWeatherFields(const char* infoStr, WeatherData& wx);
    String formatAprsLat(double lat);
    String formatAprsLon(double lon);
};