#include "MapManager.h"
#include "config.h"
#include <SD.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <PNGdec.h>
#include <cmath>

#ifndef DEFAULT_MAP_API_KEY
  #define DEFAULT_MAP_API_KEY ""
#endif

static PNG pngDecoder;
static uint16_t* activeDecodeTarget = nullptr;

static int pngDrawCallback(PNGDRAW* pDraw) {
    if (!activeDecodeTarget || pDraw->y >= 256) return 0;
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

const char* MapManager::getLayerName(MapLayer layer) {
    switch (layer) {
        case MapLayer::TOPO:   return "OpenTopoMap";
        case MapLayer::CUSTOM: return "Thunderforest";
        case MapLayer::OSM:
        default:               return "OpenStreetMap";
    }
}

const char* MapManager::getLayerFolder(MapLayer layer) {
    switch (layer) {
        case MapLayer::TOPO:   return "/maps/topo";
        case MapLayer::CUSTOM: return "/maps/custom";
        case MapLayer::OSM:
        default:               return "/maps/osm";
    }
}

static bool fetchSinglePngUrl(const char* url, uint16_t* decodeBuf) {
    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(6000);

    HTTPClient http;
    http.useHTTP10(true);
    http.setUserAgent("CA3EAP-T-Deck/2.0 (Amateur Radio APRS Tracker; 3eap.cl)");

    if (!http.begin(client, url)) return false;

    int httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK) {
        http.end();
        return false;
    }

    int contentLen = http.getSize();
    const size_t maxBufSize = 240000;
    if (contentLen > (int)maxBufSize) {
        http.end();
        return false;
    }

    size_t allocSize = (contentLen > 0) ? (size_t)contentLen : maxBufSize;
    uint8_t* pngBuf = (uint8_t*)ps_malloc(allocSize);
    if (!pngBuf) pngBuf = (uint8_t*)malloc(allocSize);
    if (!pngBuf) {
        http.end();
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

    if (bytesRead < 64 ||
        pngBuf[0] != 0x89 || pngBuf[1] != 0x50 ||
        pngBuf[2] != 0x4E || pngBuf[3] != 0x47) {
        free(pngBuf);
        return false;
    }

    memset(decodeBuf, 0, 256 * 256 * sizeof(uint16_t));
    activeDecodeTarget = decodeBuf;
    int rc = pngDecoder.openRAM(pngBuf, (int)bytesRead, pngDrawCallback);
    bool decodedOk = false;
    if (rc == PNG_SUCCESS) {
        pngDecoder.decode(nullptr, 0);
        pngDecoder.close();
        decodedOk = true;
    }
    activeDecodeTarget = nullptr;
    free(pngBuf);
    return decodedOk;
}

bool MapManager::prefetchTileToSd(MapLayer layer, uint8_t zoom, int tileX, int tileY, const char* apiKey) {
    if (!_decodeBuffer || !_spiMutex) return false;

    char resolvedKey[48] = "";
    if (apiKey && strlen(apiKey) > 0) {
        strncpy(resolvedKey, apiKey, sizeof(resolvedKey) - 1);
    } else if (strlen(DEFAULT_MAP_API_KEY) > 0) {
        strncpy(resolvedKey, DEFAULT_MAP_API_KEY, sizeof(resolvedKey) - 1);
    }

    if (strlen(resolvedKey) == 0 && xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(150)) == pdTRUE) {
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

    if (layer == MapLayer::CUSTOM && strlen(resolvedKey) == 0) return false;

    const char* rootDir = getLayerFolder(layer);
    char dirZ[32], dirX[48], filePath[64];
    snprintf(dirZ, sizeof(dirZ), "%s/%u", rootDir, zoom);
    snprintf(dirX, sizeof(dirX), "%s/%u/%d", rootDir, zoom, tileX);
    snprintf(filePath, sizeof(filePath), "%s/%u/%d/%d.rgb565", rootDir, zoom, tileX, tileY);

    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(150)) == pdTRUE) {
        bool exists = SD.exists(filePath);
        xSemaphoreGive(_spiMutex);
        if (exists) return true;
    }

    const char sub = "abc"[(tileX + tileY) % 3];
    char url[200];

    if (layer == MapLayer::TOPO) {
        snprintf(url, sizeof(url), "https://%c.tile.opentopomap.org/%u/%d/%d.png", sub, zoom, tileX, tileY);
    } else if (layer == MapLayer::CUSTOM) {
        snprintf(url, sizeof(url), "https://%c.tile.thunderforest.com/outdoors/%u/%d/%d.png?apikey=%s",
                 sub, zoom, tileX, tileY, resolvedKey);
    } else {
        snprintf(url, sizeof(url), "https://tile.openstreetmap.org/%u/%d/%d.png", zoom, tileX, tileY);
    }

    if (!fetchSinglePngUrl(url, _decodeBuffer)) return false;

    bool saved = false;
    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(500)) == pdTRUE) {
        if (!SD.exists("/maps")) SD.mkdir("/maps");
        if (!SD.exists(rootDir)) SD.mkdir(rootDir);
        if (!SD.exists(dirZ)) SD.mkdir(dirZ);
        if (!SD.exists(dirX)) SD.mkdir(dirX);

        File f = SD.open(filePath, FILE_WRITE);
        if (f) {
            const uint8_t* srcBytes = (const uint8_t*)_decodeBuffer;
            size_t totalWritten = 0;
            const size_t totalBytes = 256 * 256 * sizeof(uint16_t);
            while (totalWritten < totalBytes) {
                size_t chunk = min(sizeof(_sramReadChunk), totalBytes - totalWritten);
                memcpy(_sramReadChunk, srcBytes + totalWritten, chunk);
                size_t w = f.write(_sramReadChunk, chunk);
                if (w != chunk) break;
                totalWritten += w;
            }
            f.close();
            saved = (totalWritten == totalBytes);
        }
        xSemaphoreGive(_spiMutex);
    }

    return saved;
}

bool MapManager::loadTileFromSd(MapLayer layer, uint8_t zoom, int tileX, int tileY, uint16_t* outRgb565Buffer) {
    if (!outRgb565Buffer || !_spiMutex) return false;

    char filePath[64];
    snprintf(filePath, sizeof(filePath), "%s/%u/%d/%d.rgb565", getLayerFolder(layer), zoom, tileX, tileY);

    bool loaded = false;
    if (xSemaphoreTake(_spiMutex, pdMS_TO_TICKS(150)) == pdTRUE) {
        if (SD.exists(filePath)) {
            File f = SD.open(filePath, FILE_READ);
            if (f) {
                const size_t expected = 256 * 256 * sizeof(uint16_t);
                if (f.size() == expected) {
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
    }
    return loaded;
}