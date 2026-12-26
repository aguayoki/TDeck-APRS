#pragma once
#include "types.h"
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>

class MessageStore {
public:
    bool begin();
    void bindSd(SemaphoreHandle_t spiMutex, bool sdMounted);

    // Gestión de estaciones cercanas
    void upsertStation(const StationInfo& st);
    void refreshDistances(double myLat, double myLon);
    size_t getStationCount();
    bool getStation(size_t idx, StationInfo& out);
    void markStationCanMessage(const char* callsign);
    bool findStation(const char* callsign, StationInfo& out);
    bool getLatestStationBySource(bool viaInternet, StationInfo& out);

    // Gestión de mensajería y conversaciones individuales
    uint8_t enqueueOutgoing(const char* peer, const char* text, uint32_t epochUtc = 0);
    bool recordIncoming(const char* peer, const char* text, uint8_t seqNum,
                        const char* rxMsgId = nullptr, uint32_t epochUtc = 0);
    bool markAcked(const char* peer, uint8_t seqNum);
    void markRejected(const char* peer, uint8_t seqNum);
    bool getNextDueRetry(AprsMessage& out, bool (*isRfPeerCb)(const char*) = nullptr);

    size_t getMessageCount();
    bool getMessage(size_t idx, AprsMessage& out);

    // Bandeja de conversaciones, lectura y borrado
    size_t getConversationCount();
    bool getConversationSummary(size_t convIdx, char* outPeer, size_t peerLen,
                                char* outPreview, size_t prevLen, uint16_t& outUnread);
    size_t getPeerMessageCount(const char* peer);
    bool getPeerMessage(const char* peer, size_t idx, AprsMessage& out);
    uint16_t markPeerRead(const char* peer);
    uint16_t deleteConversation(const char* peer);

private:
    struct RecentRxEntry {
        char peer[12];
        char msgId[6];
        char text[68];
        uint32_t tsMs;
    };

    static constexpr size_t MAX_STATIONS = 120;
    static constexpr size_t MAX_MESSAGES = 160;
    static constexpr size_t MAX_RECENT_RX = 32;
    static constexpr uint32_t DEDUP_ID_WINDOW_MS = 600000UL;   // 10 min por (peer, msgId, text)
    static constexpr uint32_t DEDUP_TEXT_WINDOW_MS = 60000UL;  // 60 s por (peer, text) sin msgId
    static constexpr uint32_t RF_RETRY_INITIAL_MS = 60000UL;   // 60 s antes del 1er reintento en rutas RF/iGate
    static constexpr uint32_t RF_MIN_RETRY_GAP_MS = 8000UL;    // 8 s min entre reintentos RF consecutivos
    static constexpr uint32_t IS_MIN_RETRY_GAP_MS = 2000UL;    // 2 s min entre reintentos APRS-IS puros

    SemaphoreHandle_t _mutex = nullptr;
    SemaphoreHandle_t _spiMutex = nullptr;
    bool _sdMounted = false;

    StationInfo* _stations = nullptr;
    size_t _stationCount = 0;

    AprsMessage* _messages = nullptr;
    bool* _msgUnread = nullptr;
    size_t _messageCount = 0;
    RecentRxEntry* _recentRx = nullptr;
    size_t _recentRxIdx = 0;
    uint32_t _lastRfRetryTxMs = 0;
    uint32_t _lastIsRetryTxMs = 0;
    uint8_t _nextSeq = 1;

    bool peerMatches(const char* msgPeer, const char* filterPeer);
    void normalizeConversationPeer(const char* rawPeer, char* outPeer, size_t len);
    void appendMessageToSd(const AprsMessage& msg);
    void rewriteHistoryToSd();
    void loadHistoryFromSd();
    void sanitizeField(const char* in, char* out, size_t len);
};