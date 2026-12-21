#include "engine.h"

#include <math.h>
#include <string.h>

/* one ECG beat, LED brightness per step, from the R top on (median of the
 * 19 beats of assets/heartbeat/ecg.sr, see tools/sr2duty.py) */
static const double ecg_table[101] = {
    0.95, 1.00, 0.44, 0.00, 0.00, 0.04, 0.12, 0.12, 0.13, 0.12, 0.10, 0.13, 0.11, 0.14, 0.13,
    0.11, 0.13, 0.15, 0.14, 0.14, 0.15, 0.15, 0.16, 0.16, 0.17, 0.18, 0.20, 0.18, 0.22, 0.24,
    0.25, 0.26, 0.28, 0.27, 0.31, 0.30, 0.31, 0.31, 0.31, 0.31, 0.28, 0.25, 0.25, 0.24, 0.21,
    0.21, 0.21, 0.18, 0.18, 0.18, 0.16, 0.18, 0.17, 0.18, 0.19, 0.17, 0.17, 0.18, 0.19, 0.18,
    0.21, 0.19, 0.19, 0.18, 0.17, 0.16, 0.17, 0.16, 0.16, 0.16, 0.30, 0.17, 0.15, 0.13, 0.15,
    0.15, 0.18, 0.18, 0.20, 0.19, 0.17, 0.19, 0.15, 0.14, 0.13, 0.11, 0.13, 0.11, 0.11, 0.11,
    0.11, 0.11, 0.11, 0.14, 0.11, 0.12, 0.13, 0.08, 0.00, 0.10, 0.45
};

#define CARRIER_KHZ 4.39   /* the LED's PWM */
#define SUBSTEP_MS  0.25   /* RC filter integration step */
#define ADC_STEP    (3.3 / 4096)

static double rnd(struct sim *s) {      /* 0..1 */
    s->rng ^= s->rng << 13;
    s->rng ^= s->rng >> 17;
    s->rng ^= s->rng << 5;
    return (s->rng & 0xffffff) / (double)0x1000000;
}

static double gauss(struct sim *s) {
    return sqrt(-2 * log(rnd(s) + 1e-12)) * cos(2 * M_PI * rnd(s));
}

/* ------------------------------------------------------------- the wrist LED */

static void start_beat(struct sim *s, double at) {
    struct led *l = &s->led;
    double rate = l->bpm;
    if (l->rate_var) rate *= 1 + (rnd(s) * 2 - 1) * 0.08;
    l->beat_start = at;
    l->step_ms = 600.0 / rate;
    l->scale = l->amp_var ? (l->mode == MODE_SQUARE ? 0.70 + 0.28 * rnd(s) : 0.70 + 0.30 * rnd(s)) : 1.0;
    l->glitch_step = -1;
    l->glitch2_step = -1;
    if (l->glitches) {
        /* square: about one glitch every beat, ECG: about two (team 32's count) */
        if (rnd(s) < 0.8) l->glitch_step = (int)(rnd(s) * 101);
        if (l->mode == MODE_ECG && rnd(s) < 0.9) l->glitch2_step = (int)(rnd(s) * 101);
        l->glitch_len = rnd(s) < 0.93 ? 1 : 2;
        l->glitch_level = rnd(s) < 0.68 ? 0.0 : 0.45;
    }
    /* the truth: a beat starts at step 0 (square on, ECG R top) */
    if (s->truth_n < SIM_MARKS) s->truth_q[s->truth_n++] = at;
    s->mark_truth[s->mark_truth_head++ % SIM_MARKS] = at;
    if (fabs(s->truth_bpm - l->bpm) > 0.5) s->steady_until = at + 6 * 60000.0 / l->bpm;
    s->truth_bpm = l->bpm;
}

static double led_light(struct sim *s, double t) {
    struct led *l = &s->led;
    int step;
    double v;

    if (s->rec) {
        /* played from the first reference beat to the last, round and round, so the
         * seam falls between two whole beats */
        double first = s->rec_beats[0] * 1000;
        double rt = first + fmod(t, s->rec_len);
        return s->rec[(int)rt] / 255.0;
    }
    while (t - l->beat_start >= 101 * l->step_ms) start_beat(s, l->beat_start + 101 * l->step_ms);
    step = (int)((t - l->beat_start) / l->step_ms);
    if (l->mode == MODE_SQUARE) v = step < 51 ? l->scale : 0.0;
    else v = ecg_table[step] * l->scale;
    if (step >= l->glitch_step && step < l->glitch_step + l->glitch_len) {
        /* in square mode a glitch is the opposite of the level it lands in */
        if (l->mode == MODE_SQUARE) v = v > 0 ? 0.0 : 0.45;
        else v = l->glitch_level;
    }
    if (step == (int)l->glitch2_step) v = l->glitch_level > 0 ? 0.0 : 0.45;
    return v;
}

/* the reference beats of a recording, as the playback reaches them */
static void recording_truth(struct sim *s) {
    for (;;) {
        double at;
        if (s->rec_next >= s->rec_nbeats - 1) {   /* the last beat is the next loop's first */
            s->rec_next = 0;
            s->rec_loops++;
        }
        at = (s->rec_beats[s->rec_next] - s->rec_beats[0]) * 1000 + (double)s->rec_loops * s->rec_len;
        if (at > s->t) break;
        if (s->truth_n < SIM_MARKS) s->truth_q[s->truth_n++] = at;
        s->mark_truth[s->mark_truth_head++ % SIM_MARKS] = at;
        /* correct reading: median of the last 5 true intervals, as the setup shows it */
        if (s->rec_next >= 5) {
            double iv[5];
            int i, j;
            for (i = 0; i < 5; i++) {
                double x = (s->rec_beats[s->rec_next - i] - s->rec_beats[s->rec_next - i - 1]) * 1000;
                for (j = i; j > 0 && iv[j - 1] > x; j--) iv[j] = iv[j - 1];
                iv[j] = x;
            }
            s->truth_bpm = 60000.0 / iv[2] * BEAT_SETUP_FIX;
        } else {
            s->truth_bpm = 0;          /* the first beats of a loop: nothing to compare yet */
        }
        s->rec_next++;
    }
}

/* ---------------------------------------------------------------- scoring */

static void score(struct sim *s) {
    int i, j;
    /* a true beat is settled 150 ms after it: a detection from 40 ms before
     * to 80 ms after it is a hit */
    while (s->truth_n > 0 && s->truth_q[0] < s->t - 150) {
        double tr = s->truth_q[0];
        int hit = -1;
        for (i = 0; i < s->det_n; i++) {
            if (s->det_q[i] >= tr - 40 && s->det_q[i] <= tr + 80) { hit = i; break; }
        }
        if (s->t > 3000) {   /* the first 3 s are warm-up */
            s->sc.truth++;
            if (hit >= 0) s->sc.hits++;
            else s->sc.missed++;
        }
        if (hit >= 0) {
            for (j = hit; j < s->det_n - 1; j++) s->det_q[j] = s->det_q[j + 1];
            s->det_n--;
        }
        for (j = 0; j < s->truth_n - 1; j++) s->truth_q[j] = s->truth_q[j + 1];
        s->truth_n--;
    }
    /* a detection that no true beat claimed within 300 ms is a false beat */
    while (s->det_n > 0 && s->det_q[0] < s->t - 300) {
        if (s->t > 3000) s->sc.false_beats++;
        for (j = 0; j < s->det_n - 1; j++) s->det_q[j] = s->det_q[j + 1];
        s->det_n--;
    }
}

/* ------------------------------------------------------------- the API */

void sim_init(struct sim *s, unsigned seed) {
    memset(s, 0, sizeof *s);
    s->rng = seed ? seed : 1;
    s->led.bpm = 120;
    s->led.step_ms = 600.0 / 120;
    s->led.glitch_step = -1;
    s->led.glitch2_step = -1;
    s->led.scale = 1;
    s->fe.gain = 2.5;
    s->fe.tau_ms = 1.5;
    s->fe.ambient = 0.03;
    s->fe.noise_mv = 3;
    s->next_stall = 250;
    beat_init(&s->det);
    start_beat(s, 0);
    s->truth_n = 0;            /* the beat at t = 0 is not scored */
}

void sim_set_led(struct sim *s, int mode, int glitches, int rate_var, int amp_var) {
    s->led.mode = mode;
    s->led.glitches = glitches;
    s->led.rate_var = rate_var;
    s->led.amp_var = amp_var;
}

void sim_set_bpm(struct sim *s, double bpm) { s->led.bpm = bpm; }

void sim_use_recording(struct sim *s, const uint8_t *duty, int len, const double *beats, int nbeats) {
    (void)len;
    s->rec = duty;
    s->rec_len = (int)((beats[nbeats - 1] - beats[0]) * 1000);
    s->rec_beats = beats;
    s->rec_nbeats = nbeats;
    s->rec_next = 0;
    s->rec_loops = 0;
}

void sim_run(struct sim *s, double ms) {
    double end = s->t + ms;
    while (s->t < end) {
        double light, target, v, ripple, dt = SUBSTEP_MS;
        int k;

        /* the circuit: photocurrent x load, filtered by the capacitor */
        light = led_light(s, s->t);
        target = s->fe.gain * (light + s->fe.ambient * (1 + 0.3 * sin(2 * M_PI * 0.1 * s->t)));
        if (target > 3.2) target = 3.2;              /* the photodiode runs out of bias */
        s->fe.node += (target - s->fe.node) * (1 - exp(-dt / s->fe.tau_ms));
        s->t += dt;
        if (s->rec) recording_truth(s);

        if (s->t < s->next_sample) continue;
        s->next_sample += 1.0 + 0.05 * gauss(s);     /* 1 kHz sampling thread */
        if (s->stalls && s->t >= s->next_stall) {
            /* without a thread, redrawing the LCD stops sampling for ~40 ms */
            s->next_sample = s->t + 40;
            s->next_stall = s->t + 250;
        }

        /* what the ADC reads: the node, PWM ripple left by the RC, noise, 12 bits */
        ripple = s->fe.gain * light * (1 - light) * (1 / CARRIER_KHZ) / s->fe.tau_ms;
        v = s->fe.node + ripple * (fmod(s->t * CARRIER_KHZ, 1.0) - 0.5) + s->fe.noise_mv / 1000 * gauss(s);
        if (v < 0) v = 0;
        if (v > 3.3) v = 3.3;
        v = floor(v / ADC_STEP) * ADC_STEP;

        if (beat_sample(&s->det, s->t, v)) {
            if (s->det_n < SIM_MARKS) s->det_q[s->det_n++] = s->det.last_beat;
            s->mark_det[s->mark_det_head++ % SIM_MARKS] = s->det.last_beat;
        }

        k = s->wave_head;
        s->wave_t[k] = (float)s->t;
        s->wave_v[k] = (float)v;
        s->wave_avg[k] = (float)s->det.avg;
        s->wave_thr[k] = (float)s->det.threshold;
        s->wave_led[k] = (float)light;
        s->wave_head = (k + 1) % SIM_KEEP;
        if (s->wave_count < SIM_KEEP) s->wave_count++;

        /* BPM check every 500 ms once warm, not right after the setup changed rate */
        if (fmod(s->t, 500.0) < 1.0 && s->t > 5000 && s->t > s->steady_until && s->truth_bpm > 0) {
            double bpm = beat_bpm(&s->det, s->t);
            /* 5 BPM; with rate variation each beat is +-8 % by itself, so 3 % */
            double tol = 5;
            if (s->led.rate_var && !s->rec && 0.03 * s->truth_bpm > tol) tol = 0.03 * s->truth_bpm;
            s->sc.polls++;
            if (fabs(bpm - s->truth_bpm) <= tol) s->sc.polls_ok++;
        }
        score(s);
    }
}
