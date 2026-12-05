/* On-board model: manoeuvre recogniser + estimator (ESP-DL), fed from the OBD poll loop.
 *
 * Two models are embedded in flash and one runs at a time: CarMind E.V (the default) and, with CONFIG_CARMIND_REV_ENABLE,
 * CarMind R.E.V, about half the size, which also outputs its 64-value feature z for on-board fuel learning (rev_task.h).
 * The desktop app switches between them over USB (ml_select_model); the choice is kept in NVS (namespace "ml", key "model").
 *
 * ml_feed() is called for every logged row and builds 1 s bins of the 10 pattern-layer channels.
 * ml_window_closed() is called when the pattern layer closes a 10 s window: it builds the model input from the last
 * ML_WINDOW seconds and hands it to the inference task through a message buffer, so the OBD task never waits on the
 * model. The inference task writes one line per window to sNNNNNN.ml.csv (keyed by window_seq, joins to the .pat).
 * If an input is still queued when the next one arrives, the new one is dropped and counted (soft real-time: the
 * deadline is the next window, a late answer is worth less than a fresh one later).
 */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include "status.h"

/* Internal RAM a load took, for the log: free before less free after. On the S31 it is clamped at 0 (free can grow while a
   model loads, and the unsigned difference then wrapped to about 4 GB); the S3 keeps its old expression for now. */
#if CONFIG_IDF_TARGET_ESP32S31
#define ML_RAM_DELTA(before, after) ((unsigned)((before) > (after) ? (before) - (after) : 0))
#else
#define ML_RAM_DELTA(before, after) ((unsigned)((before) - (after)))
#endif

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { ML_MODEL_EV = 0, ML_MODEL_REV = 1, ML_MODEL_COUNT } ml_model_id_t;
const char *ml_model_key(int id);        /* "ev", "rev" */
const char *ml_model_name(int id);       /* "CarMind E.V", "CarMind R.E.V" */
bool ml_model_available(int id);         /* built into this firmware */
int  ml_model_active(void);              /* the selected model; before ml_init the one a new board starts on */
const char *ml_model_version(int id);    /* first 12 hex of the model file's sha256, "" when not built in */
const char *ml_model_target(int id);     /* the chip the model file was exported for ("esp32s3", "esp32s31") */
/* The loaded model's self-test at load (CONFIG_CARMIND_ML_SELFTEST): 1 = its outputs on the embedded test input are within
   1 LSB of ESP-PPQ's PC simulation, 0 = further off, -1 = not run. */
int  ml_selftest_state(void);
/* Switch models: unload the running one, load the other from flash, keep the choice in NVS. Writes NVS, so call it from a task
   with an internal-RAM stack (the USB door), and only while parked. If the new model does not load, the old one is loaded back
   and false is returned with the reason in why. */
bool ml_select_model(int id, char *why, size_t why_n);
/* R.E.V learning can run: R.E.V selected and loaded, with a 64-value "z" output, and not in safe mode. */
bool ml_rev_active(void);
#if CONFIG_IDF_TARGET_ESP32S31
/* ESP-Mosaico: R.E.V and E.V both learn, so ml_rev_active() means "the loaded model has z" there. What the learners need from
   model id: its factory fuel head w0 [z, 1], its id (which every learned state carries) and its estimate scaling. False when
   that model has no z in this build. */
bool ml_learn_params(int id, const float **w0, uint32_t *prior_id, const float **est_mean, const float **est_std);
#endif

/* What the OBD task knows about the window it is about to feed (rev_task.c): the measured fuel label for the last 5 s and the
   physics estimate for the same 5 s, both in L/h. Same task as ml_feed(), so no lock. */
#if CONFIG_IDF_TARGET_ESP32S31
typedef struct {
    bool label_ok; float label_lph; bool phys_ok; float phys_lph;
    bool tq_ok; float tq_nm;      /* REV-SeOL's torque witness: physics torque from PID 0x62, the fuel rate or MAF */
} ml_rev_in_t;
#else
typedef struct { bool label_ok; float label_lph; bool phys_ok; float phys_lph; } ml_rev_in_t;
#endif
void ml_set_rev_inputs(const ml_rev_in_t *in);
#if CONFIG_CARMIND_REV_AOL
/* REV-SeOL (CONFIG_CARMIND_REV_AOL, ESP-Mosaico only): a drive started with this car (VIN, may be empty); its learned state is chosen by a
   hash of the VIN, so the VIN itself never becomes a file name. OBD task. */
void ml_aol_car(const char *vin);
/* The same for a car without a VIN, keyed on its calibration (car_id.h); "" = not identified: the drive runs with the
   generic models and REV-SeOL neither loads, learns nor saves a state. OBD task. */
void ml_aol_car_key(const char *key);
#endif

void ml_init(void);
void ml_feed(const obd_values_t *v, int64_t now_ms);
void ml_window_closed(uint32_t window_seq, int64_t start_ms, int64_t end_ms);
/* Resets the 1 s history, e.g. when a new adapter session starts. */
void ml_reset_history(void);
/* The drive ended: stop expecting model runs and drop the window history. */
void ml_drive_ended(void);
/* Free the model and load it back later (saves about 75 KB of PSRAM); safe while the task runs. Unused by default. */
void ml_unload(void);
bool ml_load(void);
/* Pause without freeing: feeding, windows and inference stop, the model stays resident (no reload, no allocation). */
void ml_set_paused(bool paused);

typedef struct {
    bool     ready;
    uint32_t windows, dropped, failed;
    uint32_t last_us, max_us;
    int      last_class;          /* index into ML_CLASSES, -1 before the first window */
    float    last_prob;
    float    last_est[3];         /* brake pressure bar, flywheel torque Nm, fuel rate L/h of the last inference */
    int64_t  last_at_ms;          /* esp_timer time of the last inference, 0 before the first */
    /* appended for R.E.V: zero-initialised for E.V */
    int      model;               /* ml_model_id_t of the loaded model */
    bool     z_ok;                /* the loaded model has a usable z output */
    bool     learned_ok;          /* learned_lph and prior_lph are from the last inference (MAF hidden when MAF was there) */
    float    learned_lph, prior_lph;
    uint32_t pass2_us;            /* the MAF-hidden second pass of the last inference, 0 when MAF was not in the window */
    uint32_t selftest_us;         /* one timed run of the loaded model at load */
#if CONFIG_CARMIND_REV_AOL
    /* appended for REV-SeOL: last_class, last_prob, last_est[1] and learned_lph are REV-SeOL's when aol_on */
    bool     aol_on;
    uint32_t aol_fuel_updates;    /* fuel head updates of the car in use: rev_task lets the picker choose "learned" from 150 */
#endif
} ml_stats_t;
void ml_get_stats(ml_stats_t *out);
/* Class probabilities of the last window, in ML_CLASSES order. Returns how many were written, 0 before the first window. */
int  ml_get_last_probs(float *out, int max);

#ifdef __cplusplus
}
#endif
