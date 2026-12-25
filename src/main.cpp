#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Wire.h>
#include <TinyGPSPlus.h>
#include <ctime>
#include <esp_system.h>
#include <esp_sleep.h>
#include <esp_heap_caps.h>

#include "pin_config.h"
#include "defaults.h"
#include "types.h"
#include "core/ConfigManager.h"
#include "core/MessageStore.h"
#include "radio/TransportManager.h"
#include "maps/MapManager.h"
#include "core/AudioManager.h"
#include "ui/UIManager.h"
#include "core/DebugLog.h"

SemaphoreHandle_t spiMutex;
SystemState sysState{};
ConfigManager configMgr;
MessageStore msgStore;
TransportManager transportMgr;
MapManager mapMgr;
AudioManager audioMgr;
UIManager uiMgr;
TinyGPSPlus gps;

static char s_earlyI2cBuf[48] = "";
static int s_earlyI2cCount = 0;
#ifdef TOUCH_INT_PIN
static int s_earlyTouchInt = -1;
#endif

static void scanI2cToBuf(char* out, size_t outSize, int& outCount) {
    outCount = 0;
    if (!out || outSize == 0) return;
    out[0] = '\0';
    size_t pos = 0;

    for (uint8_t addr = 0x08; addr <= 0x77; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
            outCount++;
            int n = snprintf(out + pos, outSize - pos,
                             "%s%02X", (pos > 0) ? " " : "", addr);
            if (n > 0 && (pos + (size_t)n) < outSize) {
                pos += (size_t)n;
            }
        }
    }
}

static void logI2cDiagnostics() {
    DebugLog::logf(DebugCat::SYS, (s_earlyI2cCount < 2),
                   "I2C@500(%d): %s",
                   s_earlyI2cCount,
                   (s_earlyI2cCount > 0) ? s_earlyI2cBuf : "none");

    char bootBuf[48];
    int bootCount = 0;
    scanI2cToBuf(bootBuf, sizeof(bootBuf), bootCount);
    DebugLog::logf(DebugCat::SYS, (bootCount < 2),
                   "I2C@boot(%d): %s",
                   bootCount,
                   (bootCount > 0) ? bootBuf : "none");

#ifdef TOUCH_INT_PIN
    int bootInt = digitalRead(TOUCH_INT_PIN);
    DebugLog::logf(DebugCat::SYS, false,
                   "TOUCH_INT G%d e=%d b=%d",
                   TOUCH_INT_PIN, s_earlyTouchInt, bootInt);
#endif
}

static uint32_t sampleBatteryMv() {
    uint32_t sum = 0;
    uint32_t mn = 0xFFFFFFFFUL;
    uint32_t mx = 0;
    constexpr int kSamples = 16;
    for (int i = 0; i < kSamples; i++) {
        uint32_t v = (uint32_t)analogReadMilliVolts(BAT_ADC_PIN) * 2U;
        sum += v;
        if (v < mn) mn = v;
        if (v > mx) mx = v;
        delayMicroseconds(150);
    }
    return (sum - mn - mx) / (kSamples - 2);
}

static uint8_t lipoMvToPct(uint32_t mv) {
    // Curva Li-Po 1S por tramos ajustada bajo carga tipica del T-Deck Plus (~200 mA)
    static const uint16_t kMv[]  = {3300, 3500, 3600, 3680, 3740, 3800, 3880, 3960, 4030, 4090};
    static const uint8_t  kPct[] = {   0,   10,   20,   35,   50,   62,   75,   86,   94,  100};
    static constexpr size_t kN = sizeof(kMv) / sizeof(kMv[0]);
    if (mv <= kMv[0]) return 0;
    if (mv >= kMv[kN - 1]) return 100;
    for (size_t i = 1; i < kN; i++) {
        if (mv <= kMv[i]) {
            uint32_t spanMv = kMv[i] - kMv[i - 1];
            uint32_t spanPct = kPct[i] - kPct[i - 1];
            return (uint8_t)(kPct[i - 1] + ((mv - kMv[i - 1]) * spanPct + spanMv / 2U) / spanMv);
        }
    }
    return 100;
}

void formatLocalTimeFromUtc(int hourUtc, int minUtc, int8_t offsetHours, char* out, size_t len) {
    int localH = (hourUtc + offsetHours) % 24;
    if (localH < 0) localH += 24;
    snprintf(out, len, "%02d:%02d", localH, minUtc);
}

void resolveActivePosition() {
    bool useLive = false;
    bool useLast = false;
    bool useManual = false;

    if (sysState.operatingMode == OperatingMode::FIXED || sysState.positionMode == PositionMode::MANUAL_FIXED) {
        if (fabs(sysState.manualLat) > 0.001 || fabs(sysState.manualLon) > 0.001) useManual = true;
        else if (sysState.gpsValid) useLive = true;
        else if (sysState.hasLastGps) useLast = true;
    } else if (sysState.positionMode == PositionMode::LAST_GPS) {
        if (sysState.gpsValid) useLive = true;
        else if (sysState.hasLastGps) useLast = true;
    } else {
        if (sysState.gpsValid) useLive = true;
        else if (sysState.hasLastGps) useLast = true;
        else if (fabs(sysState.manualLat) > 0.001 || fabs(sysState.manualLon) > 0.001) useManual = true;
    }

    if (useLive) {
        sysState.hasValidPosition = true;
        sysState.posSource = PositionSource::GPS_LIVE;
    } else if (useLast) {
        sysState.hasValidPosition = true;
        sysState.posSource = PositionSource::GPS_LAST;
        sysState.lat = sysState.lastGpsLat;
        sysState.lon = sysState.lastGpsLon;
        sysState.altitudeM = sysState.lastGpsAltM;
        sysState.speedKmh = 0.0f;
    } else if (useManual) {
        sysState.hasValidPosition = true;
        sysState.posSource = PositionSource::MANUAL;
        sysState.lat = sysState.manualLat;
        sysState.lon = sysState.manualLon;
        sysState.altitudeM = sysState.manualAltM;
        sysState.speedKmh = 0.0f;
    } else {
        sysState.hasValidPosition = false;
        sysState.posSource = PositionSource::NONE;
    }

    if (sysState.hasValidPosition) {
        configMgr.latLonToMaidenhead(sysState.lat, sysState.lon, sysState.maidenhead);
        msgStore.refreshDistances(sysState.lat, sysState.lon);

        if (sysState.hasTarget) {
            StationInfo tgtSt{};
            if (msgStore.findStation(sysState.targetCallsign, tgtSt) && tgtSt.distanceKm >= 0.0f) {
                sysState.targetDistanceKm = tgtSt.distanceKm;
                sysState.targetBearingDeg = tgtSt.bearingDeg;
            }
        }
    }
}

static const char* resetReasonLabel(esp_reset_reason_t reason) {
    switch (reason) {
        case ESP_RST_POWERON:   return "PWRON";
        case ESP_RST_SW:        return "SW";
        case ESP_RST_PANIC:     return "PANIC";
        case ESP_RST_INT_WDT:   return "INT_WDT";
        case ESP_RST_TASK_WDT:  return "TASK_WDT";
        case ESP_RST_WDT:       return "WDT";
        case ESP_RST_DEEPSLEEP: return "DEEPSLP";
        case ESP_RST_BROWNOUT:  return "BROWNOUT";
        case ESP_RST_SDIO:      return "SDIO";
        default:                return "OTHER";
    }
}

static bool isMsgPeerUsingRfBackoff(const char* peer) {
    return transportMgr.isPeerUsingRfBackoff(peer);
}

static void serviceNetAndRetries() {
    transportMgr.loopNetwork();

    AprsMessage dueMsg;
    if (msgStore.getNextDueRetry(dueMsg, isMsgPeerUsingRfBackoff)) {
        transportMgr.sendAprsMessagePacket(dueMsg.peer, dueMsg.text, dueMsg.seqNum);
    }
}

void networkAndMapTask(void* pvParameters) {
    uint32_t lastBgPrefetch = 0;

    for (;;) {
        serviceNetAndRetries();
        DebugLog::flushAutoLogToSd(sysState.batteryPct, sysState.externalPower);

        if (sysState.wifiEnabled && sysState.wifiConnected && sysState.sdMounted && sysState.mapNeedsFetch) {
            sysState.mapNeedsFetch = false;
            uint8_t z = sysState.mapZoom > 0 ? sysState.mapZoom : 14;
            double cLat = sysState.mapCenterLat != 0.0 ? sysState.mapCenterLat :
                          (sysState.hasValidPosition ? sysState.lat : sysState.manualLat);
            double cLon = sysState.mapCenterLon != 0.0 ? sysState.mapCenterLon :
                          (sysState.hasValidPosition ? sysState.lon : sysState.manualLon);

            double totalPx = (double)(1 << z) * 256.0;
            int64_t gx0 = (int64_t)floor((cLon + 180.0) / 360.0 * totalPx) - 160;
            double latRad = radians(cLat);
            int64_t gy0 = (int64_t)floor((1.0 - asinh(tan(latRad)) / M_PI) / 2.0 * totalPx) - 90;

            int baseTx = (int)(gx0 >> 8);
            int baseTy = (int)(gy0 >> 8);
            // Cubre las 3 columnas cuando (gx0 & 255) > 192, igual que drawTacticalMapView()
            int endTx = (int)((gx0 + 319) >> 8);
            int endTy = (int)((gy0 + 179) >> 8);
            int maxTile = (1 << z) - 1;

            MapLayer reqLayer = sysState.mapLayer;
            for (int ty = baseTy; ty <= endTy; ty++) {
                if (sysState.mapLayer != reqLayer || sysState.mapZoom != z) break;
                if (ty < 0 || ty > maxTile) continue;
                for (int tx = baseTx; tx <= endTx; tx++) {
                    if (sysState.mapLayer != reqLayer || sysState.mapZoom != z) break;
                    if (tx < 0 || tx > maxTile) continue;
                    if (mapMgr.prefetchTileToSd(reqLayer, z, tx, ty, sysState.mapApiKey)) {
                        sysState.mapTileUpdated = true;
                    }
                    // Solo atiende red/ACKs entre teselas; evita disparar LoRa TX de reintento durante descarga HTTPS
                    transportMgr.loopNetwork();
                    vTaskDelay(pdMS_TO_TICKS(250));
                }
            }
        }

        if (sysState.wifiEnabled && sysState.wifiConnected && sysState.sdMounted &&
            !sysState.mapViewActive && (millis() - lastBgPrefetch > 30000)) {
            lastBgPrefetch = millis();
            double lat = sysState.hasValidPosition ? sysState.lat : sysState.manualLat;
            double lon = sysState.hasValidPosition ? sysState.lon : sysState.manualLon;
            int cx, cy;
            mapMgr.latLonToTile(lat, lon, 14, cx, cy);
            MapLayer bgLayer = sysState.mapLayer;
            for (int dy = -1; dy <= 1; dy++) {
                for (int dx = -1; dx <= 1; dx++) {
                    if (sysState.mapNeedsFetch || sysState.mapLayer != bgLayer) break;
                    mapMgr.prefetchTileToSd(bgLayer, 14, cx + dx, cy + dy, sysState.mapApiKey);
                    transportMgr.loopNetwork();
                    vTaskDelay(pdMS_TO_TICKS(400));
                }
            }
        }

        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void setup() {
    pinMode(BOARD_POWERON, OUTPUT);
    digitalWrite(BOARD_POWERON, HIGH);
    delay(500);

    pinMode(TFT_CS_PIN, OUTPUT);  digitalWrite(TFT_CS_PIN, HIGH);
    pinMode(LORA_CS_PIN, OUTPUT); digitalWrite(LORA_CS_PIN, HIGH);
    pinMode(SD_CS_PIN, OUTPUT);   digitalWrite(SD_CS_PIN, HIGH);

#ifdef TOUCH_INT_PIN
    pinMode(TOUCH_INT_PIN, INPUT);
    s_earlyTouchInt = digitalRead(TOUCH_INT_PIN);
#endif

    Serial.begin(115200);
    Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
    Wire.setClock(100000);
    Wire.setTimeOut(50);

    // Captura temprana del bus I2C antes de montar UI/SD (se vuelca a DebugLog al final)
    scanI2cToBuf(s_earlyI2cBuf, sizeof(s_earlyI2cBuf), s_earlyI2cCount);

    esp_reset_reason_t rstReason = esp_reset_reason();
    bool rstWarn = (rstReason == ESP_RST_PANIC || rstReason == ESP_RST_INT_WDT ||
                    rstReason == ESP_RST_TASK_WDT || rstReason == ESP_RST_WDT ||
                    rstReason == ESP_RST_BROWNOUT);
    // Captura ring-buffer RTC previo antes de emitir el primer DebugLog::log() en uiMgr.begin()
    DebugLog::beginSession(rstWarn || rstReason == ESP_RST_SW, resetReasonLabel(rstReason));

    spiMutex = xSemaphoreCreateMutex();
    msgStore.begin();

    strcpy(sysState.utcTime, "00/00 00:00");
    strcpy(sysState.localTimeStr, "00:00");
    strcpy(sysState.maidenhead, DEFAULT_MANUAL_GRID);
    configMgr.load(sysState);
    resolveActivePosition();

    uiMgr.begin(spiMutex, &sysState, &msgStore, &transportMgr, &mapMgr, &configMgr, &audioMgr);
    SPIClass& sharedSpi = uiMgr.getSpi();

    uiMgr.drawBootStatus("Iniciando GPS y audio I2S...", 35, TFT_CYAN);
    sysState.gpsBaudRate = (sysState.gpsBaudMode == 1) ? 9600 : 38400;
    Serial1.begin(sysState.gpsBaudRate, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
    audioMgr.begin(&sysState);

    uiMgr.drawBootStatus("Verificando tarjeta MicroSD...", 55, TFT_CYAN);
    digitalWrite(TFT_CS_PIN, HIGH);
    digitalWrite(LORA_CS_PIN, HIGH);
    if (xSemaphoreTake(spiMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        sysState.sdMounted = SD.begin(SD_CS_PIN, sharedSpi, 4000000);
        xSemaphoreGive(spiMutex);
    }

    configMgr.bindSd(spiMutex, sysState.sdMounted);
    if (sysState.sdMounted) {
        configMgr.syncWithSd(sysState, false);
        resolveActivePosition();
    }

    // Reaplica baudrate GPS por si /config/tdeck.json actualizo gpsBaudMode
    uint32_t targetGpsBaud = (sysState.gpsBaudMode == 1) ? 9600 : 38400;
    if (targetGpsBaud != sysState.gpsBaudRate) {
        sysState.gpsBaudRate = targetGpsBaud;
        Serial1.updateBaudRate(sysState.gpsBaudRate);
        while (Serial1.available() > 0) Serial1.read();
    }
    DebugLog::logf(DebugCat::GPS, false, "GPS init %lu bps (modo %u)",
                   (unsigned long)sysState.gpsBaudRate, sysState.gpsBaudMode);
    uint32_t freeIntKb = (uint32_t)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024U);
    uint32_t freePsKb = (uint32_t)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024U);
    DebugLog::logf(DebugCat::SYS, rstWarn, "RST:%s RAMi:%luK PS:%luK",
                   resetReasonLabel(rstReason),
                   (unsigned long)freeIntKb,
                   (unsigned long)freePsKb);
    DebugLog::logf(DebugCat::SYS, !sysState.sdMounted, "SD: %s | Call: %s",
                   sysState.sdMounted ? "OK" : "NO", sysState.activeCallsign);
    logI2cDiagnostics();
    DebugLog::initSdAutoLog(spiMutex, sysState.sdMounted, rstWarn,
                            resetReasonLabel(rstReason), freeIntKb, freePsKb);

    msgStore.bindSd(spiMutex, sysState.sdMounted);
    mapMgr.begin(spiMutex);
    mapMgr.loadLayersConfig(sysState.sdMounted);
    if (mapMgr.isAutoLayerByMode()) {
        sysState.mapLayer = mapMgr.getLayerForMode(sysState.operatingMode, sysState.mapLayer);
    }
    sysState.mapLayer = mapMgr.ensureValidLayer(sysState.mapLayer);

    uiMgr.drawBootStatus(sysState.sdMounted ? "MicroSD y config sincronizadas" : "Sin MicroSD (modo NVS/RAM)",
                         70, sysState.sdMounted ? TFT_GREEN : TFT_YELLOW);

    uiMgr.drawBootStatus("Iniciando radio LoRa SX1262...", 85, TFT_CYAN);
    bool loraOk = transportMgr.begin(spiMutex, &sharedSpi, &msgStore, &sysState, &configMgr);

    uiMgr.drawBootStatus(loraOk ? "Sistema listo (LoRa UHF)" : "Aviso: LoRa no detectado",
                         100, loraOk ? TFT_GREEN : TFT_RED);
    delay(350);

    pinMode(TRACKBALL_CLICK, INPUT_PULLUP);
    Serial.println("[BOOT] CA3EAP T-Deck iniciado correctamente");

    xTaskCreatePinnedToCore(
        networkAndMapTask,
        "NetMapTask",
        16384,
        nullptr,
        1,
        nullptr,
        0
    );
}

void loop() {
    static uint16_t prevUnread = 0;
    static int lastUtcHour = 0;
    static int lastUtcMin = 0;
    static uint32_t lastGpsNvsSaveMs = 0;
    static bool gpsFixLogged = false;
    static uint32_t lastBaudSwitchMs = millis();
    static OperatingMode prevOpMode = sysState.operatingMode;

    while (Serial1.available() > 0) {
        char c = (char)Serial1.read();
        if (gps.encode(c)) {
            if (sysState.nmeaSentences == 0) {
                DebugLog::logf(DebugCat::GPS, false, "NMEA OK a %lu bps", (unsigned long)sysState.gpsBaudRate);
            }
            sysState.nmeaSentences++;
            sysState.lastNmeaMs = millis();

            if (gps.location.isValid() &&
                (fabs(gps.location.lat()) > 0.001 || fabs(gps.location.lng()) > 0.001)) {
                sysState.gpsValid = true;
                sysState.lastGpsFixMs = millis();
                sysState.lat = gps.location.lat();
                sysState.lon = gps.location.lng();
                sysState.altitudeM = gps.altitude.meters();
                sysState.speedKmh = (gps.speed.kmph() >= 1.5f) ? gps.speed.kmph() : 0.0f;
                sysState.courseDeg = gps.course.deg();
                if (sysState.speedKmh >= 3.0f) {
                    sysState.lastValidHeading = sysState.courseDeg;
                }
                sysState.satellites = gps.satellites.value();

                if (!gpsFixLogged) {
                    gpsFixLogged = true;
                    DebugLog::logf(DebugCat::GPS, false, "FIX %.4f,%.4f S:%d",
                                   sysState.lat, sysState.lon, sysState.satellites);
                }

                sysState.hasLastGps = true;
                sysState.lastGpsLat = sysState.lat;
                sysState.lastGpsLon = sysState.lon;
                sysState.lastGpsAltM = sysState.altitudeM;
                if (millis() - lastGpsNvsSaveMs > 300000) {
                    lastGpsNvsSaveMs = millis();
                    configMgr.save(sysState);
                }
            }
            if (gps.time.isValid() && gps.date.isValid()) {
                sysState.timeFromGps = true;
                lastUtcHour = gps.time.hour();
                lastUtcMin = gps.time.minute();
                snprintf(sysState.utcTime, sizeof(sysState.utcTime),
                         "%02d/%02d %02d:%02d",
                         gps.date.day(), gps.date.month(),
                         lastUtcHour, lastUtcMin);
            }
        }
    }

    if (sysState.gpsValid && (millis() - sysState.lastGpsFixMs > 5000)) {
        sysState.gpsValid = false;
        sysState.speedKmh = 0.0f;
        sysState.satellites = 0;
        if (gpsFixLogged) {
            gpsFixLogged = false;
            DebugLog::log(DebugCat::GPS, true, "FIX perdido");
        }
    }

    resolveActivePosition();

    time_t nowEpoch = time(nullptr);
    if (nowEpoch > 1700000000L) {
        sysState.ntpSynced = true;
        if (!sysState.gpsValid) {
            struct tm utcTm;
            gmtime_r(&nowEpoch, &utcTm);
            lastUtcHour = utcTm.tm_hour;
            lastUtcMin = utcTm.tm_min;
            snprintf(sysState.utcTime, sizeof(sysState.utcTime),
                     "%02d/%02d %02d:%02d",
                     utcTm.tm_mday, utcTm.tm_mon + 1,
                     lastUtcHour, lastUtcMin);
        }
    }

    formatLocalTimeFromUtc(lastUtcHour, lastUtcMin, sysState.utcOffsetHours,
                           sysState.localTimeStr, sizeof(sysState.localTimeStr));

    // Auto-baud GPS: espera 6s completos antes de alternar 38400 <-> 9600 y limpia buffer RX
    if (sysState.gpsBaudMode == 0 &&
        (millis() - sysState.lastNmeaMs > 6000UL) &&
        (millis() - lastBaudSwitchMs > 6000UL)) {
        lastBaudSwitchMs = millis();
        sysState.gpsBaudRate = (sysState.gpsBaudRate == 38400) ? 9600 : 38400;
        Serial1.updateBaudRate(sysState.gpsBaudRate);
        while (Serial1.available() > 0) Serial1.read();
        DebugLog::logf(DebugCat::GPS, false, "Auto-baud -> %lu bps", (unsigned long)sysState.gpsBaudRate);
    }

    static uint32_t lastBatMs = 0;
    static uint32_t lastBatLogMs = 0;
    static uint32_t batFilteredMv = 0;
    static uint8_t batLowCount = 0;
    static uint8_t batCritCount = 0;
    static bool batSavingActive = false;
    static bool batDisabledWifi = false;

    constexpr uint32_t kBatAdcMinValidMv = 2000U;   // Ignora lecturas flotantes / ADC anomalo
    constexpr uint32_t kBatWarnMv = 3450U;          // ~7% Li-Po 1S: modo ahorro (Wi-Fi OFF)
    constexpr uint32_t kBatWarnRecoverMv = 3550U;   // ~15%: histeresis de recuperacion
    constexpr uint32_t kBatCritSleepMv = 3300U;     // 0% Li-Po 1S: proteccion deep sleep
    constexpr uint8_t kBatWarnConfirmSamples = 3U;  // 9 s seguidos
    constexpr uint8_t kBatSleepConfirmSamples = 5U; // 15 s seguidos

    if (lastBatMs == 0 || (millis() - lastBatMs >= 3000UL)) {
        lastBatMs = millis();
        uint32_t mvRaw = sampleBatteryMv();
        bool prevExt = sysState.externalPower;
        if (batFilteredMv == 0) {
            batFilteredMv = mvRaw;
            sysState.externalPower = (mvRaw >= 4160U);
        } else {
            // Histeresis para evitar parpadeo USB/bateria al borde del umbral
            sysState.externalPower = prevExt ? (mvRaw >= 4120U) : (mvRaw >= 4160U);
            if (prevExt != sysState.externalPower) {
                batFilteredMv = mvRaw; // Reancla rapido al conectar/desconectar cable
            } else {
                batFilteredMv = (batFilteredMv * 13U + mvRaw * 7U + 10U) / 20U;
            }
        }
        sysState.batteryPct = lipoMvToPct(batFilteredMv);
        transportMgr.setBatteryTelemetry((uint16_t)constrain(batFilteredMv, 0UL, 65535UL));

        if (lastBatLogMs == 0 || prevExt != sysState.externalPower || (millis() - lastBatLogMs >= 300000UL)) {
            lastBatLogMs = millis();
            DebugLog::logf(DebugCat::SYS, false, "BAT %lumV(f:%lu) %u%% ext:%d",
                           (unsigned long)mvRaw, (unsigned long)batFilteredMv,
                           (unsigned)sysState.batteryPct, (int)sysState.externalPower);
        }

        if (sysState.externalPower || mvRaw <= kBatAdcMinValidMv) {
            batLowCount = 0;
            batCritCount = 0;
            if (batSavingActive && sysState.externalPower) {
                DebugLog::logf(DebugCat::SYS, false, "BAT recuperada %lumV ext:1",
                               (unsigned long)batFilteredMv);
                if (batDisabledWifi && sysState.transportMode != TransportMode::LORA_ONLY) {
                    transportMgr.setWifiPower(true);
                }
                batSavingActive = false;
                batDisabledWifi = false;
            }
        } else {
            if (batFilteredMv <= kBatWarnMv) {
                if (batLowCount < 255U) batLowCount++;
                if (!batSavingActive && batLowCount >= kBatWarnConfirmSamples) {
                    batSavingActive = true;
                    DebugLog::logf(DebugCat::SYS, true, "BAT BAJA %lumV (%u%%) -> ahorro WiFi OFF",
                                   (unsigned long)batFilteredMv, (unsigned)sysState.batteryPct);
                    if (sysState.wifiEnabled) {
                        batDisabledWifi = true;
                        transportMgr.setWifiPower(false);
                    }
                }
            } else if (batFilteredMv >= kBatWarnRecoverMv) {
                batLowCount = 0;
                if (batSavingActive) {
                    batSavingActive = false;
                    batDisabledWifi = false;
                }
            }

            if (batFilteredMv <= kBatCritSleepMv && mvRaw <= kBatCritSleepMv) {
                if (batCritCount < 255U) batCritCount++;
                if (batCritCount >= kBatSleepConfirmSamples) {
                    DebugLog::logf(DebugCat::SYS, true, "BAT CRIT %lumV -> deep sleep",
                                   (unsigned long)batFilteredMv);
                    transportMgr.setWifiPower(false);
                    transportMgr.setLoraPower(false);
                    delay(50);
                    digitalWrite(BOARD_POWERON, LOW);
                    esp_deep_sleep_start();
                }
            } else {
                batCritCount = 0;
            }
        }
    }

    // Drena paquetes RX pendientes antes de evaluar el envio de baliza
    transportMgr.loopRadio();
    transportMgr.checkBeaconSchedule();

    if (sysState.unreadMessages > prevUnread) {
        prevUnread = sysState.unreadMessages;
        uiMgr.wakeScreen();
        audioMgr.play(TonePattern::MSG_RX);
    } else if (sysState.unreadMessages == 0) {
        prevUnread = 0;
    }

    if (sysState.ackJustReceived) {
        sysState.ackJustReceived = false;
        audioMgr.play(TonePattern::MSG_ACK);
    }

    if (sysState.operatingMode != prevOpMode) {
        prevOpMode = sysState.operatingMode;
        if (mapMgr.isAutoLayerByMode()) {
            MapLayer targetLyr = mapMgr.getLayerForMode(sysState.operatingMode, sysState.mapLayer);
            if (targetLyr != sysState.mapLayer) {
                sysState.mapLayer = targetLyr;
                DebugLog::logf(DebugCat::SYS, false, "Mapa auto -> %s", mapMgr.getLayerShortName(targetLyr));
            }
        }
    }

    uiMgr.update();
    delay(5);
}