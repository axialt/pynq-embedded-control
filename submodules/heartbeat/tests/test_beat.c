/*
 * Runs the heartbeat detector (firmware/beat.c) on simulated signals and on
 * team 32's ten recordings, through a model of our circuit (sim/engine.c).
 *
 *   make -C submodules/heartbeat/tests      or      make test   from the root
 *
 * A scenario passes when at most 2 % of the beats are missed, at most 2 %
 * are false, and the BPM is within 5 of the setup's screen in at least 90 %
 * of the checks (every 0.5 s, once warm, not right after the rate changed).
 * With the setup's rate variation every beat has its own rate (+-8 %), so
 * there it is within 3 % in at least 80 % of the checks.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine.h"

static int failures;
static struct sim s;   /* big, keep it off the stack */

static void report(const char *name, int check, double need_ok) {
    struct score *c = &s.sc;
    double miss = c->truth ? 100.0 * c->missed / c->truth : 0;
    double fals = c->truth ? 100.0 * c->false_beats / c->truth : 0;
    double ok = c->polls ? 100.0 * c->polls_ok / c->polls : 100;
    int pass = miss <= 2 && fals <= 2 && ok >= need_ok;
    printf("%-36s beats %4d  missed %3d  false %3d  bpm ok %5.1f %%  %s\n", name, c->truth,
           c->missed, c->false_beats, ok, !check ? "(shown only)" : pass ? "PASS" : "FAIL");
    if (check && !pass) failures++;
}

static void steady(const char *name, int mode, int gl, int rv, int av, double bpm, unsigned seed) {
    sim_init(&s, seed);
    sim_set_led(&s, mode, gl, rv, av);
    sim_set_bpm(&s, bpm);
    sim_run(&s, 60000);
    report(name, 1, rv ? 80 : 90);
}

/* like the setup's own sweep: 5 BPM steps every 2 s */
static void sweep(const char *name, int mode, double from, double to, unsigned seed) {
    double bpm = from, t;
    int polls = 0, right = 0;
    enum trend want = to > from ? TREND_RISING : TREND_FALLING;
    double end = fabs(to - from) / 5 * 2000;   /* when the sweep reaches its end */
    sim_init(&s, seed);
    sim_set_led(&s, mode, 1, 0, 0);
    for (t = 0; t < 120000; t += 2000) {
        int moving = (to > from && bpm < to) || (to < from && bpm > to);
        sim_set_bpm(&s, bpm);
        sim_run(&s, 2000);
        /* rising (or falling) once it had 10 s to see the sweep, stable from 12 s
         * after the sweep ended */
        if (t >= 10000 && moving) {
            polls++;
            if (s.det.trend == want) right++;
        } else if (!moving && t >= end + 12000) {
            polls++;
            if (s.det.trend == TREND_STABLE) right++;
        }
        if (moving) bpm += to > from ? 5 : -5;
    }
    report(name, 1, 90);
    printf("%-36s trend right in %d of %d checks  %s\n", "", right, polls,
           right >= 0.8 * polls ? "PASS" : "FAIL");
    if (right < 0.8 * polls) failures++;
}

static uint8_t duty[30000];
static double beats[200];

static void recording(const char *dir, const char *name, const char *truth_json) {
    char path[512], key[64];
    FILE *f;
    int len, n = 0;
    const char *p;

    snprintf(path, sizeof path, "%s/%s.duty", dir, name);
    f = fopen(path, "rb");
    if (!f) { printf("%-36s missing %s\n", name, path); failures++; return; }
    len = (int)fread(duty, 1, sizeof duty, f);
    fclose(f);

    snprintf(key, sizeof key, "\"%s\":[", name);
    p = strstr(truth_json, key);
    if (!p) { printf("%-36s no reference beats\n", name); failures++; return; }
    p += strlen(key);
    while (*p && *p != ']' && n < 200) {
        beats[n++] = strtod(p, (char **)&p);
        if (*p == ',') p++;
    }

    sim_init(&s, 7);
    sim_use_recording(&s, duty, len, beats, n);
    sim_run(&s, 3 * len);           /* three times round, 75 s */
    snprintf(path, sizeof path, "recording %s", name);
    report(path, 1, 90);
}

int main(int argc, char **argv) {
    const char *data = argc > 1 ? argv[1] : "../../../sim/data";
    static const char *recs[] = {"square-225bpm", "square", "square-glitches", "square-ampvar",
                                 "square-ampvar-glitches", "square-ratevar", "ecg", "ecg-glitches",
                                 "ecg-ampvar", "ecg-ratevar"};
    static char json[65536];
    char path[512];
    FILE *f;
    size_t i;
    int bpm;

    printf("-- steady rate, every LED mode\n");
    for (bpm = 60; bpm <= 240; bpm += 60) {
        char name[64];
        snprintf(name, sizeof name, "square %d", bpm);
        steady(name, MODE_SQUARE, 0, 0, 0, bpm, 1);
        snprintf(name, sizeof name, "square %d, everything on", bpm);
        steady(name, MODE_SQUARE, 1, 1, 1, bpm, 2);
        snprintf(name, sizeof name, "ecg %d", bpm);
        steady(name, MODE_ECG, 0, 0, 0, bpm, 3);
        snprintf(name, sizeof name, "ecg %d, glitches", bpm);
        steady(name, MODE_ECG, 1, 0, 0, bpm, 4);
        snprintf(name, sizeof name, "ecg %d, amplitude variation", bpm);
        steady(name, MODE_ECG, 0, 0, 1, bpm, 5);
        snprintf(name, sizeof name, "ecg %d, everything on", bpm);
        steady(name, MODE_ECG, 1, 1, 1, bpm, 6);
    }

    printf("-- the setup's sweeps, glitches on\n");
    sweep("square 60 up to 240", MODE_SQUARE, 60, 240, 11);
    sweep("ecg 60 up to 240", MODE_ECG, 60, 240, 12);
    sweep("ecg 240 down to 60", MODE_ECG, 240, 60, 13);

    printf("-- team 32's recordings through our circuit\n");
    snprintf(path, sizeof path, "%s/truth.json", data);
    f = fopen(path, "rb");
    if (!f) { printf("missing %s\n", path); return 1; }
    json[fread(json, 1, sizeof json - 1, f)] = 0;
    fclose(f);
    for (i = 0; i < sizeof recs / sizeof recs[0]; i++) recording(data, recs[i], json);

    printf("-- no light on the sensor\n");
    sim_init(&s, 9);
    s.fe.gain = 0.02;
    sim_run(&s, 20000);
    {
        int ok = s.det.beats == 0 && beat_bpm(&s.det, s.t) == 0 &&
                 beat_state(&s.det, s.t) == BEAT_NO_SIGNAL;
        printf("%-36s beats %d, state %s  %s\n", "sensor dark", s.det.beats,
               beat_state_name(beat_state(&s.det, s.t)), ok ? "PASS" : "FAIL");
        if (!ok) failures++;
    }

    printf("-- why the board samples in its own thread (LCD in the loop instead)\n");
    sim_init(&s, 10);
    sim_set_led(&s, MODE_ECG, 1, 0, 0);
    sim_set_bpm(&s, 240);
    s.stalls = 1;
    sim_run(&s, 60000);
    report("ecg 240, glitches, LCD stalls", 0, 90);

    printf("\n%s\n", failures ? "SOME SCENARIOS FAILED" : "ALL SCENARIOS PASSED");
    return failures ? 1 : 0;
}
