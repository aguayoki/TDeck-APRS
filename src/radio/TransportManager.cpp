#include "TransportManager.h"
#include "pin_config.h"
#include "defaults.h"
#include "core/DebugLog.h"
#include <WiFi.h>
#include <WiFiClient.h>
#include <freertos/portmacro.h>
#include <ctime>
#include <cmath>

static WiFiClient aprsClient;
static volatile bool loraRxFlag = false;

struct RfHeardPeer {
    char callsign[12];
    uint32_t lastSeenMs;
};

static constexpr size_t kRfHeardMax = 24;
static constexpr uint32_t kRfHeardWindowMs = 3600000UL; // 60 min
static portMUX_TYPE s_rfHeardMux = portMUX_INITIALIZER_UNLOCKED;
static RfHeardPeer s_rfHeard[kRfHeardMax] = {};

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

static void markHeardOnRf(const char* call) {
    char upper[12];
    copyUpperCall(call, upper, sizeof(upper));
    if (upper[0] == '\0') return;

    uint32_t now = millis();
    portENTER_CRITICAL(&s_rfHeardMux);
    int freeIdx = -1;
    int oldestIdx = 0;
    uint32_t oldestAge = 0;

    for (size_t k = 0; k < kRfHeardMax; k++) {
        if (strcmp(s_rfHeard[k].callsign, upper) == 0) {
            s_rfHeard[k].lastSeenMs = now;
            portEXIT_CRITICAL(&s_rfHeardMux);
            return;
        }
        if (s_rfHeard[k].callsign[0] == '\0' && freeIdx < 0) {
            freeIdx = (int)k;
        } else if (s_rfHeard[k].callsign[0] != '\0') {
            uint32_t age = now - s_rfHeard[k].lastSeenMs;
            if (age >= oldestAge) {
                oldestAge = age;
                oldestIdx = (int)k;
            }
        }
    }

    int slot = (freeIdx >= 0) ? freeIdx : oldestIdx;
    strncpy(s_rfHeard[slot].callsign, upper, sizeof(s_rfHeard[slot].callsign) - 1);
    s_rfHeard[slot].callsign[sizeof(s_rfHeard[slot].callsign) - 1] = '\0';
    s_rfHeard[slot].lastSeenMs = now;
    portEXIT_CRITICAL(&s_rfHeardMux);
}

static bool wasRecentlyHeardOnRf(const char* call) {
    char upper[12];
    copyUpperCall(call, upper, sizeof(upper));
    if (upper[0] == '\0') return false;

    uint32_t now = millis();
    bool found = false;
    portENTER_CRITICAL(&s_rfHeardMux);
    for (size_t k = 0; k < kRfHeardMax; k++) {
        if (strcmp(s_rfHeard[k].callsign, upper) == 0) {
            found = ((now - s_rfHeard[k].lastSeenMs) <= kRfHeardWindowMs);
            break;
        }
    }
    portEXIT_CRITICAL(&s_rfHeardMux);
    return found;
}

static const char* resolveRfPath(ConfigManager* config, const SystemState* state, bool isSos) {
    if (isSos) return DEFAULT_APRS_SOS_PATH;
    if (config && state) {
        const char* p = config->getAprsPath(state->aprsPathIdx);
        if (p && p[0] != '\0') return p;
    }
    return DEFAULT_APRS_PATH;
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
            loraRxFlag = false;
            if (_state->loraEnabled) {
                _radio->startReceive();
            } else {
                _radio->sleep();
            }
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
        loraRxFlag = false;
        if (_state->loraEnabled) {
            _radio->startReceive();
        } else {
            _radio->sleep();
        }
        xSemaphoreGive(_spiMutex);
    }

    DebugLog::logf(DebugCat::RF, (boostRc != RADIOLIB_ERR_NONE),
                   "ReCfg %.3fMHz %ddBm B:%d", freqMhz, (int)pwrDbm, boostRc);
}

void TransportManager::setLoraPower(bool enable) {
    _state->loraEnabled = enable;
    if (!_radio || !_spiMutex) return;
    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(300)) == pdTRUE) {
        if (enable) {
            _radio->standby();
            _radio->setRxBoostedGainMode(true);
            loraRxFlag = false;
            _radio->startReceive();
        } else {
            _radio->sleep();
        }
        xSemaphoreGive(_spiMutex);
    }
    DebugLog::logf(DebugCat::RF, false, "LoRa %s", enable ? "RX ON" : "SLEEP");
}

void TransportManager::setWifiPower(bool enable) {
    _state->wifiEnabled = enable;
    if (!enable) {
        if (aprsClient.connected()) aprsClient.stop();
        _state->aprsIsConnected = false;
        _state->wifiConnected = false;
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
        DebugLog::log(DebugCat::IS, false, "WiFi apagado");
    } else {
        WiFi.mode(WIFI_STA);
        configTime(0, 0, NTP_SERVER_1, NTP_SERVER_2);
        _lastWifiAttemptMs = 0;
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

bool TransportManager::transmitLoraAx25(const String& aprsPayload) {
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
    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(1500)) == pdTRUE) {
        rc = (int16_t)_radio->transmit(buf, len + 3);
        loraRxFlag = false;
        _radio->startReceive();
        xSemaphoreGive(_spiMutex);
        if (rc == RADIOLIB_ERR_NONE) {
            _state->loraTxCount++;
            sent = true;
        }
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

    int altFeet = (int)round(_state->altitudeM * 3.28084f);
    char info[120];
    snprintf(info, sizeof(info), "!%s/%s%c/A=%06d %s",
             latStr.c_str(), lonStr.c_str(), sym, constrain(altFeet, -999, 999999), cmtBuf);

    bool isUp = (_state->aprsIsConnected && aprsClient.connected());
    bool sendIs = (_state->transportMode != TransportMode::LORA_ONLY) && isUp;
    // En AUTO_HYBRID las balizas normales salen solo por IS si hay conexion; RF entra como respaldo o en SOS
    bool sendRf = (_state->transportMode == TransportMode::LORA_ONLY) ||
                  (_state->transportMode == TransportMode::AUTO_HYBRID && (isSos || !isUp));

    bool okRf = false;
    bool okIs = false;

    if (sendRf) {
        const char* path = resolveRfPath(_config, _state, isSos);
        String packet = String(_state->activeCallsign) + ">" + String(APRS_TOCALL) +
                        "," + String(path) + ":" + String(info);
        okRf = transmitLoraAx25(packet);
    }
    if (sendIs) {
        String isPkt = String(_state->activeCallsign) + ">" + String(APRS_TOCALL) + ",TCPIP*:" + String(info);
        okIs = (aprsClient.println(isPkt) > 0);
        DebugLog::recordIsTx(okIs, isPkt.c_str());
    }

    if (okRf || okIs) {
        _lastBeaconMs = millis();
        _lastBeaconLat = _state->lat;
        _lastBeaconLon = _state->lon;
        _lastBeaconHeading = _state->lastValidHeading;
    } else {
        DebugLog::logf(DebugCat::SYS, true, "Baliza fallida (modo=%d L=%d IS=%d)",
                       (int)_state->transportMode,
                       (int)_state->loraEnabled,
                       (int)_state->aprsIsConnected);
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

    bool isUp = (_state->aprsIsConnected && aprsClient.connected());
    bool peerOnRf = wasRecentlyHeardOnRf(addressee);

    bool sendIs = (_state->transportMode != TransportMode::LORA_ONLY) && isUp;
    // En AUTO_HYBRID: bots/estaciones de internet salen solo por IS; vecinos vistos por RF (o sin IS) salen por RF
    bool sendRf = (_state->transportMode == TransportMode::LORA_ONLY) ||
                  (_state->transportMode == TransportMode::AUTO_HYBRID && (!isUp || peerOnRf));

    bool okRf = false;
    bool okIs = false;

    if (sendRf) {
        const char* path = resolveRfPath(_config, _state, false);
        String rfPkt = String(_state->activeCallsign) + ">" + String(APRS_TOCALL) +
                       "," + String(path) + ":" + String(payload);
        okRf = transmitLoraAx25(rfPkt);
    }
    if (sendIs) {
        String isPkt = String(_state->activeCallsign) + ">" + String(APRS_TOCALL) + ",TCPIP*:" + String(payload);
        okIs = (aprsClient.println(isPkt) > 0);
        DebugLog::recordIsTx(okIs, isPkt.c_str());
    }
    return (okRf || okIs);
}

void TransportManager::checkBeaconSchedule() {
    if (!_state->hasValidPosition) return;
    if (_config && _config->isUnconfiguredCallsign(*_state)) return;

    uint32_t now = millis();
    if (_lastBeaconMs == 0 && now < 8000UL) return;

    if (_state->sosActive) {
        if (now - _lastBeaconMs >= 60000UL) {
            sendPositionBeacon(true, nullptr);
        }
        return;
    }

    if (!_state->smartBeaconing || _state->operatingMode == OperatingMode::FIXED) {
        uint32_t interval = (_state->operatingMode == OperatingMode::FIXED) ? 600000UL : BEACON_INTERVAL_MS;
        if (_lastBeaconMs == 0 || (now - _lastBeaconMs >= interval)) {
            sendPositionBeacon(false, nullptr);
        }
        return;
    }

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

    if (_lastBeaconMs == 0 || (now - _lastBeaconMs >= intervalMs) || turnTrigger) {
        sendPositionBeacon(false, nullptr);
    }
}

void TransportManager::loopRadio() {
    if (_state->radioConfigDirty) {
        _state->radioConfigDirty = false;
        applyRadioConfig();
    }

    if (!_radio || !_state->loraEnabled || !loraRxFlag) return;

    uint8_t rxBuf[256];
    size_t rxLen = 0;
    int16_t rssi = 0;
    float rssiF = 0.0f;
    float snr = 0.0f;
    int16_t rxRc = RADIOLIB_ERR_NONE;
    bool gotErr = false;

    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(150)) == pdTRUE) {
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
    if (!_state->wifiEnabled) return;

    static bool prevWifiConn = false;
    static bool prevIsConn = false;

    uint32_t now = millis();
    if (WiFi.status() != WL_CONNECTED) {
        if (prevWifiConn) {
            prevWifiConn = false;
            DebugLog::log(DebugCat::IS, true, "WiFi desconectado");
        }
        _state->wifiConnected = false;
        _state->aprsIsConnected = false;
        prevIsConn = false;

        if (now - _lastWifiAttemptMs > 12000UL) {
            _lastWifiAttemptMs = now;
            for (int offset = 0; offset < 3; offset++) {
                uint8_t slot = (_state->activeWifiSlot + offset) % 3;
                if (strlen(_state->wifiSsids[slot]) > 0) {
                    _state->activeWifiSlot = slot;
                    WiFi.begin(_state->wifiSsids[slot], _state->wifiPasses[slot]);
                    break;
                }
            }
        }
        return;
    }

    _state->wifiConnected = true;
    _state->wifiRssi = (int8_t)WiFi.RSSI();
    if (!prevWifiConn) {
        prevWifiConn = true;
        DebugLog::logf(DebugCat::IS, false, "WiFi OK S%u %ddBm",
                       _state->activeWifiSlot + 1, _state->wifiRssi);
    }

    if (_state->transportMode == TransportMode::LORA_ONLY) {
        if (aprsClient.connected()) aprsClient.stop();
        _state->aprsIsConnected = false;
        prevIsConn = false;
        return;
    }

    if (_config && _config->isUnconfiguredCallsign(*_state)) {
        return;
    }

    if (!aprsClient.connected()) {
        if (prevIsConn) {
            prevIsConn = false;
            DebugLog::log(DebugCat::IS, true, "APRS-IS desconectado");
        }
        _state->aprsIsConnected = false;
        if (now - _lastAprsIsAttemptMs > 10000UL) {
            _lastAprsIsAttemptMs = now;
            const char* server = _config ? _config->getAprsIsServer(_state->aprsIsServerIdx) : "rotate.aprs2.net";
            if (aprsClient.connect(server, APRSIS_PORT, 3000)) {
                double fLat = _state->hasValidPosition ? _state->lat : _state->manualLat;
                double fLon = _state->hasValidPosition ? _state->lon : _state->manualLon;
                char login[144];
                snprintf(login, sizeof(login), "user %s pass %u vers CA3EAP-T-Deck %s filter r/%.3f/%.3f/%d",
                         _state->activeCallsign, _state->aprsPasscode, FW_VERSION, fLat, fLon, APRSIS_FILTER_KM);
                aprsClient.println(login);
                _state->aprsIsConnected = true;
                prevIsConn = true;
                _lastAprsIsPingMs = now;
                DebugLog::logf(DebugCat::IS, false, "IS OK %s", server);
            } else {
                DebugLog::logf(DebugCat::IS, true, "IS FAIL %s", server);
            }
        }
        return;
    }

    _state->aprsIsConnected = true;
    if (now - _lastAprsIsPingMs > 45000UL) {
        _lastAprsIsPingMs = now;
        aprsClient.println("# CA3EAP T-Deck keepalive");
    }

    while (aprsClient.available()) {
        String line = aprsClient.readStringUntil('\n');
        line.trim();
        if (line.length() > 0 && !line.startsWith("#")) {
            processIncomingAprsLine(line, true, 0, 0.0f);
        }
    }
}

void TransportManager::parseWeatherFields(const char* infoStr, WeatherData& wx) {
    const char* p = nullptr;
    if ((p = strstr(infoStr, "t")) != nullptr && isdigit(p[1]) && isdigit(p[2]) && isdigit(p[3])) {
        int tempF = atoi(String(p + 1).substring(0, 3).c_str());
        wx.tempC = (tempF - 32.0f) * 5.0f / 9.0f;
        wx.hasTemp = true;
    }
    if ((p = strstr(infoStr, "h")) != nullptr && isdigit(p[1]) && isdigit(p[2])) {
        int hum = atoi(String(p + 1).substring(0, 2).c_str());
        wx.humidityPct = (hum == 0) ? 100 : (uint8_t)hum;
        wx.hasHumidity = true;
    }
    if ((p = strstr(infoStr, "b")) != nullptr && isdigit(p[1]) && isdigit(p[2]) && isdigit(p[3]) && isdigit(p[4])) {
        int baro = atoi(String(p + 1).substring(0, 5).c_str());
        wx.pressureHpa = baro / 10.0f;
        wx.hasPressure = true;
    }
    if ((p = strstr(infoStr, "s")) != nullptr && isdigit(p[1]) && isdigit(p[2]) && isdigit(p[3])) {
        int mph = atoi(String(p + 1).substring(0, 3).c_str());
        wx.windKmh = mph * 1.60934f;
        wx.hasWind = true;
    }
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

        if (dest == String(_state->activeCallsign) || dest == String(_state->baseCallsign)) {
            if (fromInternet) {
                DebugLog::recordIsRx(rawLine.c_str());
            } else {
                // Si el mensaje entro por RF (incluso via '}'), recuerda al remitente para responder por RF
                markHeardOnRf(sender.c_str());
            }

            String msgBody = info.substring(11);
            if (msgBody.startsWith("ack")) {
                uint8_t seq = (uint8_t)msgBody.substring(3).toInt();
                _store->markAcked(sender.c_str(), seq);
                _state->ackJustReceived = true;
                return;
            }
            if (msgBody.startsWith("rej")) {
                uint8_t seq = (uint8_t)msgBody.substring(3).toInt();
                _store->markRejected(sender.c_str(), seq);
                return;
            }

            uint8_t rxSeq = 0;
            String rxMsgId = "";
            int braceIdx = msgBody.lastIndexOf('{');
            if (braceIdx > 0) {
                rxMsgId = msgBody.substring(braceIdx + 1);
                rxMsgId.trim();
                if (rxMsgId.length() > 5) rxMsgId = rxMsgId.substring(0, 5);
                rxSeq = (uint8_t)rxMsgId.toInt();
                msgBody = msgBody.substring(0, braceIdx);
            }

            _store->recordIncoming(sender.c_str(), msgBody.c_str(), rxSeq);
            _state->unreadMessages++;
            strncpy(_state->lastMsgSender, sender.c_str(), sizeof(_state->lastMsgSender) - 1);
            _state->hasNewIncomingMsg = true;

            if (rxMsgId.length() > 0) {
                char ackText[16];
                snprintf(ackText, sizeof(ackText), "ack%s", rxMsgId.c_str());
                char paddedSender[10];
                snprintf(paddedSender, sizeof(paddedSender), "%-9.9s", sender.c_str());
                String ackPayload = ":" + String(paddedSender) + ":" + String(ackText);

                if (!fromInternet) {
                    String ackRf = String(_state->activeCallsign) + ">" + String(APRS_TOCALL) +
                                   "," + String(DEFAULT_APRS_PATH) + ":" + ackPayload;
                    transmitLoraAx25(ackRf);
                } else if (_state->aprsIsConnected && aprsClient.connected()) {
                    String ackIs = String(_state->activeCallsign) + ">" + String(APRS_TOCALL) +
                                   ",TCPIP*:" + ackPayload;
                    bool okIs = (aprsClient.println(ackIs) > 0);
                    DebugLog::recordIsTx(okIs, ackIs.c_str());
                }
            }
        }
        return;
    }

    // 2. Posición sin compresión o comprimida Base-91 (!, =, /, @) u Objeto (;)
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
    double lat = 0.0;
    double lon = 0.0;
    char sym = '-';
    String comment = "";

    // 2a. Formato sin compresión (DDMM.MMN/DDDMM.MMEs)
    if (posOffset >= 0 && info.length() >= posOffset + 19) {
        String posPart = info.substring(posOffset, posOffset + 19);
        char latHemi = posPart.charAt(7);
        char lonHemi = posPart.charAt(17);

        if ((latHemi == 'N' || latHemi == 'S') && (lonHemi == 'E' || lonHemi == 'W') &&
            isdigit(posPart.charAt(0)) && isdigit(posPart.charAt(1)) &&
            isdigit(posPart.charAt(9)) && isdigit(posPart.charAt(10))) {
            double latDeg = posPart.substring(0, 2).toDouble();
            double latMin = posPart.substring(2, 7).toDouble();
            lat = latDeg + (latMin / 60.0);
            if (latHemi == 'S') lat = -lat;

            double lonDeg = posPart.substring(9, 12).toDouble();
            double lonMin = posPart.substring(12, 17).toDouble();
            lon = lonDeg + (lonMin / 60.0);
            if (lonHemi == 'W') lon = -lon;

            sym = posPart.charAt(18);
            comment = info.substring(posOffset + 19);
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
                comment = info.substring(posOffset + 13);
                parsedPos = true;
            }
        }
    }

    if (!parsedPos) {
        if (!fromInternet) {
            DebugLog::logf(DebugCat::RF, false, "Sin decod DTI '%c' %s", dti, sender.c_str());
        }
        return;
    }

    comment.trim();

    StationInfo st{};
    strncpy(st.callsign, entityName.c_str(), sizeof(st.callsign) - 1);
    strncpy(st.comment, comment.c_str(), sizeof(st.comment) - 1);
    st.symbol = sym;
    st.lat = lat;
    st.lon = lon;
    st.distanceKm = -1.0f;
    st.rssi = rssi;
    st.snr = snr;
    st.viaInternet = fromInternet;
    st.canMessage = (dti == '=' || dti == '@');
    st.isObject = isObj;
    st.isWx = (sym == '_');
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

    _store->upsertStation(st);

    if (st.isWx && (!_state->localWx.valid || st.distanceKm < _state->localWx.distanceKm ||
                    (millis() - _state->localWx.updatedMs > 900000UL))) {
        WeatherData wx{};
        wx.valid = true;
        strncpy(wx.callsign, st.callsign, sizeof(wx.callsign) - 1);
        wx.distanceKm = st.distanceKm;
        wx.viaInternet = fromInternet;
        wx.updatedMs = millis();
        parseWeatherFields(comment.c_str(), wx);
        if (wx.hasTemp || wx.hasPressure || wx.hasHumidity) {
            _state->localWx = wx;
        }
    }
}