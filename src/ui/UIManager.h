#pragma once
#include "types.h"
#include "../core/MessageStore.h"
#include "../radio/TransportManager.h"
#include "../maps/MapManager.h"
#include "../core/ConfigManager.h"
#include "../core/AudioManager.h"
#include "../core/DebugLog.h"
#include "Strings.h"
#include <SPI.h>
#include <TFT_eSPI.h>
#include <freertos/semphr.h>

struct TileCacheSlot {
    int tx;
    int ty;
    uint8_t zoom;
    MapLayer layer;
    bool valid;
    uint16_t* pixels;
};

struct MissingTileEntry {
    uint8_t zoom;
    MapLayer layer;
    int tx;
    int ty;
    uint32_t retryAfterMs;
};

struct VisibleMapPin {
    int16_t sx;
    int16_t sy;
    char callsign[12];
};

enum SettingRowId : uint8_t {
    SET_UI_LANG = 0,
    SET_CALLSIGN,
    SET_AUTO_SSID,
    SET_SSID_WALK,
    SET_SSID_BIKE,
    SET_SSID_DRIVE,
    SET_SSID_FIXED,
    SET_SYM_WALK,
    SET_SYM_BIKE,
    SET_SYM_DRIVE,
    SET_SYM_FIXED,
    SET_COMMENT,
    SET_BCN_CMT_EVERY,
    SET_BCN_CS,
    SET_BCN_ALT,
    SET_BCN_POS_TAG,
    SET_BCN_BAT,
    SET_POS_MODE,
    SET_POS_AMBIGUITY,
    SET_MAN_GRID,
    SET_MAN_LAT,
    SET_MAN_LON,
    SET_MAN_ALT,
    SET_COPY_GPS,
    SET_TRANSPORT,
    SET_LORA,
    SET_LORA_REGION,
    SET_LORA_FREQ,
    SET_LORA_CUSTOM_FREQ,
    SET_LORA_POWER,
    SET_APRS_PATH,
    SET_APRS_SERVER,
    SET_WIFI_EN,
    SET_WIFI_SCAN,
    SET_W1_SSID,
    SET_W1_PASS,
    SET_W2_SSID,
    SET_W2_PASS,
    SET_W3_SSID,
    SET_W3_PASS,
    SET_MAP_LAYER,
    SET_MAP_API_KEY,
    SET_SMART_BCN,
    SET_SOUND_ALERT,
    SET_SCR_TIMEOUT,
    SET_SCR_BRIGHT,
    SET_GPS_BAUD,
    SET_UTC_OFFSET,
    SET_SD_SYNC,
    SET_TOTAL_COUNT
};

class UIManager {
public:
    static const char* const kQuickBots[4];
    static constexpr int kQuickBotCount = 4;
    static constexpr int kCa2rxuPresetIdx = 4;
    static constexpr int kCa3eapPresetIdx = 5;
    static constexpr int kAprsThursdayPresetIdx = 6;
    static constexpr int kApSpotPresetIdx = 7;
    static constexpr int kNewChatCustomIdx = 8;
    static constexpr int kNewChatItemCount = 9;
    static constexpr size_t kMaxChatMsgLen = 65;
    // NOTA UX: cambio dinamico size 2 (<=25) <-> size 1 (>25) en input de chat;
    // validar en pruebas de usabilidad (posible regresion futura si el salto distrae).
    static constexpr size_t kComposeSize2MaxChars = 25;
    static constexpr size_t kComposeCharsPerLine = 50;
    static constexpr size_t kMaxChatDrafts = 8;
    static constexpr uint32_t kMenuAutoReturnMs = 30000UL;

    bool begin(SemaphoreHandle_t spiMutex, SystemState* state,
               MessageStore* store, TransportManager* transport,
               MapManager* maps, ConfigManager* config, AudioManager* audio);
    void update();
    void wakeScreen();
    void sleepScreenNow();
    void applyBacklight();
    void captureScreenshotToSd();
    void drawBootStatus(const char* stepText, uint8_t progressPct, uint16_t accentColor = TFT_CYAN);
    SPIClass& getSpi() { return _tft.getSPIinstance(); }

private:
    TFT_eSPI _tft;
    TFT_eSprite _canvas = TFT_eSprite(&_tft);
    bool _useCanvas = false;

    SemaphoreHandle_t _spiMutex = nullptr;
    SystemState* _state = nullptr;
    MessageStore* _store = nullptr;
    TransportManager* _transport = nullptr;
    MapManager* _maps = nullptr;
    ConfigManager* _config = nullptr;
    AudioManager* _audio = nullptr;

    ActiveView _currentView = ActiveView::MAIN_TRACKER;

    bool _screenAsleep = false;
    uint32_t _lastActivityMs = 0;
    uint32_t _wakeGraceUntilMs = 0;
    uint32_t _sleepGuardUntilMs = 0;

    bool _debugViewActive = false;
    DebugFilter _debugFilter = DebugFilter::ALL;
    int _debugScrollOffset = 0;
    bool _debugPaused = false;
    uint32_t _lastDebugVersion = 0;

    uint8_t _mapZoom = 14;
    int32_t _mapPanX = 0;
    int32_t _mapPanY = 0;
    TileCacheSlot _tileCache[6];     // 3 columnas x 2 filas (cubre 320x180 en cualquier offset)
    MissingTileEntry _missingTiles[12];
    VisibleMapPin _visiblePins[24];
    uint8_t _visiblePinCount = 0;
    char _selectedMapCallsign[12] = "";

    int _prevTbUp = HIGH;
    int _prevTbDown = HIGH;
    int _prevTbLeft = HIGH;
    int _prevTbRight = HIGH;
    int _prevTbClick = HIGH;

    int _menuRow = 0;
    int _homeRxIdx = 0;
    int _selectedStationIdx = 0;
    StationFilter _stationFilter = StationFilter::ALL;
    bool _stationActionModal = false;
    uint8_t _stationActionOption = 0;
    StationInfo _modalStation{};

    bool _sosConfirmModal = false;
    uint8_t _sosConfirmOption = 0;

    bool _wifiScanModal = false;
    char _scannedSsids[6][33];
    int _scannedCount = 0;
    int _wifiScanRow = 0;
    uint8_t _wifiTargetSlot = 0;

    int _inboxRow = 0;
    bool _newChatModal = false;
    int _newChatBotIdx = 0;
    char _chatPeer[12] = "SMSGTE";
    String _peerEditBuf = "";
    size_t _peerCursor = 0;
    bool _editingPeer = false;
    int _chatScrollOffset = 0;
    String _composeText = "";
    size_t _composeCursor = 0;

    struct ChatDraft {
        char peer[12];
        char text[kMaxChatMsgLen + 1];
        uint8_t cursor;
        uint32_t lastUsedSeq;
        bool active;
    };
    ChatDraft _drafts[kMaxChatDrafts] = {};
    uint32_t _draftSeq = 0;

    int _settingsRow = 0;
    bool _editingSetting = false;
    bool _editingSelector = false;
    String _settingEditBuf = "";
    size_t _settingEditCursor = 0;

    char _statusToast[36] = "";
    uint32_t _toastUntilMs = 0;
    uint32_t _lastManualBeaconMs = 0;

    bool _needsFullRedraw = true;
    uint32_t _lastRenderMs = 0;

    void activateSosMode();
    void deactivateSosMode();
    void scanNearbyWifiNetworks();

    void drainKeyboardQueue();
    void registerActivity();
    void showToast(const char* msg);
    void formatDistance(float km, char* out, size_t len);
    const char* headingToCardinal(float deg);
    const char* getOperatingModeName(OperatingMode m);
    void cycleOperatingMode(int delta);
    void toggleGpsManualMode();
    void applyTransportMode(TransportMode mode);
    void cycleTransportMode();
    void recordQsoStartTime();
    void clearQsoStartTime();
    void openStationModal(const StationInfo& st);
    void executeStationModalAction(uint8_t option);
    void openMapCenteredOn(const StationInfo& st);
    void setNavigationTarget(const StationInfo& st);
    void clearNavigationTarget();
    void openChatInbox();
    void openDebugView();
    void saveDebugLogToSd();
    void selectChatPeer(const char* peer);
    void activateNewChatItem(int itemIdx);
    void sendCurrentMessage();
    void saveCurrentDraft();
    void loadDraftForPeer(const char* peer);
    void clearDraftForPeer(const char* peer);
    bool getDraftPreview(const char* peer, char* outText, size_t outLen) const;
    static int computeComposeSpans(const String& text, size_t maxChars,
                                   size_t outStart[2], size_t outEnd[2]);

    bool isEditableTextSetting(int row) const;
    size_t getEditableTextMaxLen(int row) const;
    void moveSettingCursorVertical(int dir);
    bool isActionSetting(int row) const;
    void startEditingOrActionSetting();
    void confirmEditingSelector();
    void cycleSettingValue(int delta);
    void startEditingPeer();
    void commitEditingPeer();
    void startEditingSetting();
    void commitEditingSetting();

    bool matchesStationFilter(const StationInfo& st) const;
    const char* getStationFilterShortName() const;
    const char* getStationFilterLongName() const;
    void cycleStationFilter(int delta);
    size_t getFilteredStationCount();
    bool getFilteredStation(size_t filteredIdx, StationInfo& out);

    void pollKeyboard();
    void pollTrackball();
    void pollTouch();
    void handleCharInput(char c);

    uint16_t* getCachedTile(MapLayer layer, uint8_t zoom, int tx, int ty);
    void clearTileAndMissingCache();
    void drawChevronArrow(TFT_eSprite& gfx, int cx, int cy, float bearingDeg,
                          int radius, uint16_t fillCol, uint16_t outlineCol);
    void drawAprsSymbol(TFT_eSPI& gfx, int x, int y, char sym);
    void drawTopBar(TFT_eSprite& gfx);
    void drawBottomButtons(TFT_eSprite& gfx, const char* b1, const char* b2, const char* b3, uint16_t b2Color);
    void drawStationActionModal(TFT_eSprite& gfx);
    void drawSosConfirmModal(TFT_eSprite& gfx);
    void drawNewChatModal(TFT_eSprite& gfx);
    void drawWifiScanModal(TFT_eSprite& gfx);
    void drawMainTrackerView(TFT_eSprite& gfx);
    void drawFixedShackArea(TFT_eSprite& gfx);
    void drawMenuView(TFT_eSprite& gfx);
    void drawStationListView(TFT_eSprite& gfx);
    void drawChatInboxView(TFT_eSprite& gfx);
    void drawMessagingView(TFT_eSprite& gfx);
    void drawTacticalMapView(TFT_eSprite& gfx);
    void drawSettingsView(TFT_eSprite& gfx);
    void drawDebugView(TFT_eSprite& gfx);
};