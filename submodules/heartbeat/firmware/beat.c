#include "beat.h"

#include <string.h>

void beat_init(struct beat *b) {
    memset(b, 0, sizeof *b);
    b->below_since = -1;
    b->last_beat = -1;
    b->bin_start = -1;
}

/* the typical interval now: the intervals of the last 4 s, BEAT_USE_MS (at least the last
 * 5), sorted, without the shortest and the longest, averaged */
static double typical_interval(const struct beat *b) {
    double s[BEAT_INTERVALS], sum = 0;
    int n = 0, i, j, first;

    for (first = b->n_intervals; first > 0; first--) {
        int count = b->n_intervals - first + 1;
        if (count > BEAT_USE_MIN && b->interval_end[first - 1] < b->last_beat - BEAT_USE_MS) break;
    }
    for (i = first; i < b->n_intervals; i++) {
        double x = b->interval[i];
        for (j = n; j > 0 && s[j - 1] > x; j--) s[j] = s[j - 1];
        s[j] = x;
        n++;
    }
    if (n >= 5) {          /* drop the shortest and the longest */
        for (i = 1; i < n - 1; i++) sum += s[i];
        return sum / (n - 2);
    }
    for (i = 0; i < n; i++) sum += s[i];
    return sum / n;
}

/* average over the last 2 s and peak over the last 10 s (BEAT_BINS), from the closed bins */
static void close_bin(struct beat *b) {
    int i, k, have;
    double sum = 0, peak = -1e9;

    b->mean[b->next_bin] = b->bin_sum / b->bin_n;
    b->max[b->next_bin] = b->bin_max;
    b->next_bin = (b->next_bin + 1) % BEAT_BINS;
    b->bins_seen++;

    have = b->bins_seen < BEAT_BINS ? b->bins_seen : BEAT_BINS;
    for (i = 1; i <= have; i++) {
        k = (b->next_bin - i + BEAT_BINS) % BEAT_BINS;
        if (i <= BEAT_AVG_BINS) sum += b->mean[k];
        if (b->max[k] > peak) peak = b->max[k];
    }
    b->avg = sum / (have < BEAT_AVG_BINS ? have : BEAT_AVG_BINS);
    b->peak = peak;
    b->threshold = b->avg + BEAT_LEVEL * (b->peak - b->avg);
}

static void add_interval(struct beat *b, double ms) {
    if (b->n_intervals == BEAT_INTERVALS) {
        memmove(b->interval, b->interval + 1, (BEAT_INTERVALS - 1) * sizeof(double));
        memmove(b->interval_end, b->interval_end + 1, (BEAT_INTERVALS - 1) * sizeof(double));
        b->n_intervals--;
    }
    b->interval[b->n_intervals] = ms;
    b->interval_end[b->n_intervals] = b->last_beat;
    b->n_intervals++;
}

static void update_trend(struct beat *b, double t) {
    double bpm = beat_bpm(b, t);
    double mx = 0, my = 0, sxy = 0, sxx = 0;
    int i;

    if (bpm <= 0) {
        b->trend_n = 0;
        b->trend = TREND_UNKNOWN;
        return;
    }
    if (b->trend_n == TREND_POINTS) {
        memmove(b->trend_bpm, b->trend_bpm + 1, (TREND_POINTS - 1) * sizeof(double));
        b->trend_n--;
    }
    b->trend_bpm[b->trend_n++] = bpm;
    if (b->trend_n < TREND_POINTS) return;

    /* least squares slope, x in seconds */
    for (i = 0; i < TREND_POINTS; i++) {
        mx += i * TREND_EVERY_MS / 1000;
        my += b->trend_bpm[i];
    }
    mx /= TREND_POINTS;
    my /= TREND_POINTS;
    for (i = 0; i < TREND_POINTS; i++) {
        double x = i * TREND_EVERY_MS / 1000 - mx;
        sxy += x * (b->trend_bpm[i] - my);
        sxx += x * x;
    }
    b->slope = sxy / sxx;

    if (b->slope > TREND_UP) b->trend = TREND_RISING;
    else if (b->slope < -TREND_UP) b->trend = TREND_FALLING;
    else if (b->slope < TREND_FLAT && b->slope > -TREND_FLAT) b->trend = TREND_STABLE;
    else if (b->trend == TREND_UNKNOWN) b->trend = TREND_STABLE;
}

int beat_sample(struct beat *b, double t, double v) {
    int found = 0;

    /* 1. the 10 ms bins */
    if (b->bin_start < 0) b->bin_start = t;
    if (t - b->bin_start >= BEAT_BIN_MS && b->bin_n > 0) {
        close_bin(b);
        b->bin_start += BEAT_BIN_MS;
        if (t - b->bin_start >= BEAT_BIN_MS) b->bin_start = t; /* after a gap */
        b->bin_n = 0;
    }
    if (b->bin_n == 0 || v > b->bin_max) b->bin_max = v;
    b->bin_sum = b->bin_n == 0 ? v : b->bin_sum + v;
    b->bin_n++;

    if (b->trend_next == 0) b->trend_next = t + TREND_EVERY_MS;
    if (t >= b->trend_next) {
        update_trend(b, t);
        b->trend_next += TREND_EVERY_MS;
        if (b->trend_next <= t) b->trend_next = t + TREND_EVERY_MS;
    }

    if (b->bins_seen < BEAT_START_BINS || b->peak - b->avg < BEAT_MIN_SWING) {
        b->armed = 0;
        b->below_since = -1;
        b->last_t = t;
        b->last_v = v;
        return 0;
    }

    /* 2. arm: below the average long enough, so a glitch cannot arm it; a sample just
     * above the average (noise, 10 % of the swing) does not restart the wait */
    if (v < b->avg + 0.10 * (b->peak - b->avg)) {
        double need = BEAT_ARM_MIN;
        if (b->n_intervals > 0) need = BEAT_ARM_PART * typical_interval(b);
        if (need < BEAT_ARM_MIN) need = BEAT_ARM_MIN;
        if (need > BEAT_ARM_MAX) need = BEAT_ARM_MAX;
        if (b->below_since < 0) b->below_since = t;
        if (t - b->below_since >= need) b->armed = 1;
    } else {
        b->below_since = -1;
    }

    /* 3. a beat: rising through the threshold while armed */
    if (b->armed && b->last_v < b->threshold && v >= b->threshold) {
        /* when exactly it crossed, between the two samples */
        double tc = b->last_t + (b->threshold - b->last_v) / (v - b->last_v) * (t - b->last_t);
        b->armed = 0;
        if (b->last_beat < 0 || tc - b->last_beat >= BEAT_REFRACTORY) {
            double ms = tc - b->last_beat;
            int first = b->last_beat < 0;
            b->last_beat = tc;
            if (!first) {
                if (ms <= BEAT_MAX_GAP) add_interval(b, ms);
                else b->n_intervals = 0;
            }
            b->beats++;
            found = 1;
        }
    }

    b->last_t = t;
    b->last_v = v;
    return found;
}

double beat_bpm(const struct beat *b, double now) {
    if (b->last_beat < 0 || now - b->last_beat > BEAT_MAX_GAP || b->n_intervals < 3) return 0;
    return 60000.0 / typical_interval(b) * BEAT_SETUP_FIX;
}

enum beat_state beat_state(const struct beat *b, double now) {
    if (b->bins_seen < BEAT_START_BINS) return BEAT_STARTING;
    if (b->peak - b->avg < BEAT_MIN_SWING) return BEAT_NO_SIGNAL;
    if (beat_bpm(b, now) > 0) return BEAT_OK;
    return BEAT_SEARCHING;
}

const char *beat_state_name(enum beat_state s) {
    switch (s) {
    case BEAT_STARTING: return "STARTING";
    case BEAT_NO_SIGNAL: return "NO SIGNAL";
    case BEAT_SEARCHING: return "SEARCHING";
    case BEAT_OK: return "OK";
    }
    return "?";
}

const char *trend_name(enum trend t) {
    switch (t) {
    case TREND_UNKNOWN: return "--";
    case TREND_STABLE: return "STABLE";
    case TREND_RISING: return "RISING";
    case TREND_FALLING: return "FALLING";
    }
    return "?";
}
