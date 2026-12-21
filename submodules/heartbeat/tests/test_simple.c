/*
 * The detector of simple/main.c, wired into the same tests as firmware/beat.c.
 * It is built together with test_beat.c and sim/engine.c (see the Makefile):
 * this file pulls in the whole simple/main.c (its main() renamed, never run, with
 * an empty libpynq from simple_shim/) and gives the engine the beat_* calls it expects.
 */
#define main board_main
#include "../simple/main.c"
#undef main
#include "beat.h"

void beat_init(struct beat *b) {
    reset_detector();
    b->avg = b->threshold = 0;
    b->last_beat = -1;
    b->beats = 0;
    b->trend = TREND_UNKNOWN;
}

int beat_sample(struct beat *b, double t, double v) {
    int found = detect(t, v);
    b->avg = avg;
    b->threshold = threshold;
    b->last_beat = last_beat;
    b->beats = beats;
    b->trend = (enum trend)trend;
    return found;
}

double beat_bpm(const struct beat *b, double now) { (void)b; return get_bpm(now); }
enum beat_state beat_state(const struct beat *b, double now) { (void)b; return (enum beat_state)get_state(now); }
const char *beat_state_name(enum beat_state s) { return state_names[s]; }
const char *trend_name(enum trend t) { return trend_names[t]; }
