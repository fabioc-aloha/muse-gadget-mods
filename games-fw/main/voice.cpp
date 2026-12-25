/* Voice implementation: sanoTTS tiny runtime (upstream Ampixa sanoTTS,
 * GPL-3.0) behind a small C API. Synthesis runs on its own task into a
 * PSRAM buffer, then plays through tone.c's ES8311 speaker path.
 *
 * First on-board measurement matters: the log line per phrase reports
 * synthesis milliseconds versus audio milliseconds, which is the
 * real-time factor Fabio asked about in the spike.
 */

#include "voice.h"

#include "SanoTTSTiny.h"
#include "en_hfc_26k.h"
#include "en_qr_9k.h"
#include "arcade_voice_phrases.h"
#include "tone.h"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include <string.h>

static const char *TAG = "voice";

#define VOICE_RATE 24000
#define VOICE_MAX_SECONDS 4
#define VOICE_MAX_IDS 168
#define VOICE_QUEUE_DEPTH 4

typedef struct {
    int32_t ids[VOICE_MAX_IDS];
    int n_ids;
    int set_quality;          /* >= 0: control request, switch voice */
} voice_req_t;

static SanoTTSTiny s_tts;
static uint8_t s_arena[48 * 1024] __attribute__((aligned(16)));
static QueueHandle_t s_q;
static float *s_pcm;          /* PSRAM accumulation buffer */
static int s_pcm_len;
static int s_ready;
static int s_quality = VOICE_QUALITY_CLEAR;
static int s_max_ids = VOICE_MAX_IDS;

static int begin_voice(int quality)
{
    const void *blob;
    size_t bytes;
    if (quality == VOICE_QUALITY_SMALL) {
        blob = sanotts_voice_en_qr_9k;
        bytes = sizeof sanotts_voice_en_qr_9k;
    } else {
        blob = sanotts_voice_en_hfc_26k;
        bytes = sizeof sanotts_voice_en_hfc_26k;
    }
    int rc = s_tts.begin(blob, bytes, s_arena, sizeof s_arena);
    if (rc != 0) {
        ESP_LOGW(TAG, "tts begin (%s) rc=%d (%s)",
                 quality == VOICE_QUALITY_SMALL ? "small" : "clear",
                 rc, SanoTTSTiny::errorString(rc));
        return rc;
    }
    s_quality = quality;
    s_max_ids = s_tts.maxPhonemes();
    if (s_max_ids > VOICE_MAX_IDS) s_max_ids = VOICE_MAX_IDS;
    ESP_LOGI(TAG, "voice quality %s: blob %u B, max %d phonemes",
             quality == VOICE_QUALITY_SMALL ? "small" : "clear",
             (unsigned)bytes, s_tts.maxPhonemes());
    return 0;
}

/* Streaming playback: the old accumulate-then-play design made the
 * listener wait for the whole phrase to synthesize before hearing
 * anything. This callback now flushes every STREAM_CHUNK samples
 * to the speaker while synthesis continues, so the first sound
 * starts a fraction of a second after the event. The callback
 * runs in the voice task, so the blocking codec write is safe. */
#define STREAM_CHUNK 6000 /* 250 ms at 24 kHz */
static int s_played;

static int pcm_cb(const float *samples, int n, void *ctx)
{
    (void)ctx;
    int cap = VOICE_RATE * VOICE_MAX_SECONDS;
    if (s_pcm_len + n > cap) n = cap - s_pcm_len;
    if (n <= 0) return 1; /* buffer full: stop synthesis */
    memcpy(s_pcm + s_pcm_len, samples, (size_t)n * sizeof(float));
    s_pcm_len += n;
    while (s_pcm_len - s_played >= STREAM_CHUNK) {
        tone_pcm_play_24k(s_pcm + s_played, STREAM_CHUNK);
        s_played += STREAM_CHUNK;
    }
    return 0;
}

static void voice_task(void *arg)
{
    (void)arg;
    voice_req_t r;
    for (;;) {
        if (xQueueReceive(s_q, &r, portMAX_DELAY) != pdTRUE) continue;
        if (r.set_quality >= 0) {
            begin_voice(r.set_quality);
            continue;
        }
        if (!tone_is_enabled()) continue;
        s_pcm_len = 0;
        s_played = 0;
        int64_t t0 = esp_timer_get_time();
        int rc = s_tts.synthesize(r.ids, r.n_ids, pcm_cb, nullptr);
        int64_t synth_ms = (esp_timer_get_time() - t0) / 1000;
        if (rc != 0) {
            ESP_LOGW(TAG, "synthesize rc=%d (%s)", rc, SanoTTSTiny::errorString(rc));
            continue;
        }
        int64_t audio_ms = (int64_t)s_pcm_len * 1000 / VOICE_RATE;
        ESP_LOGI(TAG, "phrase: %d ids, synth %lld ms, audio %lld ms, RTF %.2f",
                 r.n_ids, (long long)synth_ms, (long long)audio_ms,
                 audio_ms > 0 ? (double)synth_ms / (double)audio_ms : 0.0);
        if (s_pcm_len > s_played) tone_pcm_play_24k(s_pcm + s_played, s_pcm_len - s_played);
    }
}

esp_err_t voice_init(void)
{
    s_pcm = (float *)heap_caps_malloc((size_t)VOICE_RATE * VOICE_MAX_SECONDS * sizeof(float),
                                      MALLOC_CAP_SPIRAM);
    if (!s_pcm) {
        s_pcm = (float *)heap_caps_malloc((size_t)VOICE_RATE * VOICE_MAX_SECONDS * sizeof(float),
                                          MALLOC_CAP_INTERNAL);
    }
    if (!s_pcm) return ESP_ERR_NO_MEM;

    if (begin_voice(VOICE_QUALITY_CLEAR) != 0) return ESP_FAIL;
    s_q = xQueueCreate(VOICE_QUEUE_DEPTH, sizeof(voice_req_t));
    if (!s_q) return ESP_ERR_NO_MEM;
    /* Pinned to core 1: the LVGL render loop owns core 0 and starved
     * synthesis there (RTF 1.43 at boot degraded to 17 in-game on the
     * first on-board run, 2026-12-25). Core 1 is nearly idle. */
    if (xTaskCreatePinnedToCore(voice_task, "voice", 16384, NULL, 6, NULL, 1) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    s_ready = 1;
    ESP_LOGI(TAG, "voice ready: arena %u B", (unsigned)sizeof s_arena);
    return ESP_OK;
}

void voice_set_quality(int quality)
{
    if (!s_ready) return;
    if (quality != VOICE_QUALITY_SMALL) quality = VOICE_QUALITY_CLEAR;
    voice_req_t r;
    memset(&r, 0, sizeof r);
    r.set_quality = quality;
    /* A short wait is fine here (Settings tap); dropping a switch
     * would leave the UI lying about which voice is live. */
    xQueueSend(s_q, &r, pdMS_TO_TICKS(200));
}

int voice_quality(void)
{
    return s_quality;
}

void voice_say_ids(const int32_t *ids, int n_ids)
{
    if (!s_ready || !ids || n_ids <= 0) return;
    if (n_ids > s_max_ids) n_ids = s_max_ids;
    voice_req_t r;
    memset(&r, 0, sizeof r);
    memcpy(r.ids, ids, (size_t)n_ids * sizeof(int32_t));
    r.n_ids = n_ids;
    r.set_quality = -1;
    xQueueSend(s_q, &r, 0); /* drop when the queue is full: never block a game */
}

void voice_say(const char *game, const char *event)
{
    if (!game || !event) return;
    for (int i = 0; i < ARCADE_PHRASE_COUNT; i++) {
        if (strcmp(ARCADE_PHRASES[i].game, game) == 0 &&
            strcmp(ARCADE_PHRASES[i].event, event) == 0) {
            voice_say_ids(ARCADE_PHRASES[i].ids, ARCADE_PHRASES[i].n_ids);
            return;
        }
    }
    ESP_LOGW(TAG, "no phrase %s/%s", game, event);
}

/* ---------- number composition from fragments ---------- */

static const arcade_fragment *find_fragment(const char *name)
{
    for (int i = 0; i < ARCADE_FRAGMENT_COUNT; i++) {
        if (strcmp(ARCADE_FRAGMENTS[i].name, name) == 0) return &ARCADE_FRAGMENTS[i];
    }
    return NULL;
}

static int append_fragment(int32_t *out, int n, const char *name)
{
    const arcade_fragment *f = find_fragment(name);
    if (!f) return n;
    for (int i = 0; i < f->n_ids && n < VOICE_MAX_IDS - 1; i++) out[n++] = f->ids[i];
    return n;
}

static const char *const ONES[] = {
    "zero", "one", "two", "three", "four", "five", "six", "seven", "eight",
    "nine", "ten", "eleven", "twelve", "thirteen", "fourteen", "fifteen",
    "sixteen", "seventeen", "eighteen", "nineteen",
};
static const char *const TENS[] = {
    "", "", "twenty", "thirty", "forty", "fifty", "sixty", "seventy",
    "eighty", "ninety",
};

/* Append the words for n (0..9999) as fragments; returns the new length. */
static int append_number(int32_t *out, int n, int value)
{
    if (value < 0) value = 0;
    if (value > 9999) value = 9999;
    if (value >= 1000) {
        n = append_fragment(out, n, ONES[value / 1000]);
        n = append_fragment(out, n, "thousand");
        value %= 1000;
    }
    if (value >= 100) {
        n = append_fragment(out, n, ONES[value / 100]);
        n = append_fragment(out, n, "hundred");
        value %= 100;
    }
    if (value >= 20) {
        n = append_fragment(out, n, TENS[value / 10]);
        value %= 10;
        if (value > 0) n = append_fragment(out, n, ONES[value]);
    } else if (value > 0 || n == 1) {
        /* n == 1 means nothing spoken yet: say "zero" for a bare 0. */
        n = append_fragment(out, n, ONES[value]);
    }
    return n;
}

void voice_say_wave(int wave)
{
    int32_t ids[VOICE_MAX_IDS];
    int n = 0;
    ids[n++] = 1; /* BOS */
    n = append_fragment(ids, n, "wave");
    n = append_number(ids, n, wave);
    n = append_fragment(ids, n, "incoming");
    if (n < VOICE_MAX_IDS) ids[n++] = 2; /* EOS */
    voice_say_ids(ids, n);
}

void voice_say_score(int score)
{
    if (score <= 0) return; /* no "zero" fragment is baked */
    int32_t ids[VOICE_MAX_IDS];
    int n = 0;
    ids[n++] = 1; /* BOS */
    n = append_fragment(ids, n, "your_score_is");
    n = append_number(ids, n, score);
    if (n < VOICE_MAX_IDS) ids[n++] = 2; /* EOS */
    voice_say_ids(ids, n);
}
