/* The functions the web page calls (sim/web). One simulation at a time. */
#include <emscripten.h>
#include <stdlib.h>
#include "engine.h"
#include "system.h"

static struct sim s;

EMSCRIPTEN_KEEPALIVE void hs_reset(int seed) { sim_init(&s, (unsigned)seed); }
EMSCRIPTEN_KEEPALIVE void hs_led(int mode, int gl, int rv, int av) { sim_set_led(&s, mode, gl, rv, av); }
EMSCRIPTEN_KEEPALIVE void hs_bpm(double bpm) { sim_set_bpm(&s, bpm); }
EMSCRIPTEN_KEEPALIVE void hs_circuit(double gain, double tau, double ambient, double noise) {
    s.fe.gain = gain;
    s.fe.tau_ms = tau;
    s.fe.ambient = ambient;
    s.fe.noise_mv = noise;
}
EMSCRIPTEN_KEEPALIVE void hs_stalls(int on) { s.stalls = on; }
EMSCRIPTEN_KEEPALIVE void hs_recording(const uint8_t *d, int len, const double *b, int n) {
    sim_use_recording(&s, d, len, b, n);
}
EMSCRIPTEN_KEEPALIVE void hs_run(double ms) { sim_run(&s, ms); }

EMSCRIPTEN_KEEPALIVE double hs_t(void) { return s.t; }
EMSCRIPTEN_KEEPALIVE double hs_measured(void) { return beat_bpm(&s.det, s.t); }
EMSCRIPTEN_KEEPALIVE double hs_truth(void) { return s.truth_bpm; }
EMSCRIPTEN_KEEPALIVE int hs_state(void) { return beat_state(&s.det, s.t); }
EMSCRIPTEN_KEEPALIVE int hs_trend(void) { return s.det.trend; }
EMSCRIPTEN_KEEPALIVE double hs_slope(void) { return s.det.slope; }
EMSCRIPTEN_KEEPALIVE int hs_beats(void) { return s.det.beats; }
EMSCRIPTEN_KEEPALIVE int *hs_score(void) { return &s.sc.truth; }   /* truth hits missed false polls ok */

EMSCRIPTEN_KEEPALIVE float *hs_wave(int which) {
    switch (which) {
    case 0: return s.wave_t;
    case 1: return s.wave_v;
    case 2: return s.wave_avg;
    case 3: return s.wave_thr;
    default: return s.wave_led;
    }
}
EMSCRIPTEN_KEEPALIVE int hs_wave_head(void) { return s.wave_head; }
EMSCRIPTEN_KEEPALIVE int hs_wave_count(void) { return s.wave_count; }
EMSCRIPTEN_KEEPALIVE double *hs_marks(int det) { return det ? s.mark_det : s.mark_truth; }
EMSCRIPTEN_KEEPALIVE int hs_marks_head(int det) { return det ? s.mark_det_head : s.mark_truth_head; }

/* ---- the whole system (system.c): ry_* ---- */
static struct sys *Y;
static struct sys *ry(void) { if (!Y) Y = sys_new(); return Y; }

EMSCRIPTEN_KEEPALIVE void ry_reset(int seed, int matrix) { sys_reset(ry(), seed, matrix); }
EMSCRIPTEN_KEEPALIVE void ry_run(double ms) { sys_run(ry(), ms); }
EMSCRIPTEN_KEEPALIVE void ry_cut(int link, int on) { sys_cut(ry(), link, on); }
EMSCRIPTEN_KEEPALIVE void ry_garble(double share) { sys_garble(ry(), share); }
EMSCRIPTEN_KEEPALIVE void ry_led(int mode, int gl, int rv, int av) { sys_led(ry(), mode, gl, rv, av); }
EMSCRIPTEN_KEEPALIVE void ry_ts(int s) { sys_set_ts(ry(), s); }
EMSCRIPTEN_KEEPALIVE double ry_get(int key) { return sys_get(ry(), key); }
EMSCRIPTEN_KEEPALIVE const char *ry_text(int key) { return sys_text(ry(), key); }
EMSCRIPTEN_KEEPALIVE const int *ry_matrix(void) { return sys_matrix(ry()); }
EMSCRIPTEN_KEEPALIVE const int *ry_failed(void) { return sys_failed(ry()); }
EMSCRIPTEN_KEEPALIVE const int *ry_path(void) { return sys_path(ry()); }
EMSCRIPTEN_KEEPALIVE const unsigned char *ry_link_log(int l) { return sys_link(ry(), l)->log; }
EMSCRIPTEN_KEEPALIVE const float *ry_link_log_t(int l) { return sys_link(ry(), l)->log_t; }
EMSCRIPTEN_KEEPALIVE double ry_link_log_n(int l) { return (double)sys_link(ry(), l)->log_n; }
EMSCRIPTEN_KEEPALIVE const float *ry_hist(int which) { return sys_hist(ry(), which); }
EMSCRIPTEN_KEEPALIVE int ry_hist_n(void) { return sys_hist_n(ry()); }

EMSCRIPTEN_KEEPALIVE float *ry_wave(int which) {
    struct sim *h = sys_heartbeat(ry());
    switch (which) {
    case 0: return h->wave_t;
    case 1: return h->wave_v;
    case 2: return h->wave_avg;
    case 3: return h->wave_thr;
    default: return h->wave_led;
    }
}
EMSCRIPTEN_KEEPALIVE int ry_wave_head(void) { return sys_heartbeat(ry())->wave_head; }
EMSCRIPTEN_KEEPALIVE int ry_wave_count(void) { return sys_heartbeat(ry())->wave_count; }
EMSCRIPTEN_KEEPALIVE double *ry_marks(int det) { struct sim *h = sys_heartbeat(ry()); return det ? h->mark_det : h->mark_truth; }
EMSCRIPTEN_KEEPALIVE int ry_marks_head(int det) { struct sim *h = sys_heartbeat(ry()); return det ? h->mark_det_head : h->mark_truth_head; }
