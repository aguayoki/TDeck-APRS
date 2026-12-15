#pragma once
#include "types.h"
#include <Arduino.h>
#include <freertos/semphr.h>

class MapManager {
public:
    bool begin(SemaphoreHandle_t spiMutex);
    void latLonToTile(double lat, double lon, uint8_t zoom, int& tileX, int& tileY);
    void latLonToPixelInTile(double lat, double lon, uint8_t zoom, int& px, int& py);

    const char* getLayerName(MapLayer layer);
    const char* getLayerFolder(MapLayer layer);

    bool prefetchTileToSd(MapLayer layer, uint8_t zoom, int tileX, int tileY, const char* apiKey = "");
    bool loadTileFromSd(MapLayer layer, uint8_t zoom, int tileX, int tileY, uint16_t* outRgb565Buffer);

private:
    SemaphoreHandle_t _spiMutex = nullptr;
    uint16_t* _decodeBuffer = nullptr;
    uint8_t _sramReadChunk[4096];
};