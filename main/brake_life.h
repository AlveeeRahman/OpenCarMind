/* brake_life: brake pad wear from the drive's own speed trace, since the driver's last recorded pad change.
 *
 * Wear model (Archard: wear volume is proportional to friction work). Per second while the board's braking class is on
 * or the car decelerates hard, the energy the pads absorb per kilogram of car is
 *     e += v_mean * max(0, a - A_NONFRICTION) * dt          [J/kg = m^2/s^2]
 * where a is the measured deceleration from the speed PID and A_NONFRICTION the part that drag, rolling resistance and
 * engine braking supply on their own. The absolute scale does not need to be right: wear % is that energy over a life
 * budget, and the budget is replaced by the energy the driver's own pads took between two recorded changes. Until then it
 * is an estimate (BL_LIFE_DEFAULT, about 50,000 km of mixed driving), and the screen says so.
 *
 * Threads: the drive task samples, applies a requested change and saves NVS (namespace "brake"); the UI only reads a
 * copy (brake_life_get) and requests a change (brake_life_record_change). */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define BL_HIST 4                       /* recorded changes kept for the Brakes page */

typedef struct {
    bool     loaded;                    /* NVS read at start (false: the first boot with this firmware) */
    float    wear_pct;                  /* energy since the change over the life budget, 0..100 and beyond */
    float    km_since;                  /* km driven while the board logged, since the change */
    uint32_t hard_since;                /* hard brakes since the change (the drive recorder's count) */
    float    e_since;                   /* J/kg since the change */
    float    life_e;                    /* the life budget in use, J/kg */
    bool     calibrated;                /* life_e comes from the driver's own recorded pad interval(s) */
    bool     recorded;                  /* at least one change was recorded on this board */
    int64_t  change_epoch_s;            /* the last recorded change, wall clock (0 = no clock at the time) */
    uint32_t n_changes;
    float    km_to_service;             /* at the driver's braking rate since the change; -1 = not enough driving yet */
    int      hist_n;
    float    hist_km[BL_HIST];          /* km each past set of pads lasted (newest first) */
    int64_t  hist_epoch[BL_HIST];
} brake_life_view_t;

void brake_life_init(void);                       /* drive task, once: NVS read */
void brake_life_sample(float kph, bool braking);  /* drive task, each 1 s drive sample */
void brake_life_hard(void);                       /* drive task: a new hard brake was counted */
void brake_life_service(bool driving);            /* drive task, each 1 s: a requested change, saves when due */
void brake_life_record_change(void);              /* UI: the driver fitted new pads today */
void brake_life_get(brake_life_view_t *out);      /* UI: a copy, never blocks for long */
