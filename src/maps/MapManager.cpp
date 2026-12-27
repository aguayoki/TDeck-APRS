#include "MapManager.h"
#include "config.h"
#include "core/DebugLog.h"
#include <SD.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <PNGdec.h>
#include <cmath>
#include <esp_heap_caps.h>
#include <cstring>

#ifndef DEFAULT_MAP_API_KEY
  #define DEFAULT_MAP_API_KEY ""
#endif

struct LayerCatalogEntry {
    const char* id;
    const char* shortName;
    const char* displayName;
    const char* folder;
    const char* tfStyle; // nullptr = proveedor base sin API Key
};

static const LayerCatalogEntry kLayerCatalog[MapManager::kLayerCount] = {
    {"osm",          "OSM",  "OpenStreetMap", "/maps/osm",          nullptr},
    {"topo",         "TOPO", "OpenTopoMap",   "/maps/topo",         nullptr},
    {"tf_outdoors",  "OUTD", "TF Outdoors",   "/maps/tf_outdoors",  "outdoors"},
    {"tf_atlas",     "ATLS", "TF Atlas",      "/maps/tf_atlas",     "atlas"},
    {"tf_cycle",     "CYCL", "TF Cycle",      "/maps/tf_cycle",     "cycle"},
    {"tf_transport", "TRNS", "TF Transport",  "/maps/tf_transport", "transport"},
    {"tf_landscape", "LAND", "TF Landscape",  "/maps/tf_landscape", "landscape"}
};

static_assert((uint8_t)MapLayer::COUNT == 7,
              "Actualiza kLayerCatalog y _enabled[] si cambia MapLayer::COUNT");

static const LayerCatalogEntry& getEntry(MapLayer layer) {
    uint8_t idx = (uint8_t)layer;
    if (idx >= MapManager::kLayerCount) idx = 0;
    return kLayerCatalog[idx];
}

static bool extractJsonSection(const String& json, const char* key, char openCh, char closeCh, String& out) {
    String pat = String("\"") + key + "\"";
    int kPos = json.indexOf(pat);
    if (kPos < 0) return false;
    int colon = json.indexOf(':', kPos + pat.length());
    if (colon < 0) return false;
    int s = json.indexOf(openCh, colon + 1);
    if (s < 0) return false;
    int e = json.indexOf(closeCh, s + 1);
    if (e <= s) return false;
    out = json.substring(s + 1, e);
    return true;
}

static bool extractJsonBool(const String& json, const char* key, bool& out) {
    String pat = String("\"") + key + "\"";
    int kPos = json.indexOf(pat);
    if (kPos < 0) return false;
    int colon = json.indexOf(':', kPos + pat.length());
    if (colon < 0) return false;
    String tail = json.substring(colon + 1, min((int)json.length(), colon + 12));
    tail.trim();
    if (tail.startsWith("true"))  { out = true;  return true; }
    if (tail.startsWith("false")) { out = false; return true; }
    return false;
}

static bool extractJsonStr(const String& json, const char* key, char* out, size_t maxLen) {
    String pat = String("\"") + key + "\"";
    int kPos = json.indexOf(pat);
    if (kPos < 0) return false;
    int colon = json.indexOf(':', kPos + pat.length());
    if (colon < 0) return false;
    int q1 = json.indexOf('"', colon + 1);
    if (q1 < 0) return false;
    int q2 = json.indexOf('"', q1 + 1);
    if (q2 <= q1) return false;
    String val = json.substring(q1 + 1, q2);
    val.trim();
    strncpy(out, val.c_str(), maxLen - 1);
    out[maxLen - 1] = '\0';
    return true;
}

static PNG pngDecoder;
static uint16_t* activeDecodeTarget = nullptr;

static int pngDrawCallback(PNGDRAW* pDraw) {
    if (!activeDecodeTarget || pDraw->y < 0 || pDraw->y >= 256) return 0;
    uint16_t* lineDst = &activeDecodeTarget[pDraw->y * 256];
    pngDecoder.getLineAsRGB565(pDraw, lineDst, PNG_RGB565_BIG_ENDIAN, 0xffffffff);
    return 1;
}

bool MapManager::begin(SemaphoreHandle_t spiMutex) {
    _spiMutex = spiMutex;
    _decodeBuffer = (uint16_t*)ps_malloc(256 * 256 * sizeof(uint16_t));
    if (!_decodeBuffer) {
        _decodeBuffer = (uint16_t*)malloc(256 * 256 * sizeof(uint16_t));
    }
    return (_decodeBuffer != nullptr);
}

bool MapManager::loadLayersConfig(bool sdMounted) {
    // Valores por defecto retrocompatibles: OSM, TOPO y TF Outdoors activos
    for (uint8_t i = 0; i < kLayerCount; i++) {
        _enabled[i] = (i <= (uint8_t)MapLayer::CUSTOM);
    }
    _autoByMode = false;
    _modeLayers[0] = MapLayer::CUSTOM;       // WALK  -> tf_outdoors
    _modeLayers[1] = MapLayer::TF_CYCLE;     // BIKE  -> tf_cycle
    _modeLayers[2] = MapLayer::TF_TRANSPORT; // DRIVE -> tf_transport
    _modeLayers[3] = MapLayer::OSM;          // FIXED -> osm

    if (!sdMounted || !_spiMutex) {
        DebugLog::log(DebugCat::SYS, false, "Capas: sin SD (def 3)");
        return false;
    }

    String json = "";
    bool mutexOk = false;
    bool fileExists = false;
    bool openOk = false;

    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        mutexOk = true;
        if (SD.exists("/maps/layers.json")) {
            fileExists = true;
            File f = SD.open("/maps/layers.json", FILE_READ);
            if (f) {
                openOk = true;
                while (f.available() && json.length() < 1024) {
                    json += (char)f.read();
                }
                f.close();
            }
        }
        xSemaphoreGive(_spiMutex);
    }

    if (!mutexOk) {
        DebugLog::log(DebugCat::SYS, true, "Capas: mutex err (def 3)");
        return false;
    }
    if (!fileExists) {
        DebugLog::log(DebugCat::SYS, true, "Capas: sin layers.json (def 3)");
        return false;
    }
    if (!openOk || json.length() <= 5) {
        DebugLog::logf(DebugCat::SYS, true, "Capas: json err len=%u (def 3)", (unsigned)json.length());
        return false;
    }

    bool bVal = false;
    if (extractJsonBool(json, "autoByMode", bVal)) {
        _autoByMode = bVal;
    }

    String enabledArr = "";
    if (extractJsonSection(json, "enabled", '[', ']', enabledArr)) {
        bool parsedEnabled[kLayerCount] = {};
        uint8_t matched = 0;
        int pos = 0;
        while (pos < (int)enabledArr.length()) {
            int q1 = enabledArr.indexOf('"', pos);
            if (q1 < 0) break;
            int q2 = enabledArr.indexOf('"', q1 + 1);
            if (q2 <= q1) break;
            String idStr = enabledArr.substring(q1 + 1, q2);
            idStr.trim();
            MapLayer lyr;
            if (findLayerById(idStr.c_str(), lyr)) {
                if (!parsedEnabled[(uint8_t)lyr]) {
                    parsedEnabled[(uint8_t)lyr] = true;
                    matched++;
                }
            }
            pos = q2 + 1;
        }
        if (matched > 0) {
            for (uint8_t i = 0; i < kLayerCount; i++) {
                _enabled[i] = parsedEnabled[i];
            }
        } else {
            DebugLog::log(DebugCat::SYS, true, "Capas: sin match en enabled");
        }
    } else {
        DebugLog::log(DebugCat::SYS, true, "Capas: falta array enabled");
    }

    String modesObj = "";
    if (extractJsonSection(json, "modeLayers", '{', '}', modesObj)) {
        static const char* const kModeKeys[4] = {"walk", "bike", "drive", "fixed"};
        char idBuf[24];
        for (int m = 0; m < 4; m++) {
            if (extractJsonStr(modesObj, kModeKeys[m], idBuf, sizeof(idBuf))) {
                MapLayer lyr;
                if (findLayerById(idBuf, lyr)) {
                    _modeLayers[m] = lyr;
                }
            }
        }
    }

    if (getEnabledLayerCount() == 0) {
        _enabled[(uint8_t)MapLayer::OSM] = true;
    }

    char names[48];
    size_t pos = 0;
    names[0] = '\0';
    for (uint8_t i = 0; i < kLayerCount; i++) {
        if (!_enabled[i]) continue;
        int n = snprintf(names + pos, sizeof(names) - pos, "%s%s",
                         (pos > 0) ? " " : "", kLayerCatalog[i].shortName);
        if (n > 0 && (pos + (size_t)n) < sizeof(names)) pos += (size_t)n;
    }
    DebugLog::logf(DebugCat::SYS, false, "Capas(%u):%s a:%d",
                   (unsigned)getEnabledLayerCount(), names, (int)_autoByMode);
    return true;
}

void MapManager::latLonToTile(double lat, double lon, uint8_t zoom, int& tileX, int& tileY) {
    int n = 1 << zoom;
    tileX = (int)floor((lon + 180.0) / 360.0 * n);
    double latRad = radians(lat);
    tileY = (int)floor((1.0 - asinh(tan(latRad)) / M_PI) / 2.0 * n);
}

void MapManager::latLonToPixelInTile(double lat, double lon, uint8_t zoom, int& px, int& py) {
    double n = (double)(1 << zoom);
    double xExact = (lon + 180.0) / 360.0 * n;
    double latRad = radians(lat);
    double yExact = (1.0 - asinh(tan(latRad)) / M_PI) / 2.0 * n;
    px = (int)((xExact - floor(xExact)) * 256.0);
    py = (int)((yExact - floor(yExact)) * 256.0);
}

const char* MapManager::getLayerId(MapLayer layer) const {
    return getEntry(layer).id;
}

const char* MapManager::getLayerShortName(MapLayer layer) const {
    return getEntry(layer).shortName;
}

const char* MapManager::getLayerName(MapLayer layer) const {
    return getEntry(layer).displayName;
}

const char* MapManager::getLayerFolder(MapLayer layer) const {
    return getEntry(layer).folder;
}

bool MapManager::layerRequiresApiKey(MapLayer layer) const {
    return (getEntry(layer).tfStyle != nullptr);
}

bool MapManager::isLayerEnabled(MapLayer layer) const {
    uint8_t idx = (uint8_t)layer;
    if (idx >= kLayerCount) return false;
    return _enabled[idx];
}

uint8_t MapManager::getEnabledLayerCount() const {
    uint8_t cnt = 0;
    for (uint8_t i = 0; i < kLayerCount; i++) {
        if (_enabled[i]) cnt++;
    }
    return cnt;
}

MapLayer MapManager::ensureValidLayer(MapLayer current) const {
    uint8_t idx = (uint8_t)current;
    if (idx < kLayerCount && _enabled[idx]) return current;
    for (uint8_t i = 0; i < kLayerCount; i++) {
        if (_enabled[i]) return (MapLayer)i;
    }
    return MapLayer::OSM;
}

MapLayer MapManager::cycleLayer(MapLayer current, int delta) const {
    if (delta == 0) return ensureValidLayer(current);
    int cur = (int)current;
    if (cur < 0 || cur >= (int)kLayerCount) cur = 0;
    int step = (delta < 0) ? -1 : 1;
    for (int i = 1; i <= (int)kLayerCount; i++) {
        int next = (cur + step * i + (int)kLayerCount * 2) % (int)kLayerCount;
        if (_enabled[next]) return (MapLayer)next;
    }
    return MapLayer::OSM;
}

bool MapManager::isAutoLayerByMode() const {
    return _autoByMode;
}

MapLayer MapManager::getLayerForMode(OperatingMode mode, MapLayer fallback) const {
    uint8_t m = (uint8_t)mode;
    if (m >= 4) return ensureValidLayer(fallback);
    MapLayer candidate = _modeLayers[m];
    if ((uint8_t)candidate < kLayerCount && _enabled[(uint8_t)candidate]) {
        return candidate;
    }
    return ensureValidLayer(fallback);
}

bool MapManager::findLayerById(const char* id, MapLayer& outLayer) const {
    if (!id || id[0] == '\0') return false;
    for (uint8_t i = 0; i < kLayerCount; i++) {
        if (strcasecmp(kLayerCatalog[i].id, id) == 0) {
            outLayer = (MapLayer)i;
            return true;
        }
    }
    // Compatibilidad con alias cortos
    if (strcasecmp(id, "outdoors") == 0)  { outLayer = MapLayer::CUSTOM;       return true; }
    if (strcasecmp(id, "atlas") == 0)     { outLayer = MapLayer::TF_ATLAS;     return true; }
    if (strcasecmp(id, "cycle") == 0)     { outLayer = MapLayer::TF_CYCLE;     return true; }
    if (strcasecmp(id, "transport") == 0) { outLayer = MapLayer::TF_TRANSPORT; return true; }
    if (strcasecmp(id, "landscape") == 0) { outLayer = MapLayer::TF_LANDSCAPE; return true; }
    return false;
}

static inline bool isNearWhite565(uint16_t val) {
    return ((val >> 11) & 0x1F) >= 30 &&
           ((val >> 5) & 0x3F) >= 60 &&
           (val & 0x1F) >= 30;
}

static inline bool isYellow565(uint16_t val) {
    return ((val >> 11) & 0x1F) >= 28 &&
           ((val >> 5) & 0x3F) >= 56 &&
           (val & 0x1F) <= 4;
}

static inline bool isBlack565(uint16_t val) {
    return ((val >> 11) & 0x1F) <= 3 &&
           ((val >> 5) & 0x3F) <= 6 &&
           (val & 0x1F) <= 3;
}

static inline uint16_t readRgb565BE(const uint8_t* raw, size_t pxIdx) {
    size_t off = pxIdx * 2;
    return ((uint16_t)raw[off] << 8) | (uint16_t)raw[off + 1];
}

// Detecta la imagen "403 Access blocked" de tile.openstreetmap.org incluso con HTTP 200.
// Lee en orden Big-Endian byte a byte porque el ESP32-S3 es little-endian.
static bool isOsmBlockedTile565(const uint16_t* decodeBuf) {
    if (!decodeBuf) return false;
    const uint8_t* raw = (const uint8_t*)decodeBuf;

    // 1. Margenes blancos laterales (x=2,5,22,25) en toda la altura
    static const int kSideXs[4] = {2, 5, 22, 25};
    uint32_t marginOk = 0;
    uint32_t marginTotal = 256 * 4;
    for (int y = 0; y < 256; y++) {
        size_t row = (size_t)y * 256;
        for (int i = 0; i < 4; i++) {
            if (isNearWhite565(readRgb565BE(raw, row + kSideXs[i]))) marginOk++;
        }
    }
    if (marginOk * 100U < marginTotal * 90U) return false;

    // 2. Margenes blancos superior/inferior (y=2,5,244,250) cada 4 px
    static const int kTopBotYs[4] = {2, 5, 244, 250};
    uint32_t tbOk = 0;
    uint32_t tbTotal = 4 * 64;
    for (int yi = 0; yi < 4; yi++) {
        size_t row = (size_t)kTopBotYs[yi] * 256;
        for (int x = 0; x < 256; x += 4) {
            if (isNearWhite565(readRgb565BE(raw, row + x))) tbOk++;
        }
    }
    if (tbOk * 100U < tbTotal * 90U) return false;

    // 3. Franja diagonal amarilla/negra (x=8..19, y=8..239) con >= 8 alternancias en x=10
    uint32_t stripeY = 0;
    uint32_t stripeK = 0;
    uint32_t stripeEdge = 0;
    const uint32_t stripeTotal = 232U * 12U;
    uint8_t transitions = 0;
    char prevCls = 0;

    for (int y = 8; y < 240; y++) {
        size_t row = (size_t)y * 256;
        for (int x = 8; x < 20; x++) {
            uint16_t v = readRgb565BE(raw, row + x);
            if (isYellow565(v)) {
                stripeY++;
            } else if (isBlack565(v)) {
                stripeK++;
            } else {
                int r = (v >> 11) & 0x1F;
                int g = (v >> 5) & 0x3F;
                int b = v & 0x1F;
                if (abs(r - (g >> 1)) <= 3 && b <= 4) stripeEdge++;
            }
        }
        uint16_t vm = readRgb565BE(raw, row + 10);
        char cls = isYellow565(vm) ? 'Y' : (isBlack565(vm) ? 'K' : 0);
        if (cls != 0) {
            if (prevCls != 0 && cls != prevCls) transitions++;
            prevCls = cls;
        }
    }

    if (stripeY * 100U < stripeTotal * 35U ||
        stripeK * 100U < stripeTotal * 35U ||
        (stripeY + stripeK + stripeEdge) * 100U < stripeTotal * 85U ||
        transitions < 8) {
        return false;
    }

    // 4. Cuerpo (x=28..255 cada 2 px) mayormente blanco (>= 65%)
    uint32_t bodyWhite = 0;
    const uint32_t bodyTotal = 256U * 114U;
    for (int y = 0; y < 256; y++) {
        size_t row = (size_t)y * 256;
        for (int x = 28; x < 256; x += 2) {
            if (isNearWhite565(readRgb565BE(raw, row + x))) bodyWhite++;
        }
    }
    return (bodyWhite * 100U >= bodyTotal * 65U);
}

static bool fetchSinglePngUrl(const char* url, uint16_t* decodeBuf, const char* tag, bool* outBlocked) {
    if (outBlocked) *outBlocked = false;
    // Evitar abrir sesiones TLS (mbedTLS) con heap interno critico
    uint32_t freeInt = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (freeInt < 45000U) {
        DebugLog::logf(DebugCat::SYS, true, "Map lowRAM %u %s", (unsigned)freeInt, tag);
        return false;
    }

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(6000);

    HTTPClient http;
    http.useHTTP10(true);
    http.setReuse(false);
    http.setTimeout(6000);
    http.setUserAgent("TDeck-APRS/2.0 (Amateur Radio APRS Tracker; github.com/aguayoki/TDeck-APRS)");

    if (!http.begin(client, url)) {
        client.stop();
        DebugLog::logf(DebugCat::SYS, true, "Map begin err %s", tag);
        return false;
    }

    static const char* kCollectHeaders[] = {"X-Blocked"};
    http.collectHeaders(kCollectHeaders, 1);

    int httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK) {
        if (httpCode == HTTP_CODE_FORBIDDEN && outBlocked) *outBlocked = true;
        http.end();
        client.stop();
        DebugLog::logf(DebugCat::SYS, true, "Map HTTP %d %s", httpCode, tag);
        return false;
    }
    if (http.hasHeader("X-Blocked")) {
        if (outBlocked) *outBlocked = true;
        http.end();
        client.stop();
        DebugLog::logf(DebugCat::SYS, true, "Map X-Blocked %s", tag);
        return false;
    }

    int contentLen = http.getSize();
    const size_t maxBufSize = 240000;
    if (contentLen > (int)maxBufSize) {
        http.end();
        client.stop();
        DebugLog::logf(DebugCat::SYS, true, "Map size %d %s", contentLen, tag);
        return false;
    }

    size_t allocSize = (contentLen > 0) ? (size_t)contentLen : maxBufSize;
    uint8_t* pngBuf = (uint8_t*)ps_malloc(allocSize);
    if (!pngBuf) pngBuf = (uint8_t*)malloc(allocSize);
    if (!pngBuf) {
        http.end();
        client.stop();
        DebugLog::logf(DebugCat::SYS, true, "Map OOM %u %s", (unsigned)allocSize, tag);
        return false;
    }

    WiFiClient* stream = http.getStreamPtr();
    size_t bytesRead = 0;
    uint32_t dlStart = millis();

    while ((millis() - dlStart < 6000)) {
        if (contentLen > 0 && bytesRead >= (size_t)contentLen) break;
        if (bytesRead >= maxBufSize) break;

        size_t avail = stream->available();
        if (avail > 0) {
            size_t toRead = min(avail, allocSize - bytesRead);
            int r = stream->readBytes(pngBuf + bytesRead, toRead);
            if (r > 0) bytesRead += (size_t)r;
        } else {
            if (!http.connected() && !stream->available()) break;
            vTaskDelay(pdMS_TO_TICKS(2));
        }
    }
    http.end();
    client.stop();

    if (bytesRead < 64 ||
        pngBuf[0] != 0x89 || pngBuf[1] != 0x50 ||
        pngBuf[2] != 0x4E || pngBuf[3] != 0x47) {
        free(pngBuf);
        DebugLog::logf(DebugCat::SYS, true, "Map no-PNG %uB %s", (unsigned)bytesRead, tag);
        return false;
    }

    memset(decodeBuf, 0, 256 * 256 * sizeof(uint16_t));
    activeDecodeTarget = decodeBuf;
    int rc = pngDecoder.openRAM(pngBuf, (int)bytesRead, pngDrawCallback);
    bool decodedOk = false;
    if (rc == PNG_SUCCESS) {
        int pw = pngDecoder.getWidth();
        int ph = pngDecoder.getHeight();
        if (pw == 256 && ph == 256) {
            int decRc = pngDecoder.decode(nullptr, 0);
            decodedOk = (decRc == PNG_SUCCESS);
            if (!decodedOk) {
                DebugLog::logf(DebugCat::SYS, true, "Map PNG dec %d %s", decRc, tag);
            }
        } else {
            DebugLog::logf(DebugCat::SYS, true, "Map PNG %dx%d %s", pw, ph, tag);
        }
        pngDecoder.close();
    } else {
        DebugLog::logf(DebugCat::SYS, true, "Map PNG open %d %s", rc, tag);
    }
    activeDecodeTarget = nullptr;
    free(pngBuf);
    return decodedOk;
}

bool MapManager::prefetchTileToSd(MapLayer layer, uint8_t zoom, int tileX, int tileY, const char* apiKey) {
    if (!_decodeBuffer || !_spiMutex || zoom > 18) return false;
    int maxTile = (1 << zoom) - 1;
    if (tileX < 0 || tileX > maxTile || tileY < 0 || tileY > maxTile) return false;

    const LayerCatalogEntry& entry = getEntry(layer);
    char resolvedKey[48] = "";

    if (entry.tfStyle != nullptr) {
        if (apiKey && strlen(apiKey) > 0) {
            strncpy(resolvedKey, apiKey, sizeof(resolvedKey) - 1);
        } else if (strlen(DEFAULT_MAP_API_KEY) > 0) {
            strncpy(resolvedKey, DEFAULT_MAP_API_KEY, sizeof(resolvedKey) - 1);
        }

        if (strlen(resolvedKey) == 0 && xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(300)) == pdTRUE) {
            if (SD.exists("/maps/apikey.txt")) {
                File kf = SD.open("/maps/apikey.txt", FILE_READ);
                if (kf) {
                    String kStr = kf.readStringUntil('\n');
                    kStr.trim();
                    strncpy(resolvedKey, kStr.c_str(), sizeof(resolvedKey) - 1);
                    kf.close();
                }
            }
            xSemaphoreGive(_spiMutex);
        }

        if (strlen(resolvedKey) == 0) {
            static uint32_t s_lastNoKeyLogMs = 0;
            if (s_lastNoKeyLogMs == 0 || (millis() - s_lastNoKeyLogMs) > 60000UL) {
                s_lastNoKeyLogMs = millis();
                DebugLog::logf(DebugCat::SYS, true, "Map %s: falta API key", entry.shortName);
            }
            return false;
        }
    }

    // Cooldown anti-tormenta HTTPS: no reintentar teselas fallidas durante 30 s
    // ni encadenar descargas mas rapido de 1 cada 1.2 s hacia servidores comunitarios
    struct FailSlot { MapLayer layer; uint8_t zoom; int tx; int ty; uint32_t retryMs; };
    static FailSlot s_failCache[8] = {};
    static uint8_t s_failIdx = 0;
    static uint32_t s_lastFetchMs = 0;
    uint32_t nowMs = millis();

    for (int i = 0; i < 8; i++) {
        if (s_failCache[i].layer == layer && s_failCache[i].zoom == zoom &&
            s_failCache[i].tx == tileX && s_failCache[i].ty == tileY &&
            nowMs < s_failCache[i].retryMs) {
            return false;
        }
    }

    const size_t expectedBytes = 256 * 256 * sizeof(uint16_t);
    const char* rootDir = entry.folder;
    char dirZ[40], dirX[56], filePath[72], tmpPath[78], tag[28];
    snprintf(dirZ, sizeof(dirZ), "%s/%u", rootDir, zoom);
    snprintf(dirX, sizeof(dirX), "%s/%u/%d", rootDir, zoom, tileX);
    snprintf(filePath, sizeof(filePath), "%s/%u/%d/%d.rgb565", rootDir, zoom, tileX, tileY);
    snprintf(tmpPath, sizeof(tmpPath), "%s/%u/%d/%d.tmp", rootDir, zoom, tileX, tileY);
    snprintf(tag, sizeof(tag), "%s Z%u %d/%d", entry.shortName, zoom, tileX, tileY);

    // CRITICO: si _spiMutex esta ocupado (Core 1 leyendo SD/TFT), salir SIN descargar!
    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(600)) != pdTRUE) {
        return false;
    }

    bool validOnSd = false;
    if (SD.exists(filePath)) {
        File chk = SD.open(filePath, FILE_READ);
        if (chk) {
            if (!chk.isDirectory() && chk.size() == expectedBytes) {
                validOnSd = true;
            }
            chk.close();
            if (!validOnSd) {
                if (SD.exists(filePath)) SD.remove(filePath);
                DebugLog::logf(DebugCat::SYS, true, "Map corrupto borrado %s", tag);
            }
        }
    }
    xSemaphoreGive(_spiMutex);
    if (validOnSd) return false;

    uint32_t minGapMs = (entry.tfStyle == nullptr) ? 1200UL : 300UL;
    if (s_lastFetchMs != 0 && (nowMs - s_lastFetchMs) < minGapMs) {
        return false;
    }
    s_lastFetchMs = nowMs;

    const char sub = "abc"[((tileX + tileY) & 0x7FFFFFFF) % 3];
    char url[220];

    if (layer == MapLayer::TOPO) {
        snprintf(url, sizeof(url), "https://%c.tile.opentopomap.org/%u/%d/%d.png", sub, zoom, tileX, tileY);
    } else if (entry.tfStyle != nullptr) {
        snprintf(url, sizeof(url), "https://%c.tile.thunderforest.com/%s/%u/%d/%d.png?apikey=%s",
                 sub, entry.tfStyle, zoom, tileX, tileY, resolvedKey);
    } else {
        snprintf(url, sizeof(url), "https://tile.openstreetmap.org/%u/%d/%d.png", zoom, tileX, tileY);
    }

    bool blocked = false;
    if (!fetchSinglePngUrl(url, _decodeBuffer, tag, &blocked)) {
        uint32_t cooldownMs = blocked ? 600000UL : 30000UL;
        s_failCache[s_failIdx] = {layer, zoom, tileX, tileY, millis() + cooldownMs};
        s_failIdx = (s_failIdx + 1) & 7;
        return false;
    }

    if (layer == MapLayer::OSM && isOsmBlockedTile565(_decodeBuffer)) {
        DebugLog::logf(DebugCat::SYS, true, "Map OSM 403 img %s", tag);
        s_failCache[s_failIdx] = {layer, zoom, tileX, tileY, (uint32_t)(millis() + 600000UL)};
        s_failIdx = (s_failIdx + 1) & 7;
        return false;
    }

    bool saved = false;
    bool mutexTaken = false;
    bool openOk = false;
    size_t totalWritten = 0;

    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(800)) == pdTRUE) {
        mutexTaken = true;
        if (!SD.exists("/maps")) SD.mkdir("/maps");
        if (!SD.exists(rootDir)) SD.mkdir(rootDir);
        if (!SD.exists(dirZ)) SD.mkdir(dirZ);
        if (!SD.exists(dirX)) SD.mkdir(dirX);

        // Escritura atomica via .tmp para nunca dejar un .rgb565 truncado si hay corte
        if (SD.exists(tmpPath)) SD.remove(tmpPath);
        File f = SD.open(tmpPath, FILE_WRITE);
        if (f) {
            openOk = true;
            const uint8_t* srcBytes = (const uint8_t*)_decodeBuffer;
            while (totalWritten < expectedBytes) {
                size_t chunk = min(sizeof(_sramReadChunk), expectedBytes - totalWritten);
                memcpy(_sramReadChunk, srcBytes + totalWritten, chunk);
                size_t w = f.write(_sramReadChunk, chunk);
                if (w != chunk) break;
                totalWritten += w;
            }
            f.flush();
            f.close();
            if (totalWritten == expectedBytes) {
                if (SD.exists(filePath)) SD.remove(filePath);
                saved = SD.rename(tmpPath, filePath);
            }
            if (!saved) {
                if (SD.exists(tmpPath)) SD.remove(tmpPath);
            }
        }
        xSemaphoreGive(_spiMutex);
    }

    if (saved) {
        DebugLog::logf(DebugCat::SYS, false, "Map SD OK %s", tag);
    } else if (!mutexTaken) {
        DebugLog::logf(DebugCat::SYS, true, "Map SD mutex %s", tag);
    } else if (!openOk) {
        DebugLog::logf(DebugCat::SYS, true, "Map SD open err %s", tag);
    } else {
        DebugLog::logf(DebugCat::SYS, true, "Map SD wr %u/%u %s",
                       (unsigned)totalWritten, (unsigned)expectedBytes, tag);
    }

    return saved;
}

bool MapManager::loadTileFromSd(MapLayer layer, uint8_t zoom, int tileX, int tileY, uint16_t* outRgb565Buffer, bool* outBusy) {
    if (outBusy) *outBusy = false;
    if (!outRgb565Buffer || !_spiMutex || zoom > 18) return false;
    int maxTile = (1 << zoom) - 1;
    if (tileX < 0 || tileX > maxTile || tileY < 0 || tileY > maxTile) return false;

    char filePath[72];
    snprintf(filePath, sizeof(filePath), "%s/%u/%d/%d.rgb565", getLayerFolder(layer), zoom, tileX, tileY);

    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(400)) != pdTRUE) {
        if (outBusy) *outBusy = true;
        return false;
    }

    bool loaded = false;
    if (SD.exists(filePath)) {
        File f = SD.open(filePath, FILE_READ);
        if (f) {
            const size_t expected = 256 * 256 * sizeof(uint16_t);
            if (!f.isDirectory() && f.size() == expected) {
                // Leer en bloques de 4 KB a SRAM interna para evitar fallos DMA en PSRAM
                uint8_t* dstBytes = (uint8_t*)outRgb565Buffer;
                size_t totalRead = 0;
                while (totalRead < expected) {
                    size_t chunk = min(sizeof(_sramReadChunk), expected - totalRead);
                    size_t r = f.read(_sramReadChunk, chunk);
                    if (r != chunk) break;
                    memcpy(dstBytes + totalRead, _sramReadChunk, chunk);
                    totalRead += r;
                }
                loaded = (totalRead == expected);
            }
            f.close();
        }
    }
    xSemaphoreGive(_spiMutex);
    return loaded;
}
