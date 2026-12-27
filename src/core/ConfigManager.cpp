#include "ConfigManager.h"
#include "defaults.h"
#include <Preferences.h>
#include <SD.h>
#include <cstring>
#include <cctype>
#include <cmath>

static_assert(ConfigManager::kAprsPathCount == 2,
              "Actualiza kAprsPathCount a 2 en src/core/ConfigManager.h");

static Preferences prefs;

static const float kLoRaFreqValues[ConfigManager::kLoRaFreqCount] = {
    433.775f,
    433.900f,
    432.500f,
    434.855f
};

static const char* kLoRaFreqLabels[ConfigManager::kLoRaFreqCount] = {
    "433.775 R1/R2/R3",
    "433.900 R1/Alt1",
    "432.500 UHF Alt",
    "434.855 UHF Alt2"
};

static const int8_t kLoRaPowerValues[ConfigManager::kLoRaPowerCount] = {
    10,
    14,
    17,
    22
};

static const char* kLoRaPowerLabels[ConfigManager::kLoRaPowerCount] = {
    "10 dBm (Eco)",
    "14 dBm (Medio)",
    "17 dBm (Alto)",
    "22 dBm (Max)"
};

static const char* kAprsPathValues[ConfigManager::kAprsPathCount] = {
    DEFAULT_APRS_PATH,      // 0: WIDE1-1 (estandar)
    DEFAULT_APRS_SOS_PATH   // 1: WIDE1-1,WIDE2-1 (rural / montana)
};

static const char* kAprsPathLabels[ConfigManager::kAprsPathCount] = {
    "WIDE1-1 (Std)",
    "1-1, 2-1 (Rural)"
};

static const char* kAprsIsServers[ConfigManager::kAprsServerCount] = {
    "rotate.aprs2.net",
    "southamerica.aprs2.net",
    "noam.aprs2.net",
    "euro.aprs2.net"
};

float ConfigManager::getLoRaFreqMhz(uint8_t idx) {
    return kLoRaFreqValues[idx % kLoRaFreqCount];
}

const char* ConfigManager::getLoRaFreqLabel(uint8_t idx) {
    return kLoRaFreqLabels[idx % kLoRaFreqCount];
}

int8_t ConfigManager::getLoRaPowerDbm(uint8_t idx) {
    return kLoRaPowerValues[idx % kLoRaPowerCount];
}

const char* ConfigManager::getLoRaPowerLabel(uint8_t idx) {
    return kLoRaPowerLabels[idx % kLoRaPowerCount];
}

const char* ConfigManager::getAprsPath(uint8_t idx) {
    return (idx < kAprsPathCount) ? kAprsPathValues[idx] : kAprsPathValues[DEFAULT_APRS_PATH_IDX];
}

const char* ConfigManager::getAprsPathLabel(uint8_t idx) {
    return (idx < kAprsPathCount) ? kAprsPathLabels[idx] : kAprsPathLabels[DEFAULT_APRS_PATH_IDX];
}

const char* ConfigManager::getAprsIsServer(uint8_t idx) {
    return kAprsIsServers[idx % kAprsServerCount];
}

uint8_t ConfigManager::getMaxCommentLen(uint8_t beaconFieldsMask) {
    uint8_t opt = 0;
    if (beaconFieldsMask & BCN_FLD_COURSE_SPEED) opt += 7;
    if (beaconFieldsMask & BCN_FLD_ALTITUDE)     opt += 9;
    if (beaconFieldsMask & BCN_FLD_POS_TAG)      opt += 9;
    if (beaconFieldsMask & BCN_FLD_BATTERY)      opt += 6;
    int budget = (int)MAX_BEACON_INFO_BUDGET - 21 - (int)opt;
    if (budget < 20) budget = 20;
    if (budget > (int)MAX_BEACON_COMMENT_CAP) budget = (int)MAX_BEACON_COMMENT_CAP;
    return (uint8_t)budget;
}

static void sanitizeCallsign(const char* in, char* out, size_t maxLen) {
    if (!out || maxLen == 0) return;
    if (!in) {
        out[0] = '\0';
        return;
    }
    size_t j = 0;
    bool seenDash = false;
    for (size_t i = 0; in[i] != '\0' && j + 1 < maxLen; i++) {
        unsigned char c = (unsigned char)in[i];
        if (isalnum(c)) {
            out[j++] = (char)toupper(c);
        } else if (c == '-' && j > 0 && !seenDash) {
            out[j++] = '-';
            seenDash = true;
        }
        // Espacios u otros simbolos invalidos se descartan
    }
    while (j > 0 && out[j - 1] == '-') {
        j--;
    }
    out[j] = '\0';
}

static void trimInPlace(char* str) {
    if (!str) return;
    size_t len = strlen(str);
    size_t start = 0;
    while (start < len && isspace((unsigned char)str[start])) start++;
    size_t end = len;
    while (end > start && isspace((unsigned char)str[end - 1])) end--;
    if (start > 0 && end > start) {
        memmove(str, str + start, end - start);
    }
    str[end - start] = '\0';
}

bool ConfigManager::isUnconfiguredCallsign(const SystemState& state) {
    char clean[12];
    sanitizeCallsign(state.baseCallsign, clean, sizeof(clean));
    return (strlen(clean) < 3) ||
           (strncasecmp(clean, "N0CALL", 6) == 0);
}

uint16_t ConfigManager::computeAprsPasscode(const char* callsign) {
    char base[12];
    int j = 0;
    if (!callsign) return 0;
    for (int i = 0; callsign[i] != '\0' && callsign[i] != '-' && j < 10; i++) {
        unsigned char c = (unsigned char)callsign[i];
        if (isalnum(c)) {
            base[j++] = (char)toupper(c);
        }
    }
    base[j] = '\0';

    uint16_t hash = 0x73e2;
    for (int i = 0; i < j; i += 2) {
        hash ^= ((uint16_t)base[i] << 8);
        if (i + 1 < j) {
            hash ^= (uint16_t)base[i + 1];
        }
    }
    return hash & 0x7FFF;
}

void ConfigManager::latLonToMaidenhead(double lat, double lon, char* out7) {
    double adjLon = constrain(lon, -179.9999, 179.9999) + 180.0;
    double adjLat = constrain(lat, -89.9999, 89.9999) + 90.0;
    out7[0] = 'A' + (int)(adjLon / 20.0);
    out7[1] = 'A' + (int)(adjLat / 10.0);
    out7[2] = '0' + (int)(fmod(adjLon, 20.0) / 2.0);
    out7[3] = '0' + (int)(fmod(adjLat, 10.0));
    out7[4] = 'a' + (int)((adjLon - floor(adjLon / 2.0) * 2.0) * 12.0);
    out7[5] = 'a' + (int)((adjLat - floor(adjLat)) * 24.0);
    out7[6] = '\0';
}

bool ConfigManager::maidenheadToLatLon(const char* grid, double& outLat, double& outLon) {
    if (!grid) return false;
    size_t len = strlen(grid);
    if (len != 4 && len != 6) return false;

    char c0 = (char)toupper((unsigned char)grid[0]);
    char c1 = (char)toupper((unsigned char)grid[1]);
    char c2 = grid[2];
    char c3 = grid[3];
    if (c0 < 'A' || c0 > 'R' || c1 < 'A' || c1 > 'R') return false;
    if (c2 < '0' || c2 > '9' || c3 < '0' || c3 > '9') return false;

    double lon = (c0 - 'A') * 20.0 + (c2 - '0') * 2.0;
    double lat = (c1 - 'A') * 10.0 + (c3 - '0') * 1.0;

    if (len == 6) {
        char c4 = (char)toupper((unsigned char)grid[4]);
        char c5 = (char)toupper((unsigned char)grid[5]);
        if (c4 < 'A' || c4 > 'X' || c5 < 'A' || c5 > 'X') return false;
        lon += (c4 - 'A') * (2.0 / 24.0) + (1.0 / 24.0);
        lat += (c5 - 'A') * (1.0 / 24.0) + (1.0 / 48.0);
    } else {
        lon += 1.0;
        lat += 0.5;
    }

    outLon = lon - 180.0;
    outLat = lat - 90.0;
    return true;
}

void ConfigManager::applyOperatingMode(SystemState& state) {
    uint8_t mIdx = (uint8_t)state.operatingMode;
    if (mIdx > 3) mIdx = 0;

    state.activeSymbol = state.sosActive ? '!' : state.modeSymbols[mIdx];

    char cleanBase[12];
    sanitizeCallsign(state.baseCallsign, cleanBase, sizeof(cleanBase));
    if (cleanBase[0] != '\0') {
        strncpy(state.baseCallsign, cleanBase, sizeof(state.baseCallsign) - 1);
        state.baseCallsign[sizeof(state.baseCallsign) - 1] = '\0';
    }

    if (!state.autoSsidByMode) {
        strncpy(state.activeCallsign, state.baseCallsign, sizeof(state.activeCallsign) - 1);
        state.activeCallsign[sizeof(state.activeCallsign) - 1] = '\0';
    } else {
        char root[12];
        strncpy(root, state.baseCallsign, sizeof(root) - 1);
        root[sizeof(root) - 1] = '\0';
        char* dash = strchr(root, '-');
        if (dash) *dash = '\0';

        uint8_t ssid = state.modeSsids[mIdx];
        if (ssid > 15) ssid = 15;
        if (ssid == 0) {
            strncpy(state.activeCallsign, root, sizeof(state.activeCallsign) - 1);
            state.activeCallsign[sizeof(state.activeCallsign) - 1] = '\0';
        } else {
            snprintf(state.activeCallsign, sizeof(state.activeCallsign), "%s-%u", root, (unsigned)ssid);
        }
    }

    state.aprsPasscode = computeAprsPasscode(state.activeCallsign);
}

void ConfigManager::bindSd(SemaphoreHandle_t spiMutex, bool sdMounted) {
    _spiMutex = spiMutex;
    _sdMounted = sdMounted;
}

void ConfigManager::load(SystemState& state) {
    prefs.begin("3eap_deck", true);

    uint8_t rawTmode       = prefs.getUChar("tmode", (uint8_t)TransportMode::AUTO_HYBRID);
    state.transportMode    = (rawTmode <= 3) ? (TransportMode)rawTmode : TransportMode::AUTO_HYBRID;
    uint8_t rawOpMode      = prefs.getUChar("op_mode", (uint8_t)OperatingMode::WALK);
    uint8_t rawPosMode     = prefs.getUChar("pos_mode", (uint8_t)PositionMode::AUTO_PRIO);
    uint8_t rawSndMode     = prefs.getUChar("snd_al", (uint8_t)SoundAlertMode::ALL);
    state.operatingMode    = (rawOpMode <= 3) ? (OperatingMode)rawOpMode : OperatingMode::WALK;
    state.positionMode     = (rawPosMode <= 2) ? (PositionMode)rawPosMode : PositionMode::AUTO_PRIO;
    state.posAmbiguity     = min((uint8_t)3, prefs.getUChar("pos_amb", DEFAULT_POS_AMBIGUITY));
    state.soundAlertMode   = (rawSndMode <= 2) ? (SoundAlertMode)rawSndMode : SoundAlertMode::ALL;
    uint8_t rawMapLayer    = prefs.getUChar("map_lyr", (uint8_t)MapLayer::OSM);
    state.mapLayer         = (rawMapLayer < (uint8_t)MapLayer::COUNT) ? (MapLayer)rawMapLayer : MapLayer::OSM;
    state.loraEnabled      = prefs.getBool("lora_on", true);
    state.wifiEnabled      = prefs.getBool("wifi_on", true);
    state.smartBeaconing   = prefs.getBool("smart_bcn", true);
    state.autoSsidByMode   = prefs.getBool("auto_ssid", false);
    state.screenTimeoutSec = prefs.getUChar("scr_to", 60);
    state.screenBrightness = prefs.getUChar("scr_br", 80);
    state.gpsBaudMode      = prefs.getUChar("gps_bm", 0);
    if (state.gpsBaudMode > 2) state.gpsBaudMode = 0;
    state.utcOffsetHours   = prefs.getChar("utc_off", LOCAL_UTC_OFFSET_HOURS);

    state.loraFreqIdx      = prefs.getUChar("l_freq", 0) % kLoRaFreqCount;
    state.loraRegionIdx    = min((uint8_t)3, prefs.getUChar("l_reg", DEFAULT_LORA_REGION_IDX));
    float rawCustomFreq    = prefs.getFloat("l_cfreq", DEFAULT_LORA_CUSTOM_FREQ_MHZ);
    state.loraCustomFreqMhz = (std::isfinite(rawCustomFreq) && rawCustomFreq >= 420.0f && rawCustomFreq <= 450.0f)
                                  ? rawCustomFreq : DEFAULT_LORA_CUSTOM_FREQ_MHZ;
    state.uiLang           = min((uint8_t)1, prefs.getUChar("ui_lang", DEFAULT_UI_LANG));
    state.beaconFieldsMask = prefs.getUChar("bcn_msk", DEFAULT_BEACON_FIELDS_MASK) & 0x0F;
    uint8_t rawEvN         = prefs.getUChar("bcn_evn", DEFAULT_BEACON_CMT_EVERY_N);
    state.beaconCommentEveryN = (rawEvN >= 1 && rawEvN <= kBeaconEveryNMax) ? rawEvN : DEFAULT_BEACON_CMT_EVERY_N;
    state.loraPowerIdx     = prefs.getUChar("l_pwr", 0) % kLoRaPowerCount;

    uint8_t rawPath        = prefs.getUChar("a_path", DEFAULT_APRS_PATH_IDX);
    state.aprsPathIdx      = (rawPath < kAprsPathCount) ? rawPath : DEFAULT_APRS_PATH_IDX;

    state.aprsIsServerIdx  = prefs.getUChar("a_srv", 0) % kAprsServerCount;

    state.modeSymbols[0]   = (char)prefs.getUChar("sym_wlk", (uint8_t)'[');
    state.modeSymbols[1]   = (char)prefs.getUChar("sym_bik", (uint8_t)'b');
    state.modeSymbols[2]   = (char)prefs.getUChar("sym_drv", (uint8_t)'>');
    state.modeSymbols[3]   = (char)prefs.getUChar("sym_fix", (uint8_t)'-');

    state.modeSsids[0]     = min((uint8_t)15, prefs.getUChar("ssid_wlk", 7));
    state.modeSsids[1]     = min((uint8_t)15, prefs.getUChar("ssid_bik", 8));
    state.modeSsids[2]     = min((uint8_t)15, prefs.getUChar("ssid_drv", 9));
    state.modeSsids[3]     = min((uint8_t)15, prefs.getUChar("ssid_fix", 10));

    state.manualLat        = prefs.getDouble("man_lat", DEFAULT_MANUAL_LAT);
    state.manualLon        = prefs.getDouble("man_lon", DEFAULT_MANUAL_LON);
    state.manualAltM       = prefs.getFloat("man_alt", DEFAULT_MANUAL_ALT_M);
    if (fabs(state.manualLat) > 0.001 || fabs(state.manualLon) > 0.001) {
        latLonToMaidenhead(state.manualLat, state.manualLon, state.manualGrid);
    } else {
        state.manualGrid[0] = '\0';
    }

    state.hasLastGps       = prefs.getBool("has_lgps", false);
    state.lastGpsLat       = prefs.getDouble("lgps_lat", state.manualLat);
    state.lastGpsLon       = prefs.getDouble("lgps_lon", state.manualLon);
    state.lastGpsAltM      = prefs.getFloat("lgps_alt", state.manualAltM);

    String call = prefs.getString("callsign", DEFAULT_CALLSIGN);
    sanitizeCallsign(call.c_str(), state.baseCallsign, sizeof(state.baseCallsign));
    if (state.baseCallsign[0] == '\0') {
        sanitizeCallsign(DEFAULT_CALLSIGN, state.baseCallsign, sizeof(state.baseCallsign));
    }

    String cmt = prefs.getString("comment", DEFAULT_APRS_COMMENT);
    cmt.trim();
    if (cmt.length() == 0) cmt = DEFAULT_APRS_COMMENT;
    strncpy(state.aprsComment, cmt.c_str(), sizeof(state.aprsComment) - 1);
    state.aprsComment[sizeof(state.aprsComment) - 1] = '\0';

    String mkey = prefs.getString("map_key", "");
    mkey.trim();
    strncpy(state.mapApiKey, mkey.c_str(), sizeof(state.mapApiKey) - 1);
    state.mapApiKey[sizeof(state.mapApiKey) - 1] = '\0';

    String w1s = prefs.getString("w1_ssid", "");
    String w1p = prefs.getString("w1_pass", "");
    String w2s = prefs.getString("w2_ssid", "");
    String w2p = prefs.getString("w2_pass", "");
    String w3s = prefs.getString("w3_ssid", "");
    String w3p = prefs.getString("w3_pass", "");

    strncpy(state.wifiSsids[0], w1s.c_str(), 32); state.wifiSsids[0][32] = '\0';
    strncpy(state.wifiPasses[0], w1p.c_str(), 32); state.wifiPasses[0][32] = '\0';
    strncpy(state.wifiSsids[1], w2s.c_str(), 32); state.wifiSsids[1][32] = '\0';
    strncpy(state.wifiPasses[1], w2p.c_str(), 32); state.wifiPasses[1][32] = '\0';
    strncpy(state.wifiSsids[2], w3s.c_str(), 32); state.wifiSsids[2][32] = '\0';
    strncpy(state.wifiPasses[2], w3p.c_str(), 32); state.wifiPasses[2][32] = '\0';

    prefs.end();
    applyOperatingMode(state);
}

void ConfigManager::save(const SystemState& state) {
    prefs.begin("3eap_deck", false);

    uint8_t safePath = (state.aprsPathIdx < kAprsPathCount) ? state.aprsPathIdx : DEFAULT_APRS_PATH_IDX;

    prefs.putUChar("tmode", (uint8_t)state.transportMode);
    prefs.putUChar("op_mode", (uint8_t)state.operatingMode);
    prefs.putUChar("pos_mode", (uint8_t)state.positionMode);
    prefs.putUChar("pos_amb", min((uint8_t)3, state.posAmbiguity));
    prefs.putUChar("snd_al", (uint8_t)state.soundAlertMode);
    prefs.putUChar("map_lyr", (uint8_t)state.mapLayer);
    prefs.putBool("lora_on", state.loraEnabled);
    prefs.putBool("wifi_on", state.wifiEnabled);
    prefs.putBool("smart_bcn", state.smartBeaconing);
    prefs.putBool("auto_ssid", state.autoSsidByMode);
    prefs.putUChar("scr_to", state.screenTimeoutSec);
    prefs.putUChar("scr_br", state.screenBrightness);
    prefs.putUChar("gps_bm", (state.gpsBaudMode <= 2) ? state.gpsBaudMode : 0);
    prefs.putChar("utc_off", state.utcOffsetHours);

    prefs.putUChar("l_freq", state.loraFreqIdx % kLoRaFreqCount);
    prefs.putUChar("l_reg", min((uint8_t)3, state.loraRegionIdx));
    float safeCfreq = (std::isfinite(state.loraCustomFreqMhz) && state.loraCustomFreqMhz >= 420.0f && state.loraCustomFreqMhz <= 450.0f)
                          ? state.loraCustomFreqMhz : DEFAULT_LORA_CUSTOM_FREQ_MHZ;
    prefs.putFloat("l_cfreq", safeCfreq);
    prefs.putUChar("ui_lang", min((uint8_t)1, state.uiLang));
    prefs.putUChar("bcn_msk", state.beaconFieldsMask & 0x0F);
    uint8_t safeEvN = (state.beaconCommentEveryN >= 1 && state.beaconCommentEveryN <= kBeaconEveryNMax)
                          ? state.beaconCommentEveryN : DEFAULT_BEACON_CMT_EVERY_N;
    prefs.putUChar("bcn_evn", safeEvN);
    prefs.putUChar("l_pwr", state.loraPowerIdx % kLoRaPowerCount);
    prefs.putUChar("a_path", safePath);
    prefs.putUChar("a_srv", state.aprsIsServerIdx % kAprsServerCount);

    prefs.putUChar("sym_wlk", (uint8_t)state.modeSymbols[0]);
    prefs.putUChar("sym_bik", (uint8_t)state.modeSymbols[1]);
    prefs.putUChar("sym_drv", (uint8_t)state.modeSymbols[2]);
    prefs.putUChar("sym_fix", (uint8_t)state.modeSymbols[3]);

    prefs.putUChar("ssid_wlk", min((uint8_t)15, state.modeSsids[0]));
    prefs.putUChar("ssid_bik", min((uint8_t)15, state.modeSsids[1]));
    prefs.putUChar("ssid_drv", min((uint8_t)15, state.modeSsids[2]));
    prefs.putUChar("ssid_fix", min((uint8_t)15, state.modeSsids[3]));

    prefs.putDouble("man_lat", state.manualLat);
    prefs.putDouble("man_lon", state.manualLon);
    prefs.putFloat("man_alt", state.manualAltM);

    prefs.putBool("has_lgps", state.hasLastGps);
    prefs.putDouble("lgps_lat", state.lastGpsLat);
    prefs.putDouble("lgps_lon", state.lastGpsLon);
    prefs.putFloat("lgps_alt", state.lastGpsAltM);

    prefs.putString("callsign", state.baseCallsign);
    prefs.putString("comment", state.aprsComment);
    prefs.putString("map_key", state.mapApiKey);

    prefs.putString("w1_ssid", state.wifiSsids[0]);
    prefs.putString("w1_pass", state.wifiPasses[0]);
    prefs.putString("w2_ssid", state.wifiSsids[1]);
    prefs.putString("w2_pass", state.wifiPasses[1]);
    prefs.putString("w3_ssid", state.wifiSsids[2]);
    prefs.putString("w3_pass", state.wifiPasses[2]);

    prefs.end();

    // Respaldo automático en MicroSD para sobrevivir reflasheos o cambios de equipo
    if (_sdMounted) {
        exportToSd(state);
    }
}

void ConfigManager::writeJsonEscaped(Print& out, const char* str) {
    out.print('"');
    for (size_t i = 0; str[i] != '\0'; i++) {
        char c = str[i];
        if (c == '"' || c == '\\') {
            out.print('\\');
            out.print(c);
        } else if (c >= 32) {
            out.print(c);
        }
    }
    out.print('"');
}

bool ConfigManager::exportToSd(const SystemState& state) {
    if (!_sdMounted || !_spiMutex) return false;
    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(500)) != pdTRUE) return false;

    if (!SD.exists("/config")) {
        SD.mkdir("/config");
    }

    uint8_t safePath = (state.aprsPathIdx < kAprsPathCount) ? state.aprsPathIdx : DEFAULT_APRS_PATH_IDX;
    const char* tmpPath = "/config/tdeck.json.tmp";
    const char* dstPath = "/config/tdeck.json";
    if (SD.exists(tmpPath)) SD.remove(tmpPath);

    File f = SD.open(tmpPath, FILE_WRITE);
    bool ok = false;
    if (f) {
        f.clearWriteError();
        f.println("{");
        f.println("  \"importFromWeb\": false,");
        f.print("  \"callsign\": "); writeJsonEscaped(f, state.baseCallsign); f.println(",");
        f.printf("  \"autoSsidByMode\": %s,\n", state.autoSsidByMode ? "true" : "false");
        f.printf("  \"ssidWalk\": %u,\n", (unsigned)min((uint8_t)15, state.modeSsids[0]));
        f.printf("  \"ssidBike\": %u,\n", (unsigned)min((uint8_t)15, state.modeSsids[1]));
        f.printf("  \"ssidDrive\": %u,\n", (unsigned)min((uint8_t)15, state.modeSsids[2]));
        f.printf("  \"ssidFixed\": %u,\n", (unsigned)min((uint8_t)15, state.modeSsids[3]));
        f.print("  \"comment\": "); writeJsonEscaped(f, state.aprsComment); f.println(",");
        f.printf("  \"positionMode\": %u,\n", (unsigned)state.positionMode);
        f.printf("  \"posAmbiguity\": %u,\n", (unsigned)min((uint8_t)3, state.posAmbiguity));
        f.printf("  \"manualLat\": %.6f,\n", state.manualLat);
        f.printf("  \"manualLon\": %.6f,\n", state.manualLon);
        f.printf("  \"manualAltM\": %.1f,\n", state.manualAltM);
        f.print("  \"manualGrid\": "); writeJsonEscaped(f, state.manualGrid); f.println(",");
        f.printf("  \"transportMode\": %u,\n", (unsigned)state.transportMode);
        f.printf("  \"loraRegionIdx\": %u,\n", (unsigned)min((uint8_t)3, state.loraRegionIdx));
        f.printf("  \"loraFreqIdx\": %u,\n", (unsigned)state.loraFreqIdx);
        f.printf("  \"loraCustomFreqMhz\": %.3f,\n",
                 (std::isfinite(state.loraCustomFreqMhz) && state.loraCustomFreqMhz >= 420.0f && state.loraCustomFreqMhz <= 450.0f)
                     ? state.loraCustomFreqMhz : DEFAULT_LORA_CUSTOM_FREQ_MHZ);
        f.printf("  \"uiLang\": %u,\n", (unsigned)min((uint8_t)1, state.uiLang));
        f.printf("  \"beaconFieldsMask\": %u,\n", (unsigned)(state.beaconFieldsMask & 0x0F));
        f.printf("  \"beaconCommentEveryN\": %u,\n",
                 (unsigned)((state.beaconCommentEveryN >= 1 && state.beaconCommentEveryN <= kBeaconEveryNMax)
                                ? state.beaconCommentEveryN : DEFAULT_BEACON_CMT_EVERY_N));
        f.printf("  \"loraPowerIdx\": %u,\n", (unsigned)state.loraPowerIdx);
        f.printf("  \"aprsPathIdx\": %u,\n", (unsigned)safePath);
        f.printf("  \"aprsIsServerIdx\": %u,\n", (unsigned)state.aprsIsServerIdx);
        f.printf("  \"smartBeaconing\": %s,\n", state.smartBeaconing ? "true" : "false");
        f.printf("  \"soundAlertMode\": %u,\n", (unsigned)state.soundAlertMode);
        f.printf("  \"screenTimeoutSec\": %u,\n", (unsigned)state.screenTimeoutSec);
        f.printf("  \"screenBrightness\": %u,\n", (unsigned)state.screenBrightness);
        f.printf("  \"gpsBaudMode\": %u,\n", (unsigned)state.gpsBaudMode);
        f.printf("  \"utcOffsetHours\": %d,\n", (int)state.utcOffsetHours);
        f.printf("  \"mapLayer\": %u,\n", (unsigned)state.mapLayer);
        f.print("  \"mapApiKey\": "); writeJsonEscaped(f, state.mapApiKey); f.println(",");
        f.print("  \"wifi1Ssid\": "); writeJsonEscaped(f, state.wifiSsids[0]); f.println(",");
        f.print("  \"wifi1Pass\": "); writeJsonEscaped(f, state.wifiPasses[0]); f.println(",");
        f.print("  \"wifi2Ssid\": "); writeJsonEscaped(f, state.wifiSsids[1]); f.println(",");
        f.print("  \"wifi2Pass\": "); writeJsonEscaped(f, state.wifiPasses[1]); f.println(",");
        f.print("  \"wifi3Ssid\": "); writeJsonEscaped(f, state.wifiSsids[2]); f.println(",");
        f.print("  \"wifi3Pass\": "); writeJsonEscaped(f, state.wifiPasses[2]); f.println();
        f.println("}");
        f.flush();
        bool writeOk = (f.getWriteError() == 0 && f.size() > 50);
        f.close();
        if (writeOk) {
            if (SD.exists(dstPath)) SD.remove(dstPath);
            ok = SD.rename(tmpPath, dstPath);
        }
        if (!ok) {
            if (SD.exists(tmpPath)) SD.remove(tmpPath);
        }
    }

    xSemaphoreGive(_spiMutex);
    return ok;
}

bool ConfigManager::parseJsonString(const String& json, const char* key, char* out, size_t maxLen) {
    String pat = String("\"") + key + "\"";
    int kPos = json.indexOf(pat);
    if (kPos < 0) return false;
    int colon = json.indexOf(':', kPos + pat.length());
    if (colon < 0) return false;
    int q1 = json.indexOf('"', colon + 1);
    if (q1 < 0) return false;

    size_t j = 0;
    for (int i = q1 + 1; i < (int)json.length(); i++) {
        char c = json.charAt(i);
        if (c == '\\' && i + 1 < (int)json.length()) {
            i++;
            c = json.charAt(i);
        } else if (c == '"') {
            out[j] = '\0';
            return true;
        }
        if (j + 1 < maxLen) {
            out[j++] = c;
        }
    }
    return false;
}

bool ConfigManager::parseJsonDouble(const String& json, const char* key, double& out) {
    String pat = String("\"") + key + "\"";
    int kPos = json.indexOf(pat);
    if (kPos < 0) return false;
    int colon = json.indexOf(':', kPos + pat.length());
    if (colon < 0) return false;
    int start = colon + 1;
    while (start < (int)json.length() && isspace(json.charAt(start))) start++;
    int end = start;
    while (end < (int)json.length() && (isdigit(json.charAt(end)) || json.charAt(end) == '-' || json.charAt(end) == '.')) end++;
    if (end <= start) return false;
    out = json.substring(start, end).toDouble();
    return true;
}

bool ConfigManager::parseJsonInt(const String& json, const char* key, int& out) {
    double v = 0.0;
    if (!parseJsonDouble(json, key, v)) return false;
    out = (int)round(v);
    return true;
}

bool ConfigManager::parseJsonBool(const String& json, const char* key, bool& out) {
    String pat = String("\"") + key + "\"";
    int kPos = json.indexOf(pat);
    if (kPos < 0) return false;
    int colon = json.indexOf(':', kPos + pat.length());
    if (colon < 0) return false;
    String tail = json.substring(colon + 1, min((int)json.length(), colon + 12));
    tail.trim();
    if (tail.startsWith("true")) { out = true; return true; }
    if (tail.startsWith("false")) { out = false; return true; }
    return false;
}

bool ConfigManager::syncWithSd(SystemState& state, bool forceImportFromSd) {
    if (!_sdMounted || !_spiMutex) return false;

    String json = "";
    bool fileExists = false;

    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        if (SD.exists("/config/tdeck.json")) {
            File f = SD.open("/config/tdeck.json", FILE_READ);
            if (f && !f.isDirectory()) {
                while (f.available() && json.length() < 2048) {
                    json += (char)f.read();
                }
                fileExists = (json.length() > 10);
            }
            if (f) f.close();
        }

        // Fallback de API Key desde /maps/apikey.txt si está vacía
        if (strlen(state.mapApiKey) == 0 && SD.exists("/maps/apikey.txt")) {
            File kf = SD.open("/maps/apikey.txt", FILE_READ);
            if (kf && !kf.isDirectory()) {
                String k = kf.readStringUntil('\n');
                k.trim();
                strncpy(state.mapApiKey, k.c_str(), sizeof(state.mapApiKey) - 1);
                state.mapApiKey[sizeof(state.mapApiKey) - 1] = '\0';
            }
            if (kf) kf.close();
        }
        xSemaphoreGive(_spiMutex);
    }

    if (!fileExists) {
        // Primera vez con esta SD: respaldar configuración actual de NVS hacia la SD
        exportToSd(state);
        return false;
    }

    bool importFlag = false;
    parseJsonBool(json, "importFromWeb", importFlag);

    // Importar si la web marcó "importFromWeb": true, si se pidió manualmente o si el T-Deck está sin configurar
    if (!forceImportFromSd && !importFlag && !isUnconfiguredCallsign(state)) {
        return false;
    }

    char buf[72];
    double dVal = 0.0;
    int iVal = 0;
    bool bVal = false;

    if (parseJsonString(json, "callsign", buf, sizeof(buf))) {
        char cleanCall[12];
        sanitizeCallsign(buf, cleanCall, sizeof(cleanCall));
        if (cleanCall[0] != '\0') {
            strncpy(state.baseCallsign, cleanCall, sizeof(state.baseCallsign) - 1);
            state.baseCallsign[sizeof(state.baseCallsign) - 1] = '\0';
        }
    }
    if (parseJsonBool(json, "autoSsidByMode", bVal)) state.autoSsidByMode = bVal;
    if (parseJsonInt(json, "ssidWalk", iVal))  state.modeSsids[0] = (uint8_t)constrain(iVal, 0, 15);
    if (parseJsonInt(json, "ssidBike", iVal))  state.modeSsids[1] = (uint8_t)constrain(iVal, 0, 15);
    if (parseJsonInt(json, "ssidDrive", iVal)) state.modeSsids[2] = (uint8_t)constrain(iVal, 0, 15);
    if (parseJsonInt(json, "ssidFixed", iVal)) state.modeSsids[3] = (uint8_t)constrain(iVal, 0, 15);
    if (parseJsonString(json, "comment", buf, sizeof(buf))) {
        trimInPlace(buf);
        strncpy(state.aprsComment, buf, sizeof(state.aprsComment) - 1);
        state.aprsComment[sizeof(state.aprsComment) - 1] = '\0';
    }
    if (parseJsonInt(json, "positionMode", iVal)) state.positionMode = (PositionMode)(constrain(iVal, 0, 2));
    if (parseJsonInt(json, "posAmbiguity", iVal)) state.posAmbiguity = (uint8_t)constrain(iVal, 0, 3);
    bool hasLat = false;
    bool hasLon = false;
    if (parseJsonDouble(json, "manualLat", dVal) && std::isfinite(dVal) && dVal >= -90.0 && dVal <= 90.0) {
        state.manualLat = dVal;
        hasLat = true;
    }
    if (parseJsonDouble(json, "manualLon", dVal) && std::isfinite(dVal) && dVal >= -180.0 && dVal <= 180.0) {
        state.manualLon = dVal;
        hasLon = true;
    }
    if (parseJsonDouble(json, "manualAltM", dVal) && std::isfinite(dVal)) state.manualAltM = (float)dVal;

    if (parseJsonString(json, "manualGrid", buf, sizeof(buf))) {
        trimInPlace(buf);
        double gLat = 0.0, gLon = 0.0;
        if (strlen(buf) >= 4 && maidenheadToLatLon(buf, gLat, gLon)) {
            strncpy(state.manualGrid, buf, sizeof(state.manualGrid) - 1);
            state.manualGrid[sizeof(state.manualGrid) - 1] = '\0';
            // Si no venían ambas lat/lon válidas explícitas, sincronizar desde el Grid
            if (!hasLat || !hasLon) {
                state.manualLat = gLat;
                state.manualLon = gLon;
            }
        }
    }
    if (fabs(state.manualLat) > 0.001 || fabs(state.manualLon) > 0.001) {
        latLonToMaidenhead(state.manualLat, state.manualLon, state.manualGrid);
    } else {
        state.manualGrid[0] = '\0';
    }

    if (parseJsonInt(json, "transportMode", iVal)) state.transportMode = (TransportMode)(constrain(iVal, 0, 3));
    if (parseJsonInt(json, "loraRegionIdx", iVal)) state.loraRegionIdx = (uint8_t)constrain(iVal, 0, 3);
    if (parseJsonInt(json, "loraFreqIdx", iVal)) state.loraFreqIdx = (uint8_t)constrain(iVal, 0, kLoRaFreqCount - 1);
    if (parseJsonDouble(json, "loraCustomFreqMhz", dVal) && std::isfinite(dVal) && dVal >= 420.0 && dVal <= 450.0) {
        state.loraCustomFreqMhz = (float)dVal;
    }
    if (parseJsonInt(json, "uiLang", iVal)) state.uiLang = (uint8_t)constrain(iVal, 0, 1);
    if (parseJsonInt(json, "beaconFieldsMask", iVal)) state.beaconFieldsMask = (uint8_t)(constrain(iVal, 0, 15) & 0x0F);
    if (parseJsonInt(json, "beaconCommentEveryN", iVal)) {
        state.beaconCommentEveryN = (uint8_t)constrain(iVal, 1, (int)kBeaconEveryNMax);
    }
    if (parseJsonInt(json, "loraPowerIdx", iVal)) state.loraPowerIdx = (uint8_t)constrain(iVal, 0, kLoRaPowerCount - 1);
    if (parseJsonInt(json, "aprsPathIdx", iVal)) {
        state.aprsPathIdx = (iVal >= 0 && iVal < kAprsPathCount) ? (uint8_t)iVal : DEFAULT_APRS_PATH_IDX;
    }
    if (parseJsonInt(json, "aprsIsServerIdx", iVal)) state.aprsIsServerIdx = (uint8_t)constrain(iVal, 0, kAprsServerCount - 1);
    if (parseJsonBool(json, "smartBeaconing", bVal)) state.smartBeaconing = bVal;
    if (parseJsonInt(json, "soundAlertMode", iVal)) state.soundAlertMode = (SoundAlertMode)(constrain(iVal, 0, 2));
    if (parseJsonInt(json, "screenTimeoutSec", iVal)) state.screenTimeoutSec = (uint8_t)constrain(iVal, 0, 255);
    if (parseJsonInt(json, "screenBrightness", iVal)) state.screenBrightness = (uint8_t)constrain(iVal, 10, 100);
    if (parseJsonInt(json, "gpsBaudMode", iVal)) state.gpsBaudMode = (uint8_t)constrain(iVal, 0, 2);
    if (parseJsonInt(json, "utcOffsetHours", iVal)) state.utcOffsetHours = (int8_t)constrain(iVal, -12, 14);
    if (parseJsonInt(json, "mapLayer", iVal)) state.mapLayer = (MapLayer)(constrain(iVal, 0, (int)MapLayer::COUNT - 1));

    if (parseJsonString(json, "mapApiKey", buf, sizeof(state.mapApiKey))) {
        trimInPlace(buf);
        strncpy(state.mapApiKey, buf, sizeof(state.mapApiKey) - 1);
        state.mapApiKey[sizeof(state.mapApiKey) - 1] = '\0';
    }
    if (parseJsonString(json, "wifi1Ssid", buf, 33)) { strncpy(state.wifiSsids[0], buf, 32); state.wifiSsids[0][32] = '\0'; }
    if (parseJsonString(json, "wifi1Pass", buf, 33)) { strncpy(state.wifiPasses[0], buf, 32); state.wifiPasses[0][32] = '\0'; }
    if (parseJsonString(json, "wifi2Ssid", buf, 33)) { strncpy(state.wifiSsids[1], buf, 32); state.wifiSsids[1][32] = '\0'; }
    if (parseJsonString(json, "wifi2Pass", buf, 33)) { strncpy(state.wifiPasses[1], buf, 32); state.wifiPasses[1][32] = '\0'; }
    if (parseJsonString(json, "wifi3Ssid", buf, 33)) { strncpy(state.wifiSsids[2], buf, 32); state.wifiSsids[2][32] = '\0'; }
    if (parseJsonString(json, "wifi3Pass", buf, 33)) { strncpy(state.wifiPasses[2], buf, 32); state.wifiPasses[2][32] = '\0'; }

    applyOperatingMode(state);
    state.radioConfigDirty = true;
    save(state); // Guarda en NVS y limpia importFromWeb -> false en tdeck.json
    return true;
}