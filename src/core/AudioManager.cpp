#include "AudioManager.h"
#include "pin_config.h"
#include <driver/i2s.h>
#include <cmath>

static constexpr int kSampleRate = 16000;

bool AudioManager::begin(SystemState* state) {
    _state = state;

    i2s_config_t cfg{};
    cfg.mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_TX);
    cfg.sample_rate = kSampleRate;
    cfg.bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT;
    cfg.channel_format = I2S_CHANNEL_FMT_RIGHT_LEFT;
    cfg.communication_format = I2S_COMM_FORMAT_STAND_I2S;
    cfg.intr_alloc_flags = ESP_INTR_FLAG_LEVEL1;
    cfg.dma_buf_count = 4;
    cfg.dma_buf_len = 256;
    cfg.use_apll = false;
    cfg.tx_desc_auto_clear = true;

    i2s_pin_config_t pins{};
    pins.bck_io_num = I2S_BCK_PIN;
    pins.ws_io_num = I2S_WS_PIN;
    pins.data_out_num = I2S_DOUT_PIN;
    pins.data_in_num = I2S_PIN_NO_CHANGE;

    if (i2s_driver_install(I2S_NUM_0, &cfg, 0, nullptr) != ESP_OK) {
        return false;
    }
    if (i2s_set_pin(I2S_NUM_0, &pins) != ESP_OK) {
        return false;
    }
    i2s_zero_dma_buffer(I2S_NUM_0);

    _queue = xQueueCreate(6, sizeof(TonePattern));
    _initialized = (_queue != nullptr);

    if (_initialized) {
        xTaskCreatePinnedToCore(audioTask, "AudioTask", 3072, this, 1, nullptr, 0);
    }
    return _initialized;
}

void AudioManager::play(TonePattern pattern) {
    if (!_initialized || !_state) return;
    if (_state->soundAlertMode == SoundAlertMode::MUTE) return;

    if (_state->soundAlertMode == SoundAlertMode::MSG_ONLY) {
        if (pattern != TonePattern::MSG_RX && pattern != TonePattern::SOS_ALARM) {
            return;
        }
    }

    xQueueSend(_queue, &pattern, 0);
}

void AudioManager::playToneHz(uint16_t freqHz, uint16_t durationMs, float volume) {
    size_t totalSamples = ((size_t)kSampleRate * durationMs) / 1000;
    size_t fadeSamples = (size_t)kSampleRate / 200; // 5 ms fade-in / fade-out
    int16_t stereoBuf[128 * 2];
    size_t idx = 0;

    float phase = 0.0f;
    float phaseInc = (2.0f * (float)M_PI * freqHz) / (float)kSampleRate;

    while (idx < totalSamples) {
        size_t chunk = min((size_t)128, totalSamples - idx);
        for (size_t i = 0; i < chunk; i++) {
            size_t pos = idx + i;
            float env = 1.0f;
            if (pos < fadeSamples) {
                env = (float)pos / (float)fadeSamples;
            } else if (pos > (totalSamples - fadeSamples)) {
                env = (float)(totalSamples - pos) / (float)fadeSamples;
            }
            int16_t sample = (int16_t)(sinf(phase) * 14000.0f * volume * env);
            stereoBuf[i * 2] = sample;
            stereoBuf[i * 2 + 1] = sample;
            phase += phaseInc;
            if (phase >= 2.0f * (float)M_PI) phase -= 2.0f * (float)M_PI;
        }
        size_t written = 0;
        i2s_write(I2S_NUM_0, stereoBuf, chunk * 4, &written, portMAX_DELAY);
        idx += chunk;
    }
    i2s_zero_dma_buffer(I2S_NUM_0);
}

void AudioManager::audioTask(void* pvParameters) {
    AudioManager* self = (AudioManager*)pvParameters;
    TonePattern pat;

    for (;;) {
        if (xQueueReceive(self->_queue, &pat, portMAX_DELAY) == pdTRUE) {
            switch (pat) {
                case TonePattern::MSG_RX:
                    self->playToneHz(880, 90, 0.75f);
                    vTaskDelay(pdMS_TO_TICKS(35));
                    self->playToneHz(1320, 130, 0.80f);
                    break;
                case TonePattern::MSG_ACK:
                    self->playToneHz(1560, 70, 0.60f);
                    break;
                case TonePattern::TX_CLICK:
                    self->playToneHz(1040, 40, 0.45f);
                    break;
                case TonePattern::SOS_ALARM:
                    for (int i = 0; i < 3; i++) {
                        self->playToneHz(1200, 75, 0.90f);
                        vTaskDelay(pdMS_TO_TICKS(55));
                    }
                    vTaskDelay(pdMS_TO_TICKS(90));
                    for (int i = 0; i < 3; i++) {
                        self->playToneHz(1200, 200, 0.90f);
                        vTaskDelay(pdMS_TO_TICKS(55));
                    }
                    break;
            }
        }
    }
}