/* Tone playback through the BSP's ES8311 speaker path, mirroring the
 * Muse firmware's speaker capability: a queue and a worker task, so
 * callers never block; sine bursts with raised-cosine fades so they
 * don't click. */

#include "tone.h"
#include "bsp/esp32_s3_touch_amoled_1_75c.h"
#include "esp_codec_dev.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include <math.h>

#define TONE_RATE 16000

typedef struct {
    float hz, ms, volume;
} tone_req_t;

static esp_codec_dev_handle_t s_spk;
static QueueHandle_t s_q;

static void tone_task(void *arg)
{
    (void)arg;
    static int16_t buf[TONE_RATE / 10 * 2];   /* 100 ms, stereo */
    tone_req_t r;
    for (;;) {
        if (xQueueReceive(s_q, &r, portMAX_DELAY) != pdTRUE) continue;
        int total = (int)(TONE_RATE * r.ms / 1000.0f);
        float amp = r.volume / 100.0f * 0.5f * 32767.0f;
        float phase = 0.0f;
        float dphase = 2.0f * 3.14159265f * r.hz / TONE_RATE;
        int done = 0;
        while (done < total) {
            int n = total - done;
            if (n > TONE_RATE / 10) n = TONE_RATE / 10;
            for (int i = 0; i < n; i++) {
                int pos = done + i;
                float env = 1.0f;
                int fade = TONE_RATE * 5 / 1000;
                if (pos < fade) env = 0.5f - 0.5f * cosf(3.14159265f * pos / fade);
                else if (total - pos < fade) env = 0.5f - 0.5f * cosf(3.14159265f * (total - pos) / fade);
                int16_t s = (int16_t)(amp * env * sinf(phase));
                phase += dphase;
                buf[2 * i] = s;
                buf[2 * i + 1] = s;
            }
            esp_codec_dev_write(s_spk, buf, n * 4);
            done += n;
        }
    }
}

esp_err_t tone_init(void)
{
    s_spk = bsp_audio_codec_speaker_init();
    if (!s_spk) return ESP_ERR_NOT_FOUND;
    esp_codec_dev_sample_info_t fs = {
        .sample_rate = TONE_RATE,
        .channel = 2,
        .bits_per_sample = 16,
    };
    esp_err_t err = esp_codec_dev_open(s_spk, &fs);
    if (err != ESP_OK) return err;
    esp_codec_dev_set_out_vol(s_spk, 70);
    s_q = xQueueCreate(8, sizeof(tone_req_t));
    if (!s_q || xTaskCreate(tone_task, "tone", 4096, NULL, 5, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

static int s_tone_enabled = 1;

void tone_set_enabled(int on)
{
    s_tone_enabled = on;
}

void tone_play(float hz, float ms, float volume)
{
    if (!s_tone_enabled) return;
    if (!s_q) return;
    if (hz < 100.0f) hz = 100.0f;
    if (hz > 8000.0f) hz = 8000.0f;
    if (ms < 1.0f) ms = 1.0f;
    if (ms > 2000.0f) ms = 2000.0f;
    if (volume < 0.0f) volume = 0.0f;
    if (volume > 100.0f) volume = 100.0f;
    if (volume == 0.0f) return;
    tone_req_t r = { hz, ms, volume };
    xQueueSend(s_q, &r, 0);
}
