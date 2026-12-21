/* system.c - the whole RYB in simulated time, see system.h.
 * Global state: decide.c's ts_steps is a global and the baby (and the links) use rand(), so
 * only ONE struct sys may run at a time; sys_reset/sys_run set ts_steps and sys_reset calls
 * srand(seed). Deterministic for a given (seed, matrix) and the same call pattern. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "system.h"

struct sys {
    long t;                          /* ms */
    int seed, ts;
    struct baby baby;
    struct decision_state st;
    struct input in_hr, in_cry;
    struct sim hb;                   /* heartbeat board */
    unsigned long hb_sent;
    /* crying board */
    ld_t ld;
    double cry_var, cry_volts, cry_pct, cry_vol;
    unsigned long cry_sent;
    long cry_last_update;
    /* motor board */
    struct channel chF, chA;
    /* links */
    struct link link[LINKS];
    /* decision readings of the last second */
    double dm_bpm, dm_cry;
    int path[2 * PATH_MAX_CELLS];
    long rest_ms;
    float hist[HISTS][SYS_HIST];
    int hist_n;
};

static double urand(void) { return rand() / (RAND_MAX + 1.0); }
static int duty_region(double d) { return d < 10 ? 1 : d < 30 ? 2 : d < 50 ? 3 : d < 70 ? 4 : 5; }

static void send_byte(struct sys *y, int l, unsigned char c) {
    struct link *k = &y->link[l];
    k->sent++;
    if (k->cut || k->n >= LINK_FIFO) return;
    if (k->garble > 0 && urand() < k->garble) { c = (unsigned char)(rand() & 255); k->garbled++; }
    k->fifo[(k->head + k->n++) % LINK_FIFO] = c;
}

static void send_text(struct sys *y, int l, double v) {
    char t[32];
    int i, n = snprintf(t, sizeof t, "%.5f\n", v);
    for (i = 0; i < n; i++) send_byte(y, l, (unsigned char)t[i]);
}

static int recv_byte(struct sys *y, int l) {
    struct link *k = &y->link[l];
    int c;
    if (!k->n) return -1;
    c = k->fifo[k->head];
    k->head = (k->head + 1) % LINK_FIFO;
    k->n--;
    k->log[k->log_n % LINK_LOG] = (unsigned char)c;
    k->log_t[k->log_n % LINK_LOG] = (float)y->t;
    k->log_n++;
    return c;
}

struct sys *sys_new(void) {
    struct sys *y = calloc(1, sizeof *y);
    if (y) sys_reset(y, 1, 0);
    return y;
}

void sys_reset(struct sys *y, int seed, int matrix) {
    int m[5][5], i, keep_cut[LINKS];
    double garble = y->link[0].garble;
    int mode = y->hb.led.mode, gl = y->hb.led.glitches, rv = y->hb.led.rate_var, av = y->hb.led.amp_var;
    int first = (y->ts == 0);
    ld_config_t cfg;

    for (i = 0; i < LINKS; i++) keep_cut[i] = y->link[i].cut;
    if (first) { mode = MODE_ECG; gl = rv = av = 1; y->ts = 30; }
    if (matrix == 0) memcpy(m, figure_4, sizeof m);
    else { srand((unsigned)seed); make_random_matrix(m); }
    srand((unsigned)seed);
    y->seed = seed;
    y->t = 0; y->hb_sent = 0; y->cry_sent = 0; y->hist_n = 0; y->rest_ms = -1;
    y->dm_bpm = y->dm_cry = NO_READING;
    memset(y->link, 0, sizeof y->link);
    for (i = 0; i < LINKS; i++) y->link[i].cut = keep_cut[i];
    for (i = 0; i < LINKS; i++) y->link[i].garble = garble;
    baby_start(&y->baby, m);
    sim_init(&y->hb, (unsigned)seed * 7u + 1u);
    sim_set_led(&y->hb, mode, gl, rv, av);
    sim_set_bpm(&y->hb, 2.0 * level_to_stress(y->baby.level) + 40.0);
    ts_steps = y->ts;
    dm_init(&y->st);
    input_init(&y->in_hr, BPM_MIN, BPM_MAX);
    input_init(&y->in_cry, CRY_MIN, CRY_MAX);
    ld_default_config(&cfg);
    ld_init(&y->ld, &cfg);
    y->cry_var = 0; y->cry_volts = 0; y->cry_pct = 0; y->cry_last_update = 0;
    ch_init(&y->chF); ch_init(&y->chA);
    memset(y->path, 0, sizeof y->path);
}

static double cry_volume(double S) { return S >= 50 ? 100 : 100 * (S - 10) / 40; }

static void second(struct sys *y) {
    struct decision_state *st = &y->st;
    double S, bpm = beat_bpm(&y->hb.det, (double)y->t);
    int h = y->hist_n, rF = 0, rA = 0;

    if (y->chF.region && y->chA.region) baby_rock(&y->baby, y->chF.region, y->chA.region);
    S = y->baby.stress;
    sim_set_bpm(&y->hb, y->baby.bpm_shown);   /* the heart rate lags the stress (decide.c baby_rock) */
    y->dm_bpm = input_average(&y->in_hr);
    y->dm_cry = input_average(&y->in_cry);
    if (st->mode != MODE_DONE) dm_step(st, (float)y->dm_bpm, (float)y->dm_cry);
    if (st->mode == MODE_DONE && y->rest_ms < 0 && y->baby.level == 1) y->rest_ms = y->t;
    memcpy(y->path, st->path_F, sizeof st->path_F);
    memcpy(y->path + PATH_MAX_CELLS, st->path_A, sizeof st->path_A);
    if (h < SYS_HIST) {
        if (y->chF.region) rF = duty_region(region_duty(y->chF.region));
        if (y->chA.region) rA = duty_region(region_duty(y->chA.region));
        y->hist[H_STRESS][h] = (float)S;
        y->hist[H_BPM_TRUE][h] = (float)(2 * S + 40);
        y->hist[H_BPM_HB][h] = (float)(bpm > 0 ? bpm : 0);
        y->hist[H_BPM_DM][h] = (float)(y->dm_bpm == NO_READING ? 0 : y->dm_bpm);
        y->hist[H_CRY_TRUE][h] = (float)cry_volume(S);
        y->hist[H_CRY_BOARD][h] = (float)y->cry_pct;
        y->hist[H_CRY_DM][h] = (float)(y->dm_cry == NO_READING ? 0 : y->dm_cry);
        y->hist[H_REGION_F][h] = (float)st->region_F;
        y->hist[H_REGION_A][h] = (float)st->region_A;
        y->hist[H_DUTY_F][h] = (float)region_duty(y->chF.region);
        y->hist[H_DUTY_A][h] = (float)region_duty(y->chA.region);
        y->hist[H_LEVEL][h] = (float)y->baby.level;
        y->hist_n++;
        (void)rF; (void)rA;
    }
}

/* one update of the crying board: a 40 ms window of audio around 1.65 V (200 samples of a
 * 440 Hz tone with a harmonic), as the microphone circuit and main.c give it to loudness.c */
static void cry_update(struct sys *y) {
    double vol = cry_volume(level_to_stress(y->baby.level)), pct, v = 0, rms;
    ld_win_t w;
    int i;
    y->cry_var += ((urand() * 2 - 1) * 0.03 - y->cry_var) * 0.05;   /* slow, a few % */
    rms = 0.55 * vol / 100.0 * (1 + y->cry_var);                    /* V rms at the pin */
    ld_win_start(&w);
    for (i = 0; i < 200; i++) {
        double ph = 6.283185307179586 * 440.0 * ((double)y->t + i * 0.2) / 1000.0;
        v = 1.65 + rms * 1.414 * (sin(ph) + 0.3 * sin(2 * ph + 1.0)) / 1.044 + (urand() * 2 - 1) * 0.0015;
        ld_win_add(&y->ld, &w, v < 0 ? 0 : v > 3.3 ? 3.3 : v);
    }
    y->cry_volts = v;
    if (ld_update_window(&y->ld, &w, (unsigned)(y->t - y->cry_last_update), &pct)) {
        y->cry_pct = pct;
        send_text(y, LINK_CRY, pct);
        y->cry_sent++;
    }
    y->cry_last_update = y->t;
}

void sys_run(struct sys *y, double ms) {
    long end = y->t + (long)(ms + 0.5);
    ts_steps = y->ts;
    while (y->t < end) {
        int c;
        double now;
        y->t++;
        now = (double)y->t;
        sim_run(&y->hb, 1);
        if (y->t % 100 == 0) {
            double b = beat_bpm(&y->hb.det, now);
            if (b > 0) { send_text(y, LINK_BPM, b); y->hb_sent++; }
        }
        if (y->t % 50 == 0) cry_update(y);
        if ((c = recv_byte(y, LINK_BPM)) >= 0) input_byte(&y->in_hr, (unsigned char)c);
        if ((c = recv_byte(y, LINK_CRY)) >= 0) input_byte(&y->in_cry, (unsigned char)c);
        if ((c = recv_byte(y, LINK_F)) >= 0) ch_byte(&y->chF, (unsigned char)c, now);
        if ((c = recv_byte(y, LINK_A)) >= 0) ch_byte(&y->chA, (unsigned char)c, now);
        if (y->t % 1000 == 0) second(y);
        if (y->t % 100 == 0) {
            send_byte(y, LINK_F, (unsigned char)y->st.region_F);
            send_byte(y, LINK_A, (unsigned char)y->st.region_A);
        }
    }
}

void sys_cut(struct sys *y, int link, int cut) { if (link >= 0 && link < LINKS) y->link[link].cut = cut; }
void sys_garble(struct sys *y, double share) { int i; for (i = 0; i < LINKS; i++) y->link[i].garble = share; }
void sys_led(struct sys *y, int mode, int gl, int rv, int av) { sim_set_led(&y->hb, mode, gl, rv, av); }
/* how fast the baby's heart rate follows its stress, share of the gap per second (default HR_RATE) */
void sys_set_hr_rate(struct sys *y, double rate) { y->baby.hr_rate = (float)rate; }
void sys_set_ts(struct sys *y, int seconds) { if (seconds < 1) seconds = 1; y->ts = seconds; ts_steps = seconds; }

double sys_get(const struct sys *y, int key) {
    const struct decision_state *s = &y->st;
    double now = (double)y->t, S = y->baby.stress;
    switch (key) {
    case K_T_MS: return now;
    case K_LEVEL: return y->baby.level;
    case K_STRESS: return S;
    case K_BPM_TRUE: return 2 * S + 40;
    case K_CRY_TRUE: return cry_volume(S);
    case K_REST_S: return y->rest_ms < 0 ? -1 : y->rest_ms / 1000.0;
    case K_ROCK_F: return y->chF.region ? duty_region(region_duty(y->chF.region)) : 0;
    case K_ROCK_A: return y->chA.region ? duty_region(region_duty(y->chA.region)) : 0;
    case K_HB_BPM: return beat_bpm(&y->hb.det, now);
    case K_HB_STATE: return beat_state(&y->hb.det, now);
    case K_HB_TREND: return y->hb.det.trend;
    case K_HB_SENT: return (double)y->hb_sent;
    case K_HB_THRESHOLD: return y->hb.det.threshold;
    case K_CRY_PCT: return y->cry_pct;
    case K_CRY_STATE: return y->ld.state;
    case K_CRY_TREND: return y->ld.trend;
    case K_CRY_VOLTS: return y->cry_volts;
    case K_CRY_SENT: return (double)y->cry_sent;
    case K_DM_BPM: return y->dm_bpm;
    case K_DM_CRY: return y->dm_cry;
    case K_DM_STRESS: return s->stress;
    case K_DM_MODE: return s->mode;
    case K_DM_RESULT: return s->last_result;
    case K_DM_ERROR: return s->error;
    case K_DM_F: return s->region_F;
    case K_DM_A: return s->region_A;
    case K_DM_TRYING_F: return s->trying_F;
    case K_DM_TRYING_A: return s->trying_A;
    case K_DM_MOVES: return s->moves;
    case K_DM_PANICS: return s->panics;
    case K_DM_PATH_LEN: return s->path_len;
    case K_DM_WAIT_S: {   /* one dm_step per second: steps left are seconds left */
        int left = s->wait_target - s->wait_count;
        if (s->mode != MODE_JUST_MOVED && s->mode != MODE_JUDGING) return 0;
        return left > 0 ? left : 0;
    }
    case K_DM_TS: return y->ts;
    case K_MO_F: return y->chF.region;
    case K_MO_A: return y->chA.region;
    case K_MO_DUTY_F: return region_duty(y->chF.region);
    case K_MO_DUTY_A: return region_duty(y->chA.region);
    case K_MO_QUIET: return y->chF.region && y->chA.region ? (ch_quiet(&y->chF, now) || ch_quiet(&y->chA, now)) : 0;
    case K_MO_BYTES_F: return (double)y->chF.bytes;
    case K_MO_BYTES_A: return (double)y->chA.bytes;
    case K_MO_REJECTED: return (double)(y->chF.rejected + y->chA.rejected);
    default:
        if (key >= K_LINK_SENT0 && key <= K_LINK_SENT3) return (double)y->link[key - K_LINK_SENT0].sent;
        if (key >= K_LINK_GARBLED0 && key <= K_LINK_GARBLED3) return (double)y->link[key - K_LINK_GARBLED0].garbled;
        return 0;
    }
}

const char *sys_text(const struct sys *y, int key) {
    switch (key) {
    case T_HB_STATE: return beat_state_name(beat_state(&y->hb.det, (double)y->t));
    case T_HB_TREND: return trend_name(y->hb.det.trend);
    case T_CRY_STATE: return ld_state_name(y->ld.state);
    case T_CRY_TREND: return ld_trend_name(y->ld.trend);
    case T_DM_MODE: return mode_name(y->st.mode);
    case T_DM_RESULT: return result_name(y->st.last_result);
    case T_DM_ERROR: return error_name(y->st.error);
    default: return "";
    }
}

const int *sys_matrix(const struct sys *y) { return &y->baby.matrix[0][0]; }
const int *sys_failed(const struct sys *y) { return &y->st.failed[0][0]; }
const int *sys_path(const struct sys *y) { return y->path; }
const struct link *sys_link(const struct sys *y, int link) { return &y->link[link]; }
const float *sys_hist(const struct sys *y, int which) { return y->hist[which]; }
int sys_hist_n(const struct sys *y) { return y->hist_n; }
struct sim *sys_heartbeat(struct sys *y) { return &y->hb; }
