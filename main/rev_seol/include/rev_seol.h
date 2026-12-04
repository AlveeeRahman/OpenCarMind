/* CarMind REV-SeOL: the Edge-SeOL learning model on top of the frozen CarMind model, live in the car.
 *
 * The Edge-SeOL learning model ships as a compiled library for now (lib/<chip>/librev_seol.a, one per board) and will
 * be published and open sourced soon. This header is its whole interface.
 *
 * What it does: on every window it keeps learning the class, torque and fuel answers for the car in use, with no labels
 * from a person. Its teachers are a rule-based judge from speed and throttle, time, the MAF or fuel-rate reading and
 * the measured or physics torque. Brake pressure stays frozen. One state per car on the card, named by a hash of the
 * VIN (the VIN itself is never stored), saved at drive end, every 5 minutes and at power-off.
 *
 * Threads: the judge calls come from the OBD task; aol_glue_window from the ML task; aol_glue_info from any task. */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

#define AOL_C      4               /* classes: stopped, braking, accelerating, cruising */
#define AOL_Z      64              /* the frozen model's z output */
#define AOL_CAL    128             /* windows a new car spends calibrating before anything is learned */

/* One window's answer. The fields marked "unused" are kept so the layout matches the library. */
typedef struct {
    float s[AOL_C];                /* the class answer shown (the frozen model's P before the learner is ready) */
    bool  t_ready, t_taught;       /* unused */
    float tq_inst[AOL_C];          /* unused */
    float sh[AOL_C];               /* unused */
    bool  s_taught, s_ctx, s_ready;
    float s_rho, s_kappa;          /* the judge's trust and the learner's own reliability, 0..1 */
    float fuel_lph, torque_nm;     /* the learned heads; the frozen model's own values before they can answer */
    bool  fuel_taught, torque_taught;
} aol_out_t;

/* Counters of the car in use, for the screens and REV-STATUS. */
typedef struct {
    bool     have;                 /* a car state is in use */
    bool     ready;                /* past the calibration windows */
    uint32_t windows, fuel_updates, torque_updates;
    uint32_t t_windows, t_updates, t_revived;   /* unused */
    uint32_t seol_updates, seol_ctx, seol_revived;
    float    seol_rho, seol_kappa;
    char     file[40];             /* state file name, no directory */
    int8_t   cls, cls0;            /* the last window: learned class and the frozen model's (-1: none yet) */
    float    fuel, fuel0;          /* L/h: learned and frozen (NAN: none yet) */
    float    tq, tq0;              /* Nm: learned and frozen (NAN: none yet) */
    uint32_t seen, changed;        /* this drive: windows with the learner ready, and how many changed the class */
} aol_info_t;

void aol_glue_init(void);                                         /* ML init, before the ML task starts */
void aol_glue_car(int model_year, const char *car_id);           /* OBD task: a drive started, the car whose state to use */
void aol_glue_drive_ended(void);                                  /* OBD task: save the car's state now */
/* The frozen network under the learner changed (a model switch while parked): each network keeps its own state per car.
   net_id: first 4 bytes of the model file's sha256. est_mean / est_std: static tables. Any task. */
void aol_glue_network(bool ev, uint32_t net_id, const float est_mean[3], const float est_std[3]);
void aol_glue_flush(uint32_t timeout_ms);                         /* power-off: save before the card is unmounted */
/* ML task, one window: P, the estimates (brake bar, torque Nm, fuel L/h), the MAF-hidden fuel estimate, z of both
   passes, the judge symbol (-1 undecided), the fuel label (-1 none), the torque witness (NAN none), the window's end. */
void aol_glue_window(const float P[AOL_C], const float est[3], float fuel2, const float z1[AOL_Z], const float z2[AOL_Z],
                     int judge, float fuel_label, float torque_witness, int64_t end_ms, aol_out_t *out);
void aol_glue_info(aol_info_t *o);

/* The rule-based judge (OBD task): reset at each drive, one call per OBD row, one symbol per window. */
void rsl_judge_reset(void);
void rsl_judge_row(int64_t t_ms, float kph, float throttle_pct, int fuel_status);
int  rsl_judge_window(int64_t end_ms, bool diesel);              /* class index 0..3, or -1 undecided */

/* Layout check: the firmware compares this with REV_SEOL_ABI at start-up and keeps the learner off on a mismatch. */
uint32_t rsl_abi(void);
#define REV_SEOL_ABI (((uint32_t)sizeof(aol_out_t) << 16) | (uint32_t)sizeof(aol_info_t))

#ifdef __cplusplus
}
#endif
