#include "TransportManager.h"
#include "pin_config.h"
#include "defaults.h"
#include <WiFi.h>
#include <WiFiClient.h>
#include <ctime>
#include <cmath>

static WiFiClient aprsClient;
static volatile bool loraRxFlag = false;

static void IRAM_ATTR onLoraDio1Rise() {
    loraRxFlag = true;
}

bool TransportManager::begin(SemaphoreHandle_t spiMutex, SPIClass* spi,
                             MessageStore* store, SystemState* state, ConfigManager* config) {
    _spiMutex = spiMutex;
    _store = store;
    _state = state;
    _config = config;

    Module* mod = new Module(LORA_CS_PIN, LORA_DIO1_PIN, LORA_RST_PIN, LORA_BUSY_PIN, *spi);
    _radio = new SX1262(mod);

    bool ok = false;
    float freqMhz = _config->getLoRaFreqMhz(_state->loraFreqIdx);
    int8_t pwrDbm = _config->getLoRaPowerDbm(_state->loraPowerIdx);

    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        int rc = _radio->begin(freqMhz, LORA_BW_KHZ, LORA_SF, LORA_CR,
                               LORA_SYNC_WORD, pwrDbm, 8, 1.8f);
        if (rc == RADIOLIB_ERR_NONE) {
            _radio->setCRC(true);
            _radio->setDio1Action(onLoraDio1Rise);
            if (_state->loraEnabled) {
                _radio->startReceive();
            } else {
                _radio->sleep();
            }
            ok = true;
        }
        xSemaphoreGive(_spiMutex);
    }

    if (_state->wifiEnabled) {
        WiFi.mode(WIFI_STA);
        configTime(0, 0, NTP_SERVER_1, NTP_SERVER_2);
    } else {
        WiFi.mode(WIFI_OFF);
    }

    return ok;
}

void TransportManager::applyRadioConfig() {
    if (!_radio || !_spiMutex || !_config) return;
    float freqMhz = _config->getLoRaFreqMhz(_state->loraFreqIdx);
    int8_t pwrDbm = _config->getLoRaPowerDbm(_state->loraPowerIdx);

    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(300)) == pdTRUE) {
        _radio->standby();
        _radio->setFrequency(freqMhz);
        _radio->setOutputPower(pwrDbm);
        if (_state->loraEnabled) {
            _radio->startReceive();
        } else {
            _radio->sleep();
        }
        xSemaphoreGive(_spiMutex);
    }
}

void TransportManager::setLoraPower(bool enable) {
    _state->loraEnabled = enable;
    if (!_radio || !_spiMutex) return;
    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(300)) == pdTRUE) {
        if (enable) {
            _radio->standby();
            _radio->startReceive();
        } else {
            _radio->sleep();
        }
        xSemaphoreGive(_spiMutex);
    }
}

void TransportManager::setWifiPower(bool enable) {
    _state->wifiEnabled = enable;
    if (!enable) {
        if (aprsClient.connected()) aprsClient.stop();
        _state->aprsIsConnected = false;
        _state->wifiConnected = false;
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
    } else {
        WiFi.mode(WIFI_STA);
        configTime(0, 0, NTP_SERVER_1, NTP_SERVER_2);
        _lastWifiAttemptMs = 0;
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
    if (!_radio || !_state->loraEnabled) return false;
    if (_state->transportMode == TransportMode::WIFI_IS) return false;

    uint8_t buf[256];
    buf[0] = '<';
    buf[1] = 0xFF;
    buf[2] = 0x01;
    size_t len = min(aprsPayload.length(), sizeof(buf) - 4);
    memcpy(&buf[3], aprsPayload.c_str(), len);

    bool sent = false;
    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(1500)) == pdTRUE) {
        int rc = _radio->transmit(buf, len + 3);
        _radio->startReceive();
        xSemaphoreGive(_spiMutex);
        if (rc == RADIOLIB_ERR_NONE) {
            _state->loraTxCount++;
            sent = true;
        }
    }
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

    const char* path = _config ? _config->getAprsPath(_state->aprsPathIdx) : "WIDE1-1,WIDE2-1";
    String packet = String(_state->activeCallsign) + ">" + String(APRS_TOCALL);
    if (strlen(path) > 0) {
        packet += "," + String(path);
    }
    packet += ":" + String(info);

    bool okRf = false;
    bool okIs = false;

    if (_state->transportMode != TransportMode::WIFI_IS) {
        okRf = transmitLoraAx25(packet);
    }
    if (_state->transportMode != TransportMode::LORA_ONLY && _state->aprsIsConnected && aprsClient.connected()) {
        String isPkt = String(_state->activeCallsign) + ">" + String(APRS_TOCALL) + ",TCPIP*:" + String(info);
        aprsClient.println(isPkt);
        okIs = true;
    }

    if (okRf || okIs) {
        _lastBeaconMs = millis();
        _lastBeaconLat = _state->lat;
        _lastBeaconLon = _state->lon;
        _lastBeaconHeading = _state->lastValidHeading;
    }
    return (okRf || okIs);
}

bool TransportManager::sendAprsMessagePacket(const char* addressee, const char* text, uint8_t seqNum) {
    if (_config && _config->isUnconfiguredCallsign(*_state)) return false;

    char paddedDest[10];
    snprintf(paddedDest, sizeof(paddedDest), "%-9.9s", addressee);
    for (int i = 0; i < 9; i++) paddedDest[i] = (char)toupper(paddedDest[i]);

    char payload[128];
    snprintf(payload, sizeof(payload), ":%s:%s{%02u", paddedDest, text, seqNum);

    const char* path = _config ? _config->getAprsPath(_state->aprsPathIdx) : "WIDE1-1,WIDE2-1";
    String rfPkt = String(_state->activeCallsign) + ">" + String(APRS_TOCALL);
    if (strlen(path) > 0) {
        rfPkt += "," + String(path);
    }
    rfPkt += String(payload);

    bool okRf = false;
    bool okIs = false;

    if (_state->transportMode != TransportMode::WIFI_IS) {
        okRf = transmitLoraAx25(rfPkt);
    }
    if (_state->transportMode != TransportMode::LORA_ONLY && _state->aprsIsConnected && aprsClient.connected()) {
        String isPkt = String(_state->activeCallsign) + ">" + String(APRS_TOCALL) + ",TCPIP*" + String(payload);
        aprsClient.println(isPkt);
        okIs = true;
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
    loraRxFlag = false;

    uint8_t rxBuf[256];
    size_t rxLen = 0;
    int16_t rssi = 0;
    float snr = 0.0f;

    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(150)) == pdTRUE) {
        rxLen = _radio->getPacketLength();
        if (rxLen > 0 && rxLen < sizeof(rxBuf)) {
            int rc = _radio->readData(rxBuf, rxLen);
            if (rc == RADIOLIB_ERR_NONE) {
                rssi = (int16_t)_radio->getRSSI();
                snr = _radio->getSNR();
            } else {
                rxLen = 0;
            }
        }
        _radio->startReceive();
        xSemaphoreGive(_spiMutex);
    }

    if (rxLen > 3 && rxBuf[0] == '<' && rxBuf[1] == 0xFF && rxBuf[2] == 0x01) {
        rxBuf[rxLen] = '\0';
        _state->loraRxCount++;
        _state->lastLoRaRssi = rssi;
        _state->lastLoRaSnr = snr;
        processIncomingAprsLine(String((char*)&rxBuf[3]), false, rssi, snr);
    }
}

void TransportManager::loopNetwork() {
    if (!_state->wifiEnabled) return;

    uint32_t now = millis();
    if (WiFi.status() != WL_CONNECTED) {
        _state->wifiConnected = false;
        _state->aprsIsConnected = false;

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

    if (_state->transportMode == TransportMode::LORA_ONLY) {
        if (aprsClient.connected()) aprsClient.stop();
        _state->aprsIsConnected = false;
        return;
    }

    if (_config && _config->isUnconfiguredCallsign(*_state)) {
        return;
    }

    if (!aprsClient.connected()) {
        _state->aprsIsConnected = false;
        if (now - _lastAprsIsAttemptMs > 10000UL) {
            _lastAprsIsAttemptMs = now;
            const char* server = _config ? _config->getAprsIsServer(_state->aprsIsServerIdx) : "rotate.aprs2.net";
            if (aprsClient.connect(server, APRSIS_PORT, 3000)) {
                double fLat = _state->hasValidPosition ? _state->lat : _state->manualLat;
                double fLon = _state->hasValidPosition ? _state->lon : _state->manualLon;
                char login[128];
                snprintf(login, sizeof(login), "user %s pass %u vers CA3EAP-T-Deck 2.0 filter r/%.3f/%.3f/%d",
                         _state->activeCallsign, _state->aprsPasscode, fLat, fLon, APRSIS_FILTER_KM);
                aprsClient.println(login);
                _state->aprsIsConnected = true;
                _lastAprsIsPingMs = now;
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
    int gtIdx = rawLine.indexOf('>');
    int colonIdx = rawLine.indexOf(':', gtIdx + 1);
    if (gtIdx <= 0 || colonIdx <= gtIdx) return;

    String sender = rawLine.substring(0, gtIdx);
    sender.trim();
    sender.toUpperCase();
    if (sender == String(_state->activeCallsign)) return;

    String info = rawLine.substring(colonIdx + 1);
    if (info.length() == 0) return;

    char dti = info.charAt(0);

    // 1. Mensajes APRS (:DESTINATARIO:texto{seq)
    if (dti == ':' && info.length() >= 11 && info.charAt(10) == ':') {
        String dest = info.substring(1, 10);
        dest.trim();
        dest.toUpperCase();

        if (dest == String(_state->activeCallsign) || dest == String(_state->baseCallsign)) {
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
            int braceIdx = msgBody.lastIndexOf('{');
            if (braceIdx > 0) {
                rxSeq = (uint8_t)msgBody.substring(braceIdx + 1).toInt();
                msgBody = msgBody.substring(0, braceIdx);
            }

            _store->recordIncoming(sender.c_str(), msgBody.c_str(), rxSeq);
            _state->unreadMessages++;
            strncpy(_state->lastMsgSender, sender.c_str(), sizeof(_state->lastMsgSender) - 1);
            _state->hasNewIncomingMsg = true;

            if (rxSeq > 0) {
                char ackText[16];
                snprintf(ackText, sizeof(ackText), "ack%u", rxSeq);
                char paddedSender[10];
                snprintf(paddedSender, sizeof(paddedSender), "%-9.9s", sender.c_str());
                String ackPayload = ":" + String(paddedSender) + ":" + String(ackText);
                if (!fromInternet) {
                    transmitLoraAx25(String(_state->activeCallsign) + ">" + String(APRS_TOCALL) + ",WIDE1-1" + ackPayload);
                } else if (_state->aprsIsConnected && aprsClient.connected()) {
                    aprsClient.println(String(_state->activeCallsign) + ">" + String(APRS_TOCALL) + ",TCPIP*" + ackPayload);
                }
            }
        }
        return;
    }

    // 2. Posición sin compresión (!, =, /, @) o Objeto (;)
    int posOffset = -1;
    bool isObj = false;
    String entityName = sender;

    if (dti == '!' || dti == '=') {
        posOffset = 1;
    } else if ((dti == '/' || dti == '@') && info.length() >= 27) {
        posOffset = 8;
    } else if (dti == ';' && info.length() >= 37 && info.charAt(10) == '*') {
        entityName = info.substring(1, 10);
        entityName.trim();
        entityName.toUpperCase();
        posOffset = 18;
        isObj = true;
    }

    if (posOffset >= 0 && info.length() >= posOffset + 19) {
        String posPart = info.substring(posOffset, posOffset + 19);
        char latHemi = posPart.charAt(7);
        char lonHemi = posPart.charAt(17);

        if ((latHemi == 'N' || latHemi == 'S') && (lonHemi == 'E' || lonHemi == 'W')) {
            double latDeg = posPart.substring(0, 2).toDouble();
            double latMin = posPart.substring(2, 7).toDouble();
            double lat = latDeg + (latMin / 60.0);
            if (latHemi == 'S') lat = -lat;

            double lonDeg = posPart.substring(9, 12).toDouble();
            double lonMin = posPart.substring(12, 17).toDouble();
            double lon = lonDeg + (lonMin / 60.0);
            if (lonHemi == 'W') lon = -lon;

            char sym = posPart.charAt(18);
            String comment = info.substring(posOffset + 19);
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
    }
}