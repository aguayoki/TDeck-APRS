#pragma once
#include "types.h"
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

enum class TonePattern : uint8_t {
    MSG_RX    = 0, // Doble tono ascendente (mensaje entrante)
    MSG_ACK   = 1, // Bip agudo breve (confirmación ACK)
    TX_CLICK  = 2, // Bip corto discreto (baliza TX / QSO)
    SOS_ALARM = 3  // Alerta acústica SOS (... --- ...)
};

class AudioManager {
public:
    bool begin(SystemState* state);
    void play(TonePattern pattern);

private:
    SystemState* _state = nullptr;
    QueueHandle_t _queue = nullptr;
    bool _initialized = false;

    static void audioTask(void* pvParameters);
    void playToneHz(uint16_t freqHz, uint16_t durationMs, float volume);
};