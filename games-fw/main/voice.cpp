/* Voice implementation: sanoTTS runtimes (upstream Ampixa sanoTTS,
 * GPL-3.0 project, MIT C runtimes) behind a small C API. Synthesis
 * runs on its own task into a PSRAM ring buffer while a player task
 * plays through tone.c's ES8311 speaker path.
 *
 * Two runtimes sit behind the tier switch: the tiny runtime
 * (Clear 26k / Small 9k, Piper ID space) and the E12-nano runtime
 * (Nano tier, own 62-symbol ID space, own arena in PSRAM). Phrase
 * resolution happens in the voice task against the active tier, so
 * IDs and runtime can never be mixed by a queued quality switch.
 *
 * The log line per phrase reports synthesis milliseconds versus
 * audio milliseconds, the real-time factor that decides whether a
 * tier keeps up in game.
 */

#include "voice.h"

#include "SanoTTSTiny.h"
#include "en_hfc_26k.h"
#include "en_qr_9k.h"
#include "arcade_voice_phrases.h"
#include "snt_nano.h"
#include "en_us_e12nano.h"
#include "arcade_voice_phrases_nano.h"
#include "tone.h"

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include <string.h>

static const char *TAG = "voice";

#define VOICE_RATE 24000
#define VOICE_MAX_SECONDS 4
#define VOICE_MAX_IDS 168
#define VOICE_QUEUE_DEPTH 4

/* Request kinds. Named phrases and composed announcements are
 * queued as keys/values and resolved in the voice task against the
 * tier active when they are spoken (see voice.h). */
enum {
    REQ_PHRASE = 0,       /* game/event key */
    REQ_WAVE,             /* value = wave number */
    REQ_SCORE,            /* value = score */
    REQ_RAW_IDS,          /* ids[] in the tiny (Piper) ID space */
    REQ_SET_QUALITY,      /* value = VOICE_QUALITY_* */
};

typedef struct {
    int kind;
    int value;
    char game[12];
    char event[16];
    int32_t ids[VOICE_MAX_IDS];
    int n_ids;
} voice_req_t;

static SanoTTSTiny s_tts;
static uint8_t s_arena[48 * 1024] __attribute__((aligned(16)));
static QueueHandle_t s_q;
static float *s_pcm;          /* PSRAM ring buffer (player drains it) */
static int s_ready;
static int s_quality = VOICE_QUALITY_NANO;
static int s_max_ids = VOICE_MAX_IDS;

/* Nano arena: upstream's golden rows peak at 171,008 B for a
 * 629-frame (6.7 s) utterance; our longest baked phrase peaked at
 * 92,464 B on the host. 256 KB in PSRAM covers both with margin and
 * keeps every nano byte out of internal RAM. */
#define NANO_ARENA_BYTES (256 * 1024)
static float *s_nano_arena;   /* PSRAM, 16-byte aligned */

static const char *quality_name(int quality)
{
    switch (quality) {
        case VOICE_QUALITY_NANO:  return "nano";
        case VOICE_QUALITY_SMALL: return "small";
        default:                  return "clear";
    }
}

static int begin_voice(int quality)
{
    if (quality == VOICE_QUALITY_NANO) {
        if (!s_nano_arena) {
            ESP_LOGW(TAG, "nano arena unavailable, staying on %s",
                     quality_name(s_quality));
            return -1;
        }
        s_quality = VOICE_QUALITY_NANO;
        s_max_ids = VOICE_MAX_IDS;
        ESP_LOGI(TAG, "voice quality nano: front %u B + dec %u B, arena %u B",
                 (unsigned)sizeof sanotts_nano_front_q8,
                 (unsigned)sizeof sanotts_nano_model_q8,
                 (unsigned)NANO_ARENA_BYTES);
        return 0;
    }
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
                 quality_name(quality), rc, SanoTTSTiny::errorString(rc));
        return rc;
    }
    s_quality = quality;
    s_max_ids = s_tts.maxPhonemes();
    if (s_max_ids > VOICE_MAX_IDS) s_max_ids = VOICE_MAX_IDS;
    ESP_LOGI(TAG, "voice quality %s: blob %u B, max %d phonemes",
             quality_name(quality), (unsigned)bytes, s_tts.maxPhonemes());
    return 0;
}

/* Producer/consumer playback. 1.3.0 accumulated the whole phrase
 * before playing (seconds of delay); 1.3.1 flushed fixed chunks
 * from inside the synthesis callback, sequentially, so the codec
 * starved during each synthesis gap and the voice broke up. Now
 * synthesis (this task, producer) fills a PSRAM ring as fast as
 * it can while a dedicated player task drains it at real-time
 * rate, starting with the first chunk. The ring holds the whole
 * 4 s phrase cap, so the producer rarely throttles. */
#define RING_CAP (VOICE_RATE * VOICE_MAX_SECONDS)
static portMUX_TYPE s_ring_mux = portMUX_INITIALIZER_UNLOCKED;
static int s_ring_head;
static int s_ring_tail;
static int s_ring_count;
static int s_phrase_total;
static volatile int s_stream_end;
static SemaphoreHandle_t s_idle; /* given while the player is idle */

static int pcm_cb(const float *samples, int n, void *ctx)
{
    (void)ctx;
    int pos = 0;
    while (pos < n) {
        int count;
        taskENTER_CRITICAL(&s_ring_mux);
        count = s_ring_count;
        taskEXIT_CRITICAL(&s_ring_mux);
        int room = RING_CAP - count;
        if (room <= 0) {
            vTaskDelay(pdMS_TO_TICKS(5)); /* ring full: player drains */
            continue;
        }
        int take = n - pos;
        if (take > room) take = room;
        taskENTER_CRITICAL(&s_ring_mux);
        int first = RING_CAP - s_ring_head;
        if (first > take) first = take;
        memcpy(s_pcm + s_ring_head, samples + pos, (size_t)first * sizeof(float));
        if (take > first) memcpy(s_pcm, samples + pos + first, (size_t)(take - first) * sizeof(float));
        s_ring_head = (s_ring_head + take) % RING_CAP;
        s_ring_count += take;
        taskEXIT_CRITICAL(&s_ring_mux);
        pos += take;
        s_phrase_total += take;
    }
    return 0;
}

static void player_task(void *arg)
{
    (void)arg;
    static float buf[2048];
    for (;;) {
        int count, end;
        taskENTER_CRITICAL(&s_ring_mux);
        count = s_ring_count;
        end = s_stream_end;
        taskEXIT_CRITICAL(&s_ring_mux);
        if (count == 0) {
            if (end) {
                taskENTER_CRITICAL(&s_ring_mux);
                s_stream_end = 0;
                taskEXIT_CRITICAL(&s_ring_mux);
                xSemaphoreGive(s_idle);
            }
            vTaskDelay(pdMS_TO_TICKS(4));
            continue;
        }
        int take = count > 2048 ? 2048 : count;
        taskENTER_CRITICAL(&s_ring_mux);
        int first = RING_CAP - s_ring_tail;
        if (first > take) first = take;
        memcpy(buf, s_pcm + s_ring_tail, (size_t)first * sizeof(float));
        if (take > first) memcpy(buf + first, s_pcm, (size_t)(take - first) * sizeof(float));
        s_ring_tail = (s_ring_tail + take) % RING_CAP;
        s_ring_count -= take;
        taskEXIT_CRITICAL(&s_ring_mux);
        if (tone_is_enabled()) tone_pcm_play_24k(buf, take);
    }
}

/* ---------- phrase resolution (voice task, active tier) ---------- */

static const arcade_phrase *find_phrase(const arcade_phrase *table, int count,
                                        const char *game, const char *event)
{
    for (int i = 0; i < count; i++) {
        if (strcmp(table[i].game, game) == 0 && strcmp(table[i].event, event) == 0) {
            return &table[i];
        }
    }
    return NULL;
}

static const arcade_fragment *find_fragment_in(const arcade_fragment *table, int count,
                                               const char *name)
{
    for (int i = 0; i < count; i++) {
        if (strcmp(table[i].name, name) == 0) return &table[i];
    }
    return NULL;
}

static int append_fragment(int32_t *out, int n, const arcade_fragment *table,
                           int count, const char *name)
{
    const arcade_fragment *f = find_fragment_in(table, count, name);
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

/* Append the words for value (0..9999) as fragments; returns new length. */
static int append_number(int32_t *out, int n, const arcade_fragment *table,
                         int count, int value)
{
    if (value < 0) value = 0;
    if (value > 9999) value = 9999;
    if (value >= 1000) {
        n = append_fragment(out, n, table, count, ONES[value / 1000]);
        n = append_fragment(out, n, table, count, "thousand");
        value %= 1000;
    }
    if (value >= 100) {
        n = append_fragment(out, n, table, count, ONES[value / 100]);
        n = append_fragment(out, n, table, count, "hundred");
        value %= 100;
    }
    if (value >= 20) {
        n = append_fragment(out, n, table, count, TENS[value / 10]);
        value %= 10;
        if (value > 0) n = append_fragment(out, n, table, count, ONES[value]);
    } else if (value > 0 || n == 1) {
        /* n == 1 means nothing spoken yet: say "zero" for a bare 0. */
        n = append_fragment(out, n, table, count, ONES[value]);
    }
    return n;
}

/* Resolve a request to an ID sequence in the active tier's space.
 * Returns the ID count, or 0 to drop the request. For nano phrases
 * the noise seed comes back in *seed_out (sha256 of the phrase text,
 * the upstream convention; composed lines use the sha256 of "wave"
 * or "score", matching bake_nano.py's auditions). */
static int resolve_request(const voice_req_t *r, int32_t *ids, uint64_t *seed_out)
{
    const int nano = (s_quality == VOICE_QUALITY_NANO);
    const arcade_phrase *ptable = nano ? ARCADE_PHRASES_NANO : ARCADE_PHRASES;
    const int pcount = nano ? ARCADE_PHRASE_NANO_COUNT : ARCADE_PHRASE_COUNT;
    const arcade_fragment *ftable = nano ? ARCADE_FRAGMENTS_NANO : ARCADE_FRAGMENTS;
    const int fcount = nano ? ARCADE_FRAGMENT_NANO_COUNT : ARCADE_FRAGMENT_COUNT;
    *seed_out = 0;
    switch (r->kind) {
        case REQ_PHRASE: {
            const arcade_phrase *p = find_phrase(ptable, pcount, r->game, r->event);
            if (!p) {
                ESP_LOGW(TAG, "no phrase %s/%s", r->game, r->event);
                return 0;
            }
            if (nano) {
                uint64_t seed = 0;
                if (snt_nano_sha256_seed(p->text, &seed) == 0) *seed_out = seed;
            }
            int n = p->n_ids;
            if (n > VOICE_MAX_IDS) n = VOICE_MAX_IDS;
            memcpy(ids, p->ids, (size_t)n * sizeof(int32_t));
            return n;
        }
        case REQ_WAVE: {
            int n = 0;
            ids[n++] = 1; /* BOS */
            n = append_fragment(ids, n, ftable, fcount, "wave");
            n = append_number(ids, n, ftable, fcount, r->value);
            n = append_fragment(ids, n, ftable, fcount, "incoming");
            if (n < VOICE_MAX_IDS) ids[n++] = 2; /* EOS */
            if (nano) {
                uint64_t seed = 0;
                if (snt_nano_sha256_seed("wave", &seed) == 0) *seed_out = seed;
            }
            return n;
        }
        case REQ_SCORE: {
            if (r->value <= 0) return 0; /* no spoken zero, as before */
            int n = 0;
            ids[n++] = 1; /* BOS */
            n = append_fragment(ids, n, ftable, fcount, "your_score_is");
            n = append_number(ids, n, ftable, fcount, r->value);
            if (n < VOICE_MAX_IDS) ids[n++] = 2; /* EOS */
            if (nano) {
                uint64_t seed = 0;
                if (snt_nano_sha256_seed("score", &seed) == 0) *seed_out = seed;
            }
            return n;
        }
        case REQ_RAW_IDS: {
            if (nano) {
                ESP_LOGW(TAG, "raw IDs dropped under nano (tiny ID space)");
                return 0;
            }
            int n = r->n_ids;
            if (n > s_max_ids) n = s_max_ids;
            memcpy(ids, r->ids, (size_t)n * sizeof(int32_t));
            return n;
        }
        default:
            return 0;
    }
}

static int synthesize_active(const int32_t *ids, int n_ids, uint64_t seed)
{
    if (s_quality == VOICE_QUALITY_NANO) {
        snt_nano_config cfg;
        memset(&cfg, 0, sizeof cfg);
        cfg.front_blob = sanotts_nano_front_q8;
        cfg.dec_blob = sanotts_nano_model_q8;
        cfg.arena = s_nano_arena;
        cfg.arena_size = NANO_ARENA_BYTES;
        cfg.noise_seed = seed;
        snt_nano_stats stats;
        int rc = snt_nano_synthesize(&cfg, ids, n_ids, pcm_cb, nullptr, &stats);
        if (rc == 0 && stats.arena_peak > NANO_ARENA_BYTES * 3 / 4) {
            ESP_LOGW(TAG, "nano arena peak %u B of %u B",
                     (unsigned)stats.arena_peak, (unsigned)NANO_ARENA_BYTES);
        }
        return rc;
    }
    return s_tts.synthesize(ids, n_ids, pcm_cb, nullptr);
}

static void voice_task(void *arg)
{
    (void)arg;
    voice_req_t r;
    static int32_t ids[VOICE_MAX_IDS];
    for (;;) {
        if (xQueueReceive(s_q, &r, portMAX_DELAY) != pdTRUE) continue;
        if (r.kind == REQ_SET_QUALITY) {
            begin_voice(r.value);
            continue;
        }
        if (!tone_is_enabled()) continue;
        uint64_t seed = 0;
        int n_ids = resolve_request(&r, ids, &seed);
        if (n_ids <= 0) continue;
        xSemaphoreTake(s_idle, portMAX_DELAY); /* previous phrase drained */
        taskENTER_CRITICAL(&s_ring_mux);
        s_ring_head = s_ring_tail = s_ring_count = 0;
        s_phrase_total = 0;
        s_stream_end = 0;
        taskEXIT_CRITICAL(&s_ring_mux);
        int64_t t0 = esp_timer_get_time();
        int rc = synthesize_active(ids, n_ids, seed);
        int64_t synth_ms = (esp_timer_get_time() - t0) / 1000;
        taskENTER_CRITICAL(&s_ring_mux);
        s_stream_end = 1;
        taskEXIT_CRITICAL(&s_ring_mux);
        xSemaphoreTake(s_idle, portMAX_DELAY); /* this phrase drained */
        xSemaphoreGive(s_idle);
        if (rc != 0) {
            ESP_LOGW(TAG, "synthesize (%s) rc=%d", quality_name(s_quality), rc);
            continue;
        }
        int64_t audio_ms = (int64_t)s_phrase_total * 1000 / VOICE_RATE;
        ESP_LOGI(TAG, "phrase (%s): %d ids, synth %lld ms, audio %lld ms, RTF %.2f",
                 quality_name(s_quality), n_ids, (long long)synth_ms,
                 (long long)audio_ms,
                 audio_ms > 0 ? (double)synth_ms / (double)audio_ms : 0.0);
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

    s_nano_arena = (float *)heap_caps_aligned_alloc(16, NANO_ARENA_BYTES,
                                                    MALLOC_CAP_SPIRAM);
    if (!s_nano_arena) {
        ESP_LOGW(TAG, "nano arena alloc failed: nano tier unavailable");
    }
    /* Fresh-install default is Nano; main.c queues the saved choice
     * right after init when it differs. If nano is unavailable the
     * fallback is Clear, never Small. */
    if (begin_voice(VOICE_QUALITY_NANO) != 0 &&
        begin_voice(VOICE_QUALITY_CLEAR) != 0) {
        return ESP_FAIL;
    }
    s_q = xQueueCreate(VOICE_QUEUE_DEPTH, sizeof(voice_req_t));
    if (!s_q) return ESP_ERR_NO_MEM;
    s_idle = xSemaphoreCreateBinary();
    if (!s_idle) return ESP_ERR_NO_MEM;
    xSemaphoreGive(s_idle); /* player starts out idle */
    /* Both voice tasks are pinned to core 1: the LVGL render loop
     * owns core 0 and starved synthesis there (RTF 1.43 at boot
     * degraded to 17 in-game on the first on-board run, 2026-12-25).
     * Core 1 is nearly idle.
     * Their stacks live in PSRAM (WithCaps): the player's internal
     * stack in 1.3.2 tipped the LVGL DMA draw-buffer allocation
     * (main.c buf1/buf2, ESP_ERR_NO_MEM) into a boot loop. PSRAM
     * stacks return all 24 KB to internal RAM, more margin than
     * the last working build had. */
    if (xTaskCreatePinnedToCoreWithCaps(voice_task, "voice", 16384, NULL, 6, NULL, 1,
                                        MALLOC_CAP_SPIRAM) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    if (xTaskCreatePinnedToCoreWithCaps(player_task, "voice_play", 8192, NULL, 6, NULL, 1,
                                        MALLOC_CAP_SPIRAM) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    s_ready = 1;
    ESP_LOGI(TAG, "voice ready: arena %u B", (unsigned)sizeof s_arena);
    return ESP_OK;
}

void voice_set_quality(int quality)
{
    if (!s_ready) return;
    if (quality != VOICE_QUALITY_NANO && quality != VOICE_QUALITY_SMALL) {
        quality = VOICE_QUALITY_CLEAR;
    }
    if (quality == s_quality) return;
    voice_req_t r;
    memset(&r, 0, sizeof r);
    r.kind = REQ_SET_QUALITY;
    r.value = quality;
    /* A short wait is fine here (Settings tap); dropping a switch
     * would leave the UI lying about which voice is live. */
    xQueueSend(s_q, &r, pdMS_TO_TICKS(200));
}

int voice_busy(void)
{
    if (!s_q) return 0;
    if (uxQueueMessagesWaiting(s_q) > 0) return 1;
    if (s_idle && uxSemaphoreGetCount(s_idle) == 0) return 1;
    return 0;
}

int voice_quality(void)
{
    return s_quality;
}

static void queue_req(const voice_req_t *r)
{
    /* Drop when the queue is full: never block a game. */
    xQueueSend(s_q, r, 0);
}

void voice_say_ids(const int32_t *ids, int n_ids)
{
    if (!s_ready || !ids || n_ids <= 0) return;
    if (n_ids > VOICE_MAX_IDS) n_ids = VOICE_MAX_IDS;
    voice_req_t r;
    memset(&r, 0, sizeof r);
    memcpy(r.ids, ids, (size_t)n_ids * sizeof(int32_t));
    r.n_ids = n_ids;
    r.kind = REQ_RAW_IDS;
    queue_req(&r);
}

void voice_say(const char *game, const char *event)
{
    if (!s_ready || !game || !event) return;
    voice_req_t r;
    memset(&r, 0, sizeof r);
    r.kind = REQ_PHRASE;
    strncpy(r.game, game, sizeof r.game - 1);
    strncpy(r.event, event, sizeof r.event - 1);
    queue_req(&r);
}

void voice_say_wave(int wave)
{
    if (!s_ready) return;
    voice_req_t r;
    memset(&r, 0, sizeof r);
    r.kind = REQ_WAVE;
    r.value = wave;
    queue_req(&r);
}

void voice_say_score(int score)
{
    if (!s_ready || score <= 0) return; /* no spoken zero, as before */
    voice_req_t r;
    memset(&r, 0, sizeof r);
    r.kind = REQ_SCORE;
    r.value = score;
    queue_req(&r);
}
