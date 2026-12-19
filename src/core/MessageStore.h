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
    uint8_t enqueueOutgoing(const char* peer, const char* text);
    void recordIncoming(const char* peer, const char* text, uint8_t seqNum);
    void markAcked(const char* peer, uint8_t seqNum);
    void markRejected(const char* peer, uint8_t seqNum);
    bool getNextDueRetry(AprsMessage& out);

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
    static constexpr size_t MAX_STATIONS = 120;
    static constexpr size_t MAX_MESSAGES = 160;

    SemaphoreHandle_t _mutex = nullptr;
    SemaphoreHandle_t _spiMutex = nullptr;
    bool _sdMounted = false;

    StationInfo* _stations = nullptr;
    size_t _stationCount = 0;

    AprsMessage* _messages = nullptr;
    bool* _msgUnread = nullptr;
    size_t _messageCount = 0;
    uint8_t _nextSeq = 1;

    bool peerMatches(const char* msgPeer, const char* filterPeer);
    void normalizeConversationPeer(const char* rawPeer, char* outPeer, size_t len);
    void appendMessageToSd(const AprsMessage& msg);
    void rewriteHistoryToSd();
    void loadHistoryFromSd();
    void sanitizeField(const char* in, char* out, size_t len);
};