/*
 * beat.h - finds heartbeats in the light sensor signal and turns them into BPM.
 * No libpynq in here, so the same code runs on the board, in the tests and in
 * the web simulator (sim/).
 *
 * The idea is the one of our first hb.c: a beat is the signal rising above its
 * own moving average. What was added, and why:
 *  - the threshold sits part of the way from the average to the peak of the
 *    last 10 s, so the ECG shoulder, P and T waves and the setup's glitches
 *    stay under it. 10 s and not less: with amplitude variation three dim
 *    beats in a row would pull a shorter peak down under a bright glitch
 *  - after a beat the signal must stay below the average for a while before
 *    the next one counts (longer than a glitch, shorter than any real low part)
 *  - nothing counts within 200 ms of the last beat (faster than 300 BPM)
 *  - the BPM comes from the intervals of the last 4 s (at least 5), without
 *    the longest and the shortest, so one bad interval does not move it and
 *    the setup's rate variation (+-8 % per beat) averages out
 *  - times are real times in ms from the caller, not sample counts, so a late
 *    sample does not change the BPM
 */
#ifndef BEAT_H
#define BEAT_H

#define BEAT_BIN_MS      10    /* the signal is kept as 10 ms bins (mean and max)  */
#define BEAT_BINS        1000  /* 10 s of bins, for the peak                       */
#define BEAT_AVG_BINS    200   /* moving average over the last 2 s: a whole beat
                                  even at 30 BPM                                   */
#define BEAT_START_BINS  100   /* 1 s of signal before the first beat may count    */
#ifndef BEAT_LEVEL
#define BEAT_LEVEL       0.40  /* threshold = avg + LEVEL * (peak - avg); from 0.37 
                                  to 0.42 every test still passes   */
#endif
#define BEAT_MIN_SWING   0.05  /* volts between average and peak, else no signal   */
#define BEAT_REFRACTORY  200.0 /* ms                                               */
#define BEAT_ARM_PART    0.12  /* below the average for 12 % of an interval ...    */
#define BEAT_ARM_MIN     25.0  /* ... but at least 25 ms                           */
#define BEAT_ARM_MAX     60.0  /* ... and at most 60 ms (longest glitch is 40 ms)  */
#define BEAT_INTERVALS   16    /* intervals kept                                   */
#define BEAT_USE_MS      4000.0 /* BPM from the intervals of the last 4 s ...       */
#define BEAT_USE_MIN     5     /* ... but at least the last 5                      */
#define BEAT_MAX_GAP     3000.0 /* ms without a beat: no BPM (30 BPM is 2020 ms)   */
/* The setup plays a beat as 101 steps of 600/BPM ms, so the LED runs 1 % slower
 * than the BPM on its screen (team 32's recordings). We show the setup's number. */
#define BEAT_SETUP_FIX   1.01

#define TREND_EVERY_MS   500.0 /* one BPM value for the trend every 0.5 s          */
#define TREND_POINTS     16    /* slope over the last 8 s                          */
#define TREND_UP         0.6   /* BPM per second to call it rising or falling      */
#define TREND_FLAT       0.3   /* back to stable below this                        */

enum trend { TREND_UNKNOWN, TREND_STABLE, TREND_RISING, TREND_FALLING };
enum beat_state { BEAT_STARTING, BEAT_NO_SIGNAL, BEAT_SEARCHING, BEAT_OK };

struct beat {
    /* 10 ms bins */
    double bin_sum, bin_max;
    int bin_n;
    double bin_start;
    double mean[BEAT_BINS], max[BEAT_BINS];
    int bins_seen, next_bin;
    double avg, peak, threshold;  /* from the closed bins */

    /* beat search */
    double last_t, last_v;
    double below_since;           /* time the signal went below the average, -1 if above */
    int armed;
    double last_beat;             /* -1 if none yet */

    /* intervals and BPM */
    double interval[BEAT_INTERVALS];   /* oldest first */
    double interval_end[BEAT_INTERVALS];
    int n_intervals;
    int beats;

    /* trend */
    double trend_bpm[TREND_POINTS];
    int trend_n;
    double trend_next;
    double slope;
    enum trend trend;
};

void beat_init(struct beat *b);

/* One sample: t in ms (any start, always growing), v in volts.
 * Returns 1 when this sample completes a beat, else 0. */
int beat_sample(struct beat *b, double t, double v);

/* BPM as the setup shows it, 0 when there is none (no beat for 3 s, or fewer
 * than 3 intervals so far). */
double beat_bpm(const struct beat *b, double now);

enum beat_state beat_state(const struct beat *b, double now);
const char *beat_state_name(enum beat_state s);
const char *trend_name(enum trend t);

#endif
