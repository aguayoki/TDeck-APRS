#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <Wire.h>
#include <TinyGPSPlus.h>
#include <ctime>
#include <sys/time.h>
#include <cmath>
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
#include "ui/Strings.h"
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
    // 24 samples over ~24 ms, drop lowest 4 and highest 4 to suppress RF/Wi-Fi TX ripple
    constexpr int kSamples = 24;
    constexpr int kTrim = 4;
    uint32_t vals[kSamples];
    for (int i = 0; i < kSamples; i++) {
        vals[i] = (uint32_t)analogReadMilliVolts(BAT_ADC_PIN) * 2U;
        if (i + 1 < kSamples) delayMicroseconds(1000);
    }
    for (int i = 1; i < kSamples; i++) {
        uint32_t key = vals[i];
        int j = i - 1;
        while (j >= 0 && vals[j] > key) {
            vals[j + 1] = vals[j];
            j--;
        }
        vals[j + 1] = key;
    }
    uint32_t sum = 0;
    for (int i = kTrim; i < kSamples - kTrim; i++) sum += vals[i];
    return sum / (kSamples - 2 * kTrim);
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

// Conversion civil->epoch UTC (Howard Hinnant), sin depender de TZ ni mktime()
static int64_t daysFromCivil(int y, unsigned m, unsigned d) {
    y -= (m <= 2) ? 1 : 0;
    const int era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = (unsigned)(y - era * 400);
    const unsigned doy = (153U * (m + (m > 2 ? -3 : 9)) + 2U) / 5U + d - 1U;
    const unsigned doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;
    return (int64_t)era * 146097LL + (int64_t)doe - 719468LL;
}

static bool gpsCivilToUtcEpoch(int year, int month, int day,
                               int hour, int min, int sec, time_t& outEpoch) {
    if (year < 2024 || year > 2099 || month < 1 || month > 12 || day < 1 || day > 31 ||
        hour < 0 || hour > 23 || min < 0 || min > 59 || sec < 0 || sec > 59) {
        return false;
    }
    static const uint8_t kDaysInMonth[12] = {31,28,31,30,31,30,31,31,30,31,30,31};
    bool isLeap = ((year % 4 == 0) && (year % 100 != 0)) || (year % 400 == 0);
    int maxDay = (int)kDaysInMonth[month - 1] + ((month == 2 && isLeap) ? 1 : 0);
    if (day > maxDay) return false;
    int64_t days = daysFromCivil(year, (unsigned)month, (unsigned)day);
    int64_t secs = days * 86400LL + (int64_t)hour * 3600LL + (int64_t)min * 60LL + (int64_t)sec;
    if (secs < 1700000000LL) return false;
    outEpoch = (time_t)secs;
    return true;
}

void formatLocalTimeFromUtc(int hourUtc, int minUtc, int8_t offsetHours, char* out, size_t len) {
    int localH = (hourUtc + offsetHours) % 24;
    if (localH < 0) localH += 24;
    snprintf(out, len, "%02d:%02d", localH, minUtc);
}

static constexpr uint32_t kGpsMinSatellites = 4U;
static constexpr double   kGpsMaxHdop = 5.0;
static constexpr uint32_t kGpsMaxDataAgeMs = 2000UL;
static constexpr uint32_t kGpsMaxMetaAgeMs = 3000UL;
static constexpr double   kGpsConfirmDistKm = 0.25;           // 250 m max entre lecturas consecutivas
static constexpr uint32_t kGpsConfirmMinGapMs = 700UL;        // Evita contar RMC+GGA del mismo segundo como 2 fixes
static constexpr uint32_t kGpsConfirmMaxGapMs = 5000UL;       // <= 5 s entre lecturas de confirmacion
static constexpr uint8_t  kGpsConfirmCount = 3U;              // 3 epocas consistentes para fijar / re-anclar
static constexpr double   kGpsJumpMinDistKm = 1.0;            // Umbral minimo para evaluar velocidad implicita
static constexpr double   kGpsMaxSpeedKmh = 350.0;            // Tope anti-teleport en operacion normal
static constexpr float    kGpsMaxAltJumpM = 300.0f;           // Salto vertical maximo en ventana corta
static constexpr uint32_t kGpsAltJumpWindowMs = 10000UL;      // 10 s
static constexpr float    kGpsMinAltM = -500.0f;
static constexpr float    kGpsMaxAltM = 50000.0f;             // Permite globos >9000 m (guard de vuelo)
static constexpr uint32_t kGpsQualityLogCooldownMs = 60000UL; // 1 aviso/min bajo techo con S<4 o HDOP alto
static constexpr uint32_t kGpsJumpLogCooldownMs = 10000UL;    // 1 aviso/10 s ante salto cinematico

struct GnssCandidate {
    double lat;
    double lon;
    float altM;
    bool hasAlt;
    uint32_t lastMs;
    uint8_t count;
};

struct GnssFilterState {
    GnssCandidate initCand;
    GnssCandidate jumpCand;
    bool hasAcceptedAlt;
    float lastAcceptedAltM;
    uint32_t lastQualityLogMs;
    uint32_t lastJumpLogMs;
};

enum class GnssFixAction : uint8_t {
    IGNORE_STALE_META = 0, // Falta metadata fresca (ej. RMC antes del primer GGA)
    REJECT_QUALITY,
    PENDING_CONFIRM,
    REJECT_JUMP,
    ACCEPT,
    REANCHOR
};

struct GnssEvalResult {
    GnssFixAction action;
    bool useAlt;
    bool isAltJump;
    double distKm;
    double dtSec;
    double impliedKmh;
    float altDeltaM;
};

static GnssFilterState s_gnssFilter{};

static double gnssDistanceKm(double lat1, double lon1, double lat2, double lon2) {
    double dLat = radians(lat2 - lat1);
    double dLon = radians(lon2 - lon1);
    double a = sin(dLat / 2.0) * sin(dLat / 2.0) +
               cos(radians(lat1)) * cos(radians(lat2)) *
               sin(dLon / 2.0) * sin(dLon / 2.0);
    if (a < 0.0) a = 0.0;
    if (a > 1.0) a = 1.0;
    return 6371.0 * 2.0 * atan2(sqrt(a), sqrt(1.0 - a));
}

static bool advanceGnssCandidate(GnssCandidate& cand, double lat, double lon,
                                 bool hasAlt, float altM, uint32_t now) {
    bool restart = (cand.count == 0) ||
                   ((uint32_t)(now - cand.lastMs) > kGpsConfirmMaxGapMs) ||
                   (gnssDistanceKm(cand.lat, cand.lon, lat, lon) > kGpsConfirmDistKm) ||
                   (hasAlt && cand.hasAlt && fabsf(altM - cand.altM) > kGpsMaxAltJumpM);
    if (restart) {
        cand.lat = lat;
        cand.lon = lon;
        cand.altM = altM;
        cand.hasAlt = hasAlt;
        cand.lastMs = now;
        cand.count = 1U;
        return false;
    }

    if ((uint32_t)(now - cand.lastMs) < kGpsConfirmMinGapMs) {
        return false; // Misma epoca de 1 Hz (ej. par RMC + GGA)
    }

    cand.lat = lat;
    cand.lon = lon;
    cand.altM = altM;
    cand.hasAlt = hasAlt;
    cand.lastMs = now;
    if (cand.count < 255U) cand.count++;
    return (cand.count >= kGpsConfirmCount);
}

static GnssEvalResult evaluateGnssFix(GnssFilterState& st, uint32_t now,
                                      double cLat, double cLon, uint32_t locAgeMs,
                                      bool satsValid, uint32_t sats, uint32_t satsAgeMs,
                                      bool hdopValid, double hdop, uint32_t hdopAgeMs,
                                      bool altValid, float altM, uint32_t altAgeMs,
                                      bool gpsCurrentlyValid, double refLat, double refLon,
                                      uint32_t refFixMs) {
    GnssEvalResult res{};
    res.action = GnssFixAction::REJECT_QUALITY;

    if (!std::isfinite(cLat) || !std::isfinite(cLon) ||
        cLat < -90.0 || cLat > 90.0 || cLon < -180.0 || cLon > 180.0 ||
        (fabs(cLat) < 0.001 && fabs(cLon) < 0.001) ||
        locAgeMs > kGpsMaxDataAgeMs) {
        st.initCand.count = 0;
        st.jumpCand.count = 0;
        return res;
    }

    // Si RMC llego antes del primer GGA (metadata aun ausente/vencida), omitir sin reiniciar estado
    if (!satsValid || satsAgeMs > kGpsMaxMetaAgeMs ||
        !hdopValid || hdopAgeMs > kGpsMaxMetaAgeMs) {
        res.action = GnssFixAction::IGNORE_STALE_META;
        return res;
    }

    bool freshAlt = altValid && (altAgeMs <= kGpsMaxMetaAgeMs);
    if (freshAlt && (!std::isfinite(altM) || altM < kGpsMinAltM || altM > kGpsMaxAltM)) {
        st.initCand.count = 0;
        st.jumpCand.count = 0;
        return res;
    }
    res.useAlt = freshAlt;

    if (sats < kGpsMinSatellites || !std::isfinite(hdop) || hdop <= 0.0 || hdop > kGpsMaxHdop) {
        st.initCand.count = 0;
        st.jumpCand.count = 0;
        return res;
    }

    if (!gpsCurrentlyValid) {
        st.jumpCand.count = 0;
        if (advanceGnssCandidate(st.initCand, cLat, cLon, freshAlt, altM, now)) {
            st.initCand.count = 0;
            res.action = GnssFixAction::ACCEPT;
            return res;
        }
        res.action = GnssFixAction::PENDING_CONFIRM;
        return res;
    }

    double dKm = gnssDistanceKm(refLat, refLon, cLat, cLon);
    uint32_t dtMs = (uint32_t)(now - refFixMs);
    double dtSec = (dtMs >= 1000UL) ? ((double)dtMs / 1000.0) : 1.0;
    double impliedKmh = dKm / (dtSec / 3600.0);
    float altDeltaM = (freshAlt && st.hasAcceptedAlt) ? (altM - st.lastAcceptedAltM) : 0.0f;

    bool posJump = (dKm > kGpsJumpMinDistKm) && (impliedKmh > kGpsMaxSpeedKmh);
    bool altJump = freshAlt && st.hasAcceptedAlt &&
                   (dtMs <= kGpsAltJumpWindowMs) && (fabsf(altDeltaM) > kGpsMaxAltJumpM);

    res.distKm = dKm;
    res.dtSec = dtSec;
    res.impliedKmh = impliedKmh;
    res.altDeltaM = altDeltaM;
    res.isAltJump = (!posJump && altJump);

    if (posJump || altJump) {
        if (advanceGnssCandidate(st.jumpCand, cLat, cLon, freshAlt, altM, now)) {
            st.jumpCand.count = 0;
            res.action = GnssFixAction::REANCHOR;
            return res;
        }
        res.action = GnssFixAction::REJECT_JUMP;
        return res;
    }

    st.jumpCand.count = 0;
    res.action = GnssFixAction::ACCEPT;
    return res;
}

static void resetGnssFilterOnLoss(GnssFilterState& st) {
    st.initCand.count = 0;
    st.jumpCand.count = 0;
    st.hasAcceptedAlt = false;
    st.lastAcceptedAltM = 0.0f;
}

void resolveActivePosition() {
    bool useLive = false;
    bool useLast = false;
    bool useManual = false;

    bool hasManual = (fabs(sysState.manualLat) > 0.001 || fabs(sysState.manualLon) > 0.001);

    if (sysState.sosActive && sysState.gpsValid) {
        // Regla de seguridad: en SOS priorizar siempre GPS_LIVE real si hay fix valido
        useLive = true;
    } else if (sysState.positionMode == PositionMode::MANUAL_FIXED) {
        if (hasManual) useManual = true;
        else if (sysState.gpsValid) useLive = true;
        else if (sysState.hasLastGps) useLast = true;
    } else if (sysState.positionMode == PositionMode::LAST_GPS) {
        if (sysState.gpsValid) useLive = true;
        else if (sysState.hasLastGps) useLast = true;
    } else if (sysState.operatingMode == OperatingMode::FIXED) {
        // EST. FIJA + AUTO_PRIO: prefiere GPS_LIVE; sin fix usa MANUAL (y no LAST_GPS viejo)
        // para el fallback de 60 s en TransportManager::checkBeaconSchedule().
        if (sysState.gpsValid) useLive = true;
        else if (hasManual) useManual = true;
        else if (sysState.hasLastGps) useLast = true;
    } else {
        if (sysState.gpsValid) useLive = true;
        else if (sysState.hasLastGps) useLast = true;
        else if (hasManual) useManual = true;
    }

    if (useLive) {
        if (sysState.posSource != PositionSource::GPS_LIVE && sysState.hasLastGps) {
            sysState.lat = sysState.lastGpsLat;
            sysState.lon = sysState.lastGpsLon;
            sysState.altitudeM = sysState.lastGpsAltM;
        }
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

            if (fabs(cLat) <= 0.001 && fabs(cLon) <= 0.001) {
                vTaskDelay(pdMS_TO_TICKS(50));
                continue;
            }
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
            if (fabs(lat) > 0.001 || fabs(lon) > 0.001) {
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

    uiMgr.drawBootStatus(uiStr(sysState.uiLang).bootGpsAudio, 35, TFT_CYAN);
    sysState.gpsBaudRate = (sysState.gpsBaudMode == 1) ? 9600 : 38400;
    Serial1.begin(sysState.gpsBaudRate, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
    audioMgr.begin(&sysState);

    uiMgr.drawBootStatus(uiStr(sysState.uiLang).bootCheckingSd, 55, TFT_CYAN);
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
    DebugLog::logf(DebugCat::SYS, false, "SD: %s | Call: %s",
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

    uiMgr.drawBootStatus(sysState.sdMounted ? uiStr(sysState.uiLang).bootSdSynced : uiStr(sysState.uiLang).bootNoSd,
                         70, sysState.sdMounted ? TFT_GREEN : TFT_YELLOW);

    uiMgr.drawBootStatus(uiStr(sysState.uiLang).bootInitLora, 85, TFT_CYAN);
    bool loraOk = transportMgr.begin(spiMutex, &sharedSpi, &msgStore, &sysState, &configMgr);

    uiMgr.drawBootStatus(loraOk ? uiStr(sysState.uiLang).bootReady : uiStr(sysState.uiLang).bootLoraMissing,
                         100, loraOk ? TFT_GREEN : TFT_RED);
    delay(350);

    pinMode(TRACKBALL_CLICK, INPUT_PULLUP);
    Serial.println("[BOOT] TDeck-APRS iniciado correctamente");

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

            if (gps.satellites.isUpdated() && gps.satellites.isValid()) {
                uint32_t sVal = gps.satellites.value();
                sysState.satellites = (uint8_t)((sVal > 255U) ? 255U : sVal);
            }

            if (gps.location.isUpdated() && gps.location.isValid()) {
                uint32_t gpsNow = millis();
                double cLat = gps.location.lat();
                double cLon = gps.location.lng();
                uint32_t locAgeMs = gps.location.age();
                bool satsValid = gps.satellites.isValid();
                uint32_t satsVal = satsValid ? gps.satellites.value() : 0U;
                uint32_t satsAgeMs = gps.satellites.age();
                bool hdopValid = gps.hdop.isValid();
                double hdopVal = hdopValid ? gps.hdop.hdop() : 99.9;
                uint32_t hdopAgeMs = gps.hdop.age();
                bool altValid = gps.altitude.isValid();
                float altVal = altValid ? (float)gps.altitude.meters() : 0.0f;
                uint32_t altAgeMs = gps.altitude.age();

                double refLat = sysState.hasLastGps ? sysState.lastGpsLat : sysState.lat;
                double refLon = sysState.hasLastGps ? sysState.lastGpsLon : sysState.lon;
                GnssEvalResult ev = evaluateGnssFix(
                    s_gnssFilter, gpsNow,
                    cLat, cLon, locAgeMs,
                    satsValid, satsVal, satsAgeMs,
                    hdopValid, hdopVal, hdopAgeMs,
                    altValid, altVal, altAgeMs,
                    sysState.gpsValid, refLat, refLon, sysState.lastGpsFixMs);

                if (ev.action == GnssFixAction::ACCEPT || ev.action == GnssFixAction::REANCHOR) {
                    sysState.gpsValid = true;
                    sysState.lastGpsFixMs = gpsNow;
                    sysState.lat = cLat;
                    sysState.lon = cLon;
                    if (ev.useAlt) {
                        sysState.altitudeM = altVal;
                        s_gnssFilter.hasAcceptedAlt = true;
                        s_gnssFilter.lastAcceptedAltM = altVal;
                    }
                    static uint8_t s_highSpeedStreak = 0;
                    static uint32_t s_lastSpeedEpochMs = 0;
                    bool speedFresh = gps.speed.isValid() && gps.speed.age() <= kGpsMaxMetaAgeMs;
                    float sp = speedFresh ? (float)gps.speed.kmph() : 0.0f;
                    if (!speedFresh || !std::isfinite(sp) || sp < 2.0f) {
                        s_highSpeedStreak = 0;
                        sysState.speedKmh = 0.0f;
                    } else if (sp >= 4.0f) {
                        if (s_highSpeedStreak == 0 || (uint32_t)(gpsNow - s_lastSpeedEpochMs) > 6000UL) {
                            s_highSpeedStreak = 1;
                            s_lastSpeedEpochMs = gpsNow;
                        } else if ((uint32_t)(gpsNow - s_lastSpeedEpochMs) >= 700UL) {
                            if (s_highSpeedStreak < 255U) s_highSpeedStreak++;
                            s_lastSpeedEpochMs = gpsNow;
                        }
                        double stepKm = sysState.hasLastGps ? gnssDistanceKm(sysState.lastGpsLat, sysState.lastGpsLon, cLat, cLon) : 0.0;
                        sysState.speedKmh = (s_highSpeedStreak >= 2 || stepKm >= 0.018) ? sp : 0.0f;
                    } else {
                        s_highSpeedStreak = 0;
                        sysState.speedKmh = sp;
                    }
                    if (gps.course.isValid() && gps.course.age() <= kGpsMaxMetaAgeMs) {
                        sysState.courseDeg = (float)gps.course.deg();
                        if (sysState.speedKmh >= 4.0f) {
                            sysState.lastValidHeading = sysState.courseDeg;
                        }
                    }
                    sysState.satellites = (uint8_t)((satsVal > 255U) ? 255U : satsVal);

                    if (ev.action == GnssFixAction::REANCHOR) {
                        DebugLog::logf(DebugCat::GPS, false, "FIX reancla %.4f,%.4f S:%u H:%.1f A:%.0fm",
                                       sysState.lat, sysState.lon, (unsigned)sysState.satellites,
                                       hdopVal, sysState.altitudeM);
                    } else if (!gpsFixLogged) {
                        gpsFixLogged = true;
                        DebugLog::logf(DebugCat::GPS, false, "FIX %.4f,%.4f S:%u H:%.1f A:%.0fm",
                                       sysState.lat, sysState.lon, (unsigned)sysState.satellites,
                                       hdopVal, sysState.altitudeM);
                    }

                    sysState.hasLastGps = true;
                    sysState.lastGpsLat = sysState.lat;
                    sysState.lastGpsLon = sysState.lon;
                    sysState.lastGpsAltM = sysState.altitudeM;
                    if (lastGpsNvsSaveMs == 0 || (gpsNow - lastGpsNvsSaveMs > 300000UL)) {
                        lastGpsNvsSaveMs = (gpsNow == 0) ? 1UL : gpsNow;
                        configMgr.save(sysState);
                    }
                } else if (ev.action == GnssFixAction::REJECT_QUALITY) {
                    if (s_gnssFilter.lastQualityLogMs == 0 ||
                        (gpsNow - s_gnssFilter.lastQualityLogMs >= kGpsQualityLogCooldownMs)) {
                        s_gnssFilter.lastQualityLogMs = (gpsNow == 0) ? 1UL : gpsNow;
                        DebugLog::logf(DebugCat::GPS, false, "FIX omit S:%u H:%.1f A:%.0fm",
                                       (unsigned)satsVal, hdopVal, altVal);
                    }
                } else if (ev.action == GnssFixAction::REJECT_JUMP) {
                    if (s_gnssFilter.lastJumpLogMs == 0 ||
                        (gpsNow - s_gnssFilter.lastJumpLogMs >= kGpsJumpLogCooldownMs)) {
                        s_gnssFilter.lastJumpLogMs = (gpsNow == 0) ? 1UL : gpsNow;
                        if (ev.isAltJump) {
                            DebugLog::logf(DebugCat::GPS, false, "FIX omit alt %+.0fm/%.0fs",
                                           ev.altDeltaM, ev.dtSec);
                        } else {
                            DebugLog::logf(DebugCat::GPS, false, "FIX omit salto %.1fkm/%.0fs (%.0fkm/h)",
                                           ev.distKm, ev.dtSec, ev.impliedKmh);
                        }
                    }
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

                if (gps.time.age() <= 2000UL && gps.date.age() <= 2000UL) {
                    static uint32_t lastGpsRtcSyncMs = 0;
                    static bool gpsRtcLogged = false;
                    uint32_t rtcNowMs = millis();
                    time_t gpsEpoch = 0;
                    if (gpsCivilToUtcEpoch(gps.date.year(), gps.date.month(), gps.date.day(),
                                           lastUtcHour, lastUtcMin, gps.time.second(), gpsEpoch)) {
                        time_t sysEpoch = time(nullptr);
                        bool clockUnset = (sysEpoch < 1700000000L);
                        int64_t drift = (int64_t)gpsEpoch - (int64_t)sysEpoch;
                        if (clockUnset ||
                            ((lastGpsRtcSyncMs == 0 || (rtcNowMs - lastGpsRtcSyncMs >= 300000UL)) &&
                             (drift > 2 || drift < -2))) {
                            struct timeval tv{};
                            tv.tv_sec = gpsEpoch;
                            tv.tv_usec = 0;
                            settimeofday(&tv, nullptr);
                            lastGpsRtcSyncMs = (rtcNowMs == 0) ? 1UL : rtcNowMs;
                            if (!gpsRtcLogged) {
                                gpsRtcLogged = true;
                                DebugLog::logf(DebugCat::GPS, false, "RTC sync GPS %04d-%02d-%02d %02d:%02dZ",
                                               gps.date.year(), gps.date.month(), gps.date.day(),
                                               lastUtcHour, lastUtcMin);
                            }
                        }
                    }
                }
            }
        }
    }

    uint32_t loopNow = millis();
    if (sysState.gpsValid && (loopNow - sysState.lastGpsFixMs > 5000UL)) {
        sysState.gpsValid = false;
        sysState.speedKmh = 0.0f;
        resetGnssFilterOnLoss(s_gnssFilter);
        if (loopNow - sysState.lastNmeaMs > 5000UL) {
            sysState.satellites = 0;
        }
        if (gpsFixLogged) {
            gpsFixLogged = false;
            DebugLog::log(DebugCat::GPS, true, "FIX perdido");
        }
    } else if (!sysState.gpsValid && (loopNow - sysState.lastNmeaMs > 5000UL)) {
        sysState.satellites = 0;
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
        uint32_t batNowMs = millis();
        bool recentTx = (sysState.txAnimKind != 0) && ((int32_t)(sysState.txAnimUntilMs + 1000UL - batNowMs) > 0);
        if (batFilteredMv == 0) {
            batFilteredMv = mvRaw;
            sysState.externalPower = (mvRaw >= 4160U);
        } else {
            sysState.externalPower = prevExt ? (mvRaw >= 4120U) : (mvRaw >= 4160U);
            if (prevExt != sysState.externalPower) {
                batFilteredMv = mvRaw;
            } else if (!recentTx) {
                uint32_t clampedRaw = mvRaw;
                if (mvRaw + 40U < batFilteredMv) clampedRaw = batFilteredMv - 40U;
                batFilteredMv = (batFilteredMv * 16U + clampedRaw * 4U + 10U) / 20U;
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