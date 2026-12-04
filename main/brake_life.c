/* brake_life: see brake_life.h. */
#include "brake_life.h"
#include <math.h>
#include <string.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "nvs.h"

static const char *TAG = "brake";

#define A_NONFRICTION   0.6f            /* m/s^2: drag + rolling + engine braking on their own (assumption, calibrated out) */
#define A_HARD_DECEL    1.2f            /* m/s^2: beyond this the pads are working even if the braking class is late */
#define BL_LIFE_DEFAULT 3.5e6f          /* J/kg: ~50,000 km at ~70 J/kg per km of mixed driving (estimate until calibrated) */
#define BL_MIN_INTERVAL 0.2f            /* a recorded interval under 20 % of the default is a mis-tap, not a pad life */
#define BL_SAVE_S       300             /* during a drive: save at most every 5 min; at the drive's end at once */
#define BL_MAGIC        0x424B4C31u     /* "BKL1" */

typedef struct {
    uint32_t magic, ver;
    float    e_since, km_since, life_e;
    uint32_t hard_since, n_changes;
    uint8_t  recorded, calibrated, n_cal, hist_n;
    int64_t  change_epoch_s;
    float    hist_km[BL_HIST];
    int64_t  hist_epoch[BL_HIST];
} bl_store_t;

static bl_store_t s_b;
static bool s_loaded, s_dirty;
static volatile bool s_req;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static float s_prev_v = -1;            /* m/s at the previous sample, -1 = none */
static int64_t s_prev_us, s_last_save_us;

static void defaults(void)
{
    memset(&s_b, 0, sizeof s_b);
    s_b.magic = BL_MAGIC;
    s_b.ver = 1;
    s_b.life_e = BL_LIFE_DEFAULT;
}

void brake_life_init(void)
{
    defaults();
    nvs_handle_t h;
    if (nvs_open("brake", NVS_READONLY, &h) == ESP_OK) {
        bl_store_t t;
        size_t n = sizeof t;
        if (nvs_get_blob(h, "life", &t, &n) == ESP_OK && n == sizeof t && t.magic == BL_MAGIC && t.ver == 1 &&
            isfinite(t.e_since) && t.life_e > 0) {
            s_b = t;
            s_loaded = true;
        }
        nvs_close(h);
    }
    ESP_LOGI(TAG, "pad wear %s: %.0f J/kg of %.0f (%s), %.0f km since %s", s_loaded ? "restored" : "new",
             (double)s_b.e_since, (double)s_b.life_e, s_b.calibrated ? "calibrated" : "estimate", (double)s_b.km_since,
             s_b.recorded ? "the last recorded change" : "tracking began");
}

static void save(void)
{
    bl_store_t t;
    portENTER_CRITICAL(&s_mux);
    t = s_b;
    s_dirty = false;
    portEXIT_CRITICAL(&s_mux);
    nvs_handle_t h;
    esp_err_t e = nvs_open("brake", NVS_READWRITE, &h);
    if (e == ESP_OK) {
        e = nvs_set_blob(h, "life", &t, sizeof t);
        if (e == ESP_OK) e = nvs_commit(h);
        nvs_close(h);
    }
    s_last_save_us = esp_timer_get_time();
    if (e != ESP_OK) { ESP_LOGW(TAG, "save: %s", esp_err_to_name(e)); s_dirty = true; }
}

void brake_life_sample(float kph, bool braking)
{
    int64_t now = esp_timer_get_time();
    float v = kph > 0 ? kph / 3.6f : 0;
    float dt = s_prev_v >= 0 ? (float)(now - s_prev_us) / 1e6f : 0;
    if (dt > 0.2f && dt < 5.0f) {                         /* no integration across a gap in the samples */
        float vm = 0.5f * (v + s_prev_v), a = (s_prev_v - v) / dt;   /* a > 0: slowing down */
        float de = (braking || a > A_HARD_DECEL) && a > A_NONFRICTION ? vm * (a - A_NONFRICTION) * dt : 0;
        portENTER_CRITICAL(&s_mux);
        s_b.km_since += vm * dt / 1000.0f;
        s_b.e_since += de;
        s_dirty = true;
        portEXIT_CRITICAL(&s_mux);
    }
    s_prev_v = v;
    s_prev_us = now;
}

void brake_life_hard(void)
{
    portENTER_CRITICAL(&s_mux);
    s_b.hard_since++;
    s_dirty = true;
    portEXIT_CRITICAL(&s_mux);
}

void brake_life_record_change(void) { s_req = true; }

void brake_life_service(bool driving)
{
    if (!driving) s_prev_v = -1;                         /* the next drive starts a fresh speed trace */
    if (s_req) {
        s_req = false;
        time_t t = time(NULL);
        portENTER_CRITICAL(&s_mux);
        if (s_b.recorded) {                              /* the pads just taken off: one complete, measured life */
            memmove(&s_b.hist_km[1], &s_b.hist_km[0], sizeof s_b.hist_km[0] * (BL_HIST - 1));
            memmove(&s_b.hist_epoch[1], &s_b.hist_epoch[0], sizeof s_b.hist_epoch[0] * (BL_HIST - 1));
            s_b.hist_km[0] = s_b.km_since;
            s_b.hist_epoch[0] = s_b.change_epoch_s;
            if (s_b.hist_n < BL_HIST) s_b.hist_n++;
            if (s_b.e_since >= BL_MIN_INTERVAL * BL_LIFE_DEFAULT) {   /* running mean over the measured intervals */
                s_b.life_e = s_b.calibrated ? (s_b.life_e * s_b.n_cal + s_b.e_since) / (float)(s_b.n_cal + 1) : s_b.e_since;
                if (s_b.n_cal < 255) s_b.n_cal++;
                s_b.calibrated = 1;
            }
        }
        s_b.e_since = 0;
        s_b.km_since = 0;
        s_b.hard_since = 0;
        s_b.recorded = 1;
        s_b.n_changes++;
        s_b.change_epoch_s = t > 1767225600 ? (int64_t)t : 0;   /* 2026-01-01: no clock yet means no date */
        portEXIT_CRITICAL(&s_mux);
        ESP_LOGI(TAG, "pad change recorded (#%lu), life budget %.0f J/kg (%s)", (unsigned long)s_b.n_changes,
                 (double)s_b.life_e, s_b.calibrated ? "calibrated" : "estimate");
        save();
        return;
    }
    if (s_dirty && (!driving || esp_timer_get_time() - s_last_save_us > (int64_t)BL_SAVE_S * 1000000)) save();
}

void brake_life_get(brake_life_view_t *o)
{
    bl_store_t b;
    portENTER_CRITICAL(&s_mux);
    b = s_b;
    portEXIT_CRITICAL(&s_mux);
    memset(o, 0, sizeof *o);
    o->loaded = s_loaded;
    o->e_since = b.e_since;
    o->km_since = b.km_since;
    o->hard_since = b.hard_since;
    o->life_e = b.life_e > 0 ? b.life_e : BL_LIFE_DEFAULT;
    o->wear_pct = 100.0f * b.e_since / o->life_e;
    o->calibrated = b.calibrated;
    o->recorded = b.recorded;
    o->change_epoch_s = b.change_epoch_s;
    o->n_changes = b.n_changes;
    float rate = b.km_since > 20.0f ? b.e_since / b.km_since : 0;   /* J/kg per km of this owner's braking */
    o->km_to_service = rate > 0 ? fmaxf(0, (o->life_e - b.e_since) / rate) : -1;
    o->hist_n = b.hist_n;
    memcpy(o->hist_km, b.hist_km, sizeof o->hist_km);
    memcpy(o->hist_epoch, b.hist_epoch, sizeof o->hist_epoch);
}
