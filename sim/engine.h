/*
 * engine.h - the heartbeat side of the baby, our sensor circuit and the board's
 * sampling, in plain C. The tests (submodules/heartbeat/tests) and the web
 * simulator (sim/web) both run it, together with the real detector
 * (submodules/heartbeat/firmware/beat.c).
 *
 * How the setup makes the light (measured by team 32 on the 23 Sep recordings):
 *  - one beat is 101 steps of 600/BPM ms, so the LED runs 1 % slower than the
 *    BPM on the setup's screen
 *  - square: 51 steps on, 50 off. ECG: a fixed table of 101 levels (ours is the
 *    median of the ecg.sr beats), starting at the R top
 *  - glitch: one step (sometimes two) is replaced by dark or by 45 % light
 *  - amplitude variation: each beat gets its own brightness, 70 to 100 %
 *  - rate variation: each beat gets its own rate, about +-8 %
 *  - brightness is a 4.4 kHz PWM, so after our RC filter some ripple is left
 */
#ifndef ENGINE_H
#define ENGINE_H

#include <stdint.h>
#include "beat.h"

enum { MODE_SQUARE, MODE_ECG };

struct led {
    int mode, glitches, rate_var, amp_var;
    double bpm;                    /* what the setup's screen shows; changes at the next beat */
    double beat_start, step_ms, scale;
    int glitch_step, glitch_len;   /* glitch in the current beat, -1 if none */
    double glitch_level;
    double glitch2_step;           /* a second glitch, ECG mode has about two per beat */
};

/* our circuit: photodiode with a load (the pot), a capacitor across it,
 * an LM324 follower into A1 */
struct frontend {
    double gain;        /* volts at A1 with the LED fully on (set with the pot)   */
    double tau_ms;      /* load x capacitor                                       */
    double ambient;     /* room light, as a share of the LED at full on           */
    double noise_mv;    /* random noise at the ADC, rms                           */
    double node;        /* the filtered voltage now                               */
};

struct score {
    int truth, hits, missed, false_beats;
    int polls, polls_ok;           /* BPM checks, and how many within 5 BPM (3 % with rate variation) */
};

#define SIM_KEEP 4096              /* samples kept for drawing (about 4 s)  */
#define SIM_MARKS 64

struct sim {
    double t;                      /* ms */
    double next_sample;
    unsigned rng;
    int stalls;                    /* 1: the LCD shares the sampling loop (no thread) */
    double next_stall;

    struct led led;
    struct frontend fe;
    struct beat det;
    struct score sc;

    /* a recording instead of the LED model: brightness per ms, 0..255 */
    const uint8_t *rec;
    int rec_len;                   /* ms from the first reference beat to the last */
    const double *rec_beats;       /* reference beat times in s */
    int rec_nbeats, rec_next, rec_loops;

    /* beats waiting to be scored */
    double truth_q[SIM_MARKS]; int truth_n;
    double det_q[SIM_MARKS]; int det_n;
    double truth_bpm;              /* what a correct reading is now */
    double steady_until;           /* the BPM is not checked until then (just changed) */

    /* for drawing: the last samples and marks */
    float wave_t[SIM_KEEP], wave_v[SIM_KEEP], wave_avg[SIM_KEEP], wave_thr[SIM_KEEP];
    float wave_led[SIM_KEEP];      /* the LED's light at that moment, 0..1 */
    int wave_head, wave_count;
    double mark_truth[SIM_MARKS], mark_det[SIM_MARKS];
    int mark_truth_head, mark_det_head;
};

void sim_init(struct sim *s, unsigned seed);
void sim_set_led(struct sim *s, int mode, int glitches, int rate_var, int amp_var);
void sim_set_bpm(struct sim *s, double bpm);
void sim_use_recording(struct sim *s, const uint8_t *duty, int len, const double *beats, int nbeats);
void sim_run(struct sim *s, double ms);   /* advance time, sampling and detecting */

#endif
