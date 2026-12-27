#pragma once
#include <Arduino.h>

enum class TransportMode : uint8_t {
    LORA_ONLY   = 0,
    WIFI_IS     = 1,
    AUTO_HYBRID = 2,
    RF_WIFI_MAP = 3  // Manual: LoRa RF para APRS + Wi-Fi solo para mapas/NTP (sin APRS-IS)
};

enum class OperatingMode : uint8_t {
    WALK  = 0, // Caminar: Compás + SmartBeaconing peatonal
    BIKE  = 1, // Bicicleta: Compás/Velocímetro + SmartBeaconing ciclista
    DRIVE = 2, // Conducir: Velocímetro + SmartBeaconing vehicular
    FIXED = 3  // Estación Fija: Shack (UTC grande + Registro QSO + Clima APRS Wx)
};

enum class ActiveView : uint8_t {
    MAIN_TRACKER = 0,
    MENU_SCREEN  = 1,
    STATION_LIST = 2,
    CHAT_INBOX   = 3,
    MESSAGING    = 4,
    TACTICAL_MAP = 5,
    SETTINGS     = 6
};

enum class MsgStatus : uint8_t {
    RECEIVED = 0,
    PENDING  = 1,
    ACKED    = 2,
    FAILED   = 3
};

enum class StationFilter : uint8_t {
    ALL         = 0,
    RF_ONLY     = 1,
    IS_ONLY     = 2,
    MSG_CAPABLE = 3,
    OBJECTS     = 4,
    WX_ONLY     = 5
};

enum class PositionMode : uint8_t {
    AUTO_PRIO    = 0,
    LAST_GPS     = 1,
    MANUAL_FIXED = 2
};

enum class PositionSource : uint8_t {
    NONE     = 0,
    GPS_LIVE = 1,
    GPS_LAST = 2,
    MANUAL   = 3
};

enum class SoundAlertMode : uint8_t {
    ALL      = 0,
    MSG_ONLY = 1,
    MUTE     = 2
};

enum class MapLayer : uint8_t {
    OSM          = 0, // OpenStreetMap clasico (/maps/osm)
    TOPO         = 1, // OpenTopoMap (/maps/topo)
    CUSTOM       = 2, // Thunderforest Outdoors (/maps/tf_outdoors, alias legacy CUSTOM)
    TF_ATLAS     = 3, // Thunderforest Atlas (/maps/tf_atlas)
    TF_CYCLE     = 4, // Thunderforest OpenCycleMap (/maps/tf_cycle)
    TF_TRANSPORT = 5, // Thunderforest Transport (/maps/tf_transport)
    TF_LANDSCAPE = 6, // Thunderforest Landscape (/maps/tf_landscape)
    COUNT        = 7
};

struct StationInfo {
    char callsign[12];
    char comment[80]; // 79 visible chars (avoids clipping V/USB/[MAN] on RX)
    char symbol;
    double lat;
    double lon;
    float distanceKm;
    float bearingDeg;
    int16_t rssi;
    float snr;
    bool viaInternet;
    bool canMessage;
    bool isObject;
    bool isWx;
    uint32_t lastSeenMs;
};

struct AprsMessage {
    char peer[12];
    char text[68];
    uint8_t seqNum;
    bool outgoing;
    MsgStatus status;
    uint8_t retries;
    uint32_t timestampMs;
    uint32_t nextRetryMs;
    uint32_t epochUtc;       // Epoch Unix UTC (0 si no habia reloj GPS/NTP o linea legacy de 4 col.)
};

struct WeatherData {
    bool valid;
    char callsign[12];
    float distanceKm;
    bool viaInternet;
    bool hasTemp;
    float tempC;
    bool hasHumidity;
    uint8_t humidityPct;
    bool hasPressure;
    float pressureHpa;
    bool hasWind;
    float windKmh;
    uint16_t windDirDeg;
    uint32_t updatedMs;
};

struct SystemState {
    // Posición activa resuelta
    bool hasValidPosition;
    PositionSource posSource;
    PositionMode positionMode;
    uint8_t posAmbiguity;    // 0=Exacta, 1=~185m (0.1'), 2=~1.8km (1'), 3=~18.5km (10')

    // GPS en vivo
    bool gpsValid;
    uint32_t lastGpsFixMs;
    double lat;
    double lon;
    float altitudeM;
    float speedKmh;
    float courseDeg;
    float lastValidHeading;
    uint8_t satellites;

    // Última ubicación GPS conocida
    bool hasLastGps;
    double lastGpsLat;
    double lastGpsLon;
    float lastGpsAltM;

    // Ubicación manual fija (dualidad Coordenadas <-> Maidenhead)
    double manualLat;
    double manualLon;
    float manualAltM;
    char manualGrid[8];

    // Tiempo UTC, NTP, huso horario local y registro QSO
    bool ntpSynced;
    bool timeFromGps;
    char utcTime[16];
    char localTimeStr[12];
    int8_t utcOffsetHours;
    bool qsoActive;
    char qsoStartUtc[18];
    char qsoStartLocal[10];

    uint32_t gpsBaudRate;
    uint8_t gpsBaudMode;
    uint32_t nmeaSentences;
    uint32_t lastNmeaMs;
    char maidenhead[8];

    // Energía, radios y multi-WiFi
    uint8_t batteryPct;
    bool externalPower;
    bool loraEnabled;
    bool wifiEnabled;
    bool wifiConnected;
    bool wifiScanInProgress;
    uint8_t activeWifiSlot;
    int8_t wifiRssi;
    bool aprsIsConnected;
    bool sdMounted;
    TransportMode transportMode;

    char wifiSsids[3][33];
    char wifiPasses[3][33];

    // Identidad APRS y parámetros estrictos de Radio UHF
    OperatingMode operatingMode;
    char modeSymbols[4];
    bool autoSsidByMode;
    char baseCallsign[12];
    char activeCallsign[12];
    char activeSymbol;
    char aprsComment[68]; // up to 67 chars when optional beacon fields are OFF
    uint16_t aprsPasscode;

    uint8_t loraFreqIdx;     // 0=433.775 R1/R2/R3, 1=433.900 R1/Alt1, 2=432.500 UHF Alt, 3=434.855 UHF Alt2
    uint8_t loraRegionIdx;   // 0=ITU R1 (EU/AF), 1=ITU R2 (Americas), 2=ITU R3 (APAC), 3=CUSTOM 70cm
    float loraCustomFreqMhz; // 420.000..450.000 MHz (usada cuando loraRegionIdx == 3)
    uint8_t uiLang;              // 0=ES, 1=EN (default 1=EN)
    uint8_t beaconFieldsMask;    // BCN_FLD_* bitmask (default 0x0F)
    uint8_t beaconCommentEveryN; // 1..3 full comment interval on RF (default 3)
    uint8_t loraPowerIdx;    // 0=10dBm Eco, 1=14dBm Medio, 2=17dBm Alto, 3=22dBm Max (radioaficionados)
    uint8_t aprsPathIdx;     // 0=WIDE1-1 (Std), 1=WIDE1-1,WIDE2-1 (Rural)
    uint8_t aprsIsServerIdx; // 0=rotate, 1=southamerica, 2=noam, 3=euro
    volatile bool radioConfigDirty;

    // Alertas sonoras I2S, Bloqueo físico y Emergencia SOS
    SoundAlertMode soundAlertMode;
    bool deviceLocked;
    bool sosActive;

    // Pantalla y telemetría
    bool bikeShowSpeed;
    uint8_t screenTimeoutSec;
    uint8_t screenBrightness;
    bool smartBeaconing;

    // Clima APRS Wx
    WeatherData localWx;

    // Estadísticas RF
    uint32_t loraTxCount;
    uint32_t loraRxCount;
    int16_t lastLoRaRssi;
    float lastLoRaSnr;

    // Navegación / Target y Mensajería
    char targetCallsign[12];
    bool hasTarget;
    float targetDistanceKm;
    float targetBearingDeg;
    uint16_t unreadMessages;
    char lastMsgSender[12];
    volatile bool hasNewIncomingMsg;
    volatile bool ackJustReceived;

    // Mapas offline (visor ligero)
    MapLayer mapLayer;
    char mapApiKey[48];
    bool mapViewActive;
    double mapCenterLat;
    double mapCenterLon;
    uint8_t mapZoom;
    volatile bool mapNeedsFetch;
    volatile bool mapTileUpdated;

    uint8_t modeSsids[4];          // 0=base sin sufijo, 1..15=-1..-15 (def {7,8,9,10})
    volatile uint32_t txAnimStartMs;
    volatile uint32_t txAnimUntilMs;
    volatile uint8_t txAnimKind;   // 0=nada, 1=TX (↑), 2=ACK (↓), 3=ERR (×)
    volatile uint8_t txAnimChan;   // bit0=RF, bit1=APRS-IS
};