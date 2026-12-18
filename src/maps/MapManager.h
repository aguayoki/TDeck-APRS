#pragma once
#include "types.h"
#include <Arduino.h>
#include <freertos/semphr.h>

class MapManager {
public:
    static constexpr uint8_t kLayerCount = (uint8_t)MapLayer::COUNT;

    bool begin(SemaphoreHandle_t spiMutex);
    bool loadLayersConfig(bool sdMounted);
    void latLonToTile(double lat, double lon, uint8_t zoom, int& tileX, int& tileY);
    void latLonToPixelInTile(double lat, double lon, uint8_t zoom, int& px, int& py);

    const char* getLayerId(MapLayer layer) const;
    const char* getLayerShortName(MapLayer layer) const;
    const char* getLayerName(MapLayer layer) const;
    const char* getLayerFolder(MapLayer layer) const;
    bool layerRequiresApiKey(MapLayer layer) const;
    bool isLayerEnabled(MapLayer layer) const;
    uint8_t getEnabledLayerCount() const;
    MapLayer cycleLayer(MapLayer current, int delta) const;
    MapLayer ensureValidLayer(MapLayer current) const;
    bool isAutoLayerByMode() const;
    MapLayer getLayerForMode(OperatingMode mode, MapLayer fallback) const;
    bool findLayerById(const char* id, MapLayer& outLayer) const;

    bool prefetchTileToSd(MapLayer layer, uint8_t zoom, int tileX, int tileY, const char* apiKey = "");
    bool loadTileFromSd(MapLayer layer, uint8_t zoom, int tileX, int tileY, uint16_t* outRgb565Buffer, bool* outBusy = nullptr);

private:
    SemaphoreHandle_t _spiMutex = nullptr;
    uint16_t* _decodeBuffer = nullptr;
    uint8_t _sramReadChunk[4096];

    bool _enabled[kLayerCount] = {true, true, true, false, false, false, false};
    bool _autoByMode = false;
    MapLayer _modeLayers[4] = {
        MapLayer::CUSTOM,       // WALK  -> tf_outdoors
        MapLayer::TF_CYCLE,     // BIKE  -> tf_cycle
        MapLayer::TF_TRANSPORT, // DRIVE -> tf_transport
        MapLayer::OSM           // FIXED -> osm
    };
};
