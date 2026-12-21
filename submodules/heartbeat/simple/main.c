/*
 * Heartbeat board, everything in one file.
 *
 * A light sensor on IO_A1 sees the baby's LED. A second thread reads it 1000 times a
 * second and looks for beats (the LCD takes tens of ms to draw, so it must not share the
 * loop or beats would be missed). The main loop sends the BPM as text on UART0 TX
 * (IO_AR1), draws the LCD, writes rr.csv and prints one status line per second.
 *
 * BTN0: switch the LCD between the live view and the R-R plot.  BTN1: start a new run
 * (clears the plot and rr.csv).  Stop with Ctrl+C.
 */
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <libpynq.h>

/* ---------- the beat detector ---------- */
/* The signal is kept as 10 ms bins (mean and max), 1000 bins = 10 s. A beat is the
 * signal rising through a threshold that sits 40 % of the way from the 2 s average up
 * to the 10 s peak. */
double mean[1000], top[1000];          /* per bin */
double bin_sum, bin_max, bin_start;    /* the bin being filled */
int bin_n, bins_seen, next_bin;
double avg, peak, threshold;           /* from the closed bins */
double last_t, last_v;                 /* the previous sample */
double below_since;                    /* when the signal went below the average, -1 if not */
int armed;                             /* 1 once it was below the average long enough */
double last_beat;                      /* time of the last beat, -1 if none yet */
double interval[16], interval_end[16]; /* the last 16 intervals (ms) and when each ended */
int n_intervals, beats;
double trend_bpm[16], trend_next;      /* one BPM value every 0.5 s, 8 s in total */
int trend_n;
int trend;                             /* 0 unknown, 1 stable, 2 rising, 3 falling */
const char *trend_names[] = {"--", "STABLE", "RISING", "FALLING"};
const char *state_names[] = {"STARTING", "NO SIGNAL", "SEARCHING", "OK"};

void reset_detector(void) {
    bin_start = -1;
    below_since = -1;
    last_beat = -1;
    bin_n = bins_seen = next_bin = armed = n_intervals = beats = trend_n = trend = 0;
    avg = peak = threshold = trend_next = 0;
}

/* The typical interval: the intervals of the last 4 s (but at least the last 5), sorted,
 * without the shortest and longest, averaged. Needs at least one interval. */
double typical_interval(void) {
    double s[16], sum = 0;
    int n = 0, i, j, first;

    first = n_intervals;
    while (first > 0 && !(n_intervals - first + 1 > 5 && interval_end[first - 1] < last_beat - 4000)) first--;
    for (i = first; i < n_intervals; i++) {      /* insertion sort */
        double x = interval[i];
        for (j = n; j > 0 && s[j - 1] > x; j--) s[j] = s[j - 1];
        s[j] = x;
        n++;
    }
    if (n >= 5) {
        for (i = 1; i < n - 1; i++) sum += s[i];
        return sum / (n - 2);
    }
    for (i = 0; i < n; i++) sum += s[i];
    return sum / n;
}

/* BPM as the setup's screen shows it; 0 if none (no beat for 3 s, or under 3 intervals).
 * The setup's LED runs 1 % slower than its screen, hence * 1.01. */
double get_bpm(double now) {
    if (last_beat < 0 || now - last_beat > 3000 || n_intervals < 3) return 0;
    return 60000.0 / typical_interval() * 1.01;
}

/* 0 starting (first second), 1 no signal, 2 searching, 3 ok */
int get_state(double now) {
    if (bins_seen < 100) return 0;
    if (peak - avg < 0.05) return 1;
    if (get_bpm(now) > 0) return 3;
    return 2;
}

/* One sample: t in ms (always growing), v in volts. Returns 1 if it completes a beat. */
int detect(double t, double v) {
    int found = 0;

    /* 1. fill the 10 ms bins */
    if (bin_start < 0) bin_start = t;
    if (t - bin_start >= 10 && bin_n > 0) {
        /* the bin is full: store it, then redo the average (last 2 s) and the peak (last 10 s) */
        int i, k, have;
        double sum = 0;
        mean[next_bin] = bin_sum / bin_n;
        top[next_bin] = bin_max;
        next_bin = (next_bin + 1) % 1000;
        bins_seen++;
        have = bins_seen < 1000 ? bins_seen : 1000;
        peak = -1e9;
        for (i = 1; i <= have; i++) {
            k = (next_bin - i + 1000) % 1000;
            if (i <= 200) sum += mean[k];
            if (top[k] > peak) peak = top[k];
        }
        avg = sum / (have < 200 ? have : 200);
        threshold = avg + 0.40 * (peak - avg);

        bin_start += 10;
        if (t - bin_start >= 10) bin_start = t;  /* after a gap */
        bin_n = 0;
    }
    if (bin_n == 0 || v > bin_max) bin_max = v;
    bin_sum = bin_n == 0 ? v : bin_sum + v;
    bin_n++;

    /* every 0.5 s: add the BPM to the list and take the slope over the last 8 s (least squares) */
    if (trend_next == 0) trend_next = t + 500;
    if (t >= trend_next) {
        double bpm = get_bpm(t), slope, mx = 0, my = 0, sxy = 0, sxx = 0;
        int i;
        trend_next += 500;
        if (bpm <= 0) {
            trend_n = 0;
            trend = 0;
        } else {
            if (trend_n == 16) {                     /* full: drop the oldest */
                for (i = 1; i < 16; i++) trend_bpm[i - 1] = trend_bpm[i];
                trend_n--;
            }
            trend_bpm[trend_n++] = bpm;
            if (trend_n == 16) {
                for (i = 0; i < 16; i++) {
                    mx += i * 0.5;
                    my += trend_bpm[i];
                }
                mx /= 16;
                my /= 16;
                for (i = 0; i < 16; i++) {
                    double x = i * 0.5 - mx;
                    sxy += x * (trend_bpm[i] - my);
                    sxx += x * x;
                }
                slope = sxy / sxx;                   /* BPM per second */

                if (slope > 0.6) trend = 2;
                else if (slope < -0.6) trend = 3;
                else if (slope < 0.3 && slope > -0.3) trend = 1;
                else if (trend == 0) trend = 1;
            }
        }
    }

    /* wait for 1 s of signal, and for a signal that really swings (0.05 V) */
    if (bins_seen < 100 || peak - avg < 0.05) {
        armed = 0;
        below_since = -1;
        last_t = t;
        last_v = v;
        return 0;
    }

    /* 2. arm: the signal must stay below the average for 12 % of an interval (25 to 60 ms),
     * so a short glitch cannot arm it */
    if (v < avg + 0.10 * (peak - avg)) {     /* noise just above the average does not restart the wait */
        double need = 25;
        if (n_intervals > 0) need = 0.12 * typical_interval();
        if (need < 25) need = 25;
        if (need > 60) need = 60;
        if (below_since < 0) below_since = t;
        if (t - below_since >= need) armed = 1;
    } else {
        below_since = -1;
    }

    /* 3. a beat: rising through the threshold while armed */
    if (armed && last_v < threshold && v >= threshold) {
        /* when it crossed, between the two samples */
        double tc = last_t + (threshold - last_v) / (v - last_v) * (t - last_t);
        armed = 0;
        if (last_beat < 0 || tc - last_beat >= 200) {      /* nothing within 200 ms of a beat */
            double ms = tc - last_beat;
            int first = last_beat < 0;
            last_beat = tc;
            if (!first) {
                if (ms <= 3000) {                          /* keep the interval */
                    if (n_intervals == 16) {
                        for (int i = 1; i < 16; i++) {
                            interval[i - 1] = interval[i];
                            interval_end[i - 1] = interval_end[i];
                        }
                        n_intervals--;
                    }
                    interval[n_intervals] = ms;
                    interval_end[n_intervals] = last_beat;
                    n_intervals++;
                } else {
                    n_intervals = 0;                       /* too long a pause: start over */
                }
            }
            beats++;
            found = 1;
        }
    }

    last_t = t;
    last_v = v;
    return found;
}

/* ---------- shared between the sampling thread and the main loop (under the lock) ---------- */
pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
volatile int stop = 0;                 /* Ctrl+C sets it */
float wave[300];                       /* the strip: highest reading of every 5 ms, 1.5 s */
unsigned char wave_beat[300];          /* 1 where a beat was found */
int wave_head;
float vmin = 9, vmax = -9;             /* of the last second, for the log */
unsigned long late;                    /* samples more than 1 ms late */
float rr_t[4000], rr_ms[4000];         /* the run's beats: time (s), R-R interval (ms) */
int rr_n;
double run_start, prev_beat = -1;

/* ---------- screen ---------- */
display_t d;
FontxFile fx16[2], fx32[2];
char shown[4][32];                     /* the text on screen, to redraw a line only when it changes */

void on_signal(int sig) {
    (void)sig;
    stop = 1;
}

/* the sampling thread: one reading every 1 ms */
void *sampler(void *arg) {
    struct timespec next, ts;
    float slot_max = 0;
    int slot_n = 0, slot_beat = 0;
    (void)arg;

    clock_gettime(CLOCK_MONOTONIC, &next);
    while (!stop) {
        double t, v;
        next.tv_nsec += 1000000;               /* 1 ms later */
        if (next.tv_nsec >= 1000000000) {
            next.tv_nsec -= 1000000000;
            next.tv_sec++;
        }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);

        clock_gettime(CLOCK_MONOTONIC, &ts);
        t = ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
        v = adc_read_channel(ADC1);

        pthread_mutex_lock(&lock);
        if (t - (next.tv_sec * 1000.0 + next.tv_nsec / 1e6) > 1.0) late++;
        if (detect(t, v)) {
            slot_beat = 1;
            /* the R-R interval of this beat, unless it is the first of the run or after a pause */
            if (prev_beat >= 0 && last_beat - prev_beat < 3000 && rr_n < 4000) {
                rr_t[rr_n] = (float)((last_beat - run_start) / 1000.0);
                rr_ms[rr_n] = (float)(last_beat - prev_beat);
                rr_n++;
            }
            prev_beat = last_beat;
        }
        if (v < vmin) vmin = (float)v;
        if (v > vmax) vmax = (float)v;
        if (slot_n == 0 || v > slot_max) slot_max = (float)v;
        if (++slot_n == 5) {                   /* 5 readings = one point of the strip */
            wave[wave_head] = slot_max;
            wave_beat[wave_head] = (unsigned char)slot_beat;
            wave_head = (wave_head + 1) % 300;
            slot_n = 0;
            slot_beat = 0;
        }
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}

/* start a new run: empty the R-R list and rr.csv */
FILE *new_run(double now) {
    FILE *f;
    pthread_mutex_lock(&lock);
    rr_n = 0;
    run_start = now;
    prev_beat = -1;
    pthread_mutex_unlock(&lock);
    f = fopen("rr.csv", "w");
    if (f == NULL) f = fopen("/home/student/rr.csv", "w");   /* started at boot: another folder */
    if (f != NULL) fprintf(f, "time_s,rr_ms\n");
    return f;
}

/* draw a line of text only when it changed; the padding erases the old text.
 * (The library quits when something is drawn outside 240 x 240, and it takes y as the
 * bottom of the text, so y stays between 16 and 224.) */
void text(int line, FontxFile *fx, int x, int y, int width, const char *s, uint16_t color) {
    char padded[32];
    snprintf(padded, sizeof padded, "%-*.*s", width, width, s);
    if (strcmp(padded, shown[line]) == 0) return;
    strcpy(shown[line], padded);
    displayDrawString(&d, fx, x, y, (uint8_t *)padded, color);
}

int main(void) {
    int i, view = 0, written = 0, screen = 0, btn[2] = {0, 0};
    FILE *rr_file;
    float copy_t[4000], copy_ms[4000], w[300];
    unsigned char wb[300];
    pthread_t thread;
    struct timespec ts;
    double start, next_send, next_display, next_log, next_rr;
    unsigned long sent = 0, dropped = 0;
    const char *dirs[] = {"../../fonts/", "/home/student/libpynq-5EWC0-2023-v0.2.6/fonts/"};

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    pynq_init();
    adc_init();
    buttons_init();
    switchbox_set_pin(IO_AR1, SWB_UART0_TX);
    uart_init(UART0);
    uart_reset_fifos(UART0);

    /* the display library quits when a font file is missing, so look first.
     * At boot the program does not start in its own folder: hence the second path. */
    /* The font library keeps a pointer to the file name, not a copy, and opens the file only
     * at the first character drawn: these must live as long as main, not only inside the loop. */
    static char f16[200], f32[200];
    for (i = 0; i < 2 && !screen; i++) {
        snprintf(f16, sizeof f16, "%sILGH16XB.FNT", dirs[i]);
        snprintf(f32, sizeof f32, "%sILGH32XB.FNT", dirs[i]);
        if (access(f16, R_OK) == 0 && access(f32, R_OK) == 0) {
            display_init(&d);
            displayFillScreen(&d, RGB_BLACK);
            InitFontx(fx16, f16, "");
            InitFontx(fx32, f32, "");
            displaySetFontDirection(&d, TEXT_DIRECTION0);
            displaySetFontFill(&d, RGB_BLACK);
            screen = 1;
        }
    }
    if (!screen) printf("font files not found: running without display\n");

    reset_detector();
    clock_gettime(CLOCK_MONOTONIC, &ts);
    start = ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
    rr_file = new_run(start);
    pthread_create(&thread, NULL, sampler, NULL);
    printf("heartbeat: ADC1 (IO_A1) at 1 kHz, BPM on UART0 TX (IO_AR1)\n");

    next_send = next_display = next_log = next_rr = start;
    while (!stop) {
        double now, bpm;
        int state, tr;
        float thr, lo, hi;

        clock_gettime(CLOCK_MONOTONIC, &ts);
        now = ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
        pthread_mutex_lock(&lock);
        bpm = get_bpm(now);
        state = get_state(now);
        tr = trend;
        thr = (float)threshold;
        lo = vmin;
        hi = vmax;
        pthread_mutex_unlock(&lock);

        /* every 100 ms: the BPM as text, e.g. "123.45000\n"; nothing without a BPM.
         * Give up on a text if the UART stays full for 5 ms. */
        if (now >= next_send) {
            if (bpm > 0) {
                char msg[24];
                int ok = 1;
                snprintf(msg, sizeof msg, "%.5f\n", bpm);
                for (i = 0; msg[i] != 0 && ok; i++) {
                    int waited = 0;
                    while (!uart_has_space(UART0) && ok) {
                        if (++waited > 5) ok = 0;
                        else sleep_msec(1);
                    }
                    if (ok) uart_send(UART0, (uint8_t)msg[i]);
                }
                if (ok) sent++;
                else dropped++;
            }
            next_send += 100;
        }

        /* buttons, acting on the press */
        for (i = 0; i < 2; i++) {
            int b = get_button_state(i);
            if (b && !btn[i]) {
                if (i == 0 && screen) {              /* BTN0: other view */
                    view = !view;
                    memset(shown, 0, sizeof shown);
                    displayFillScreen(&d, RGB_BLACK);
                    next_display = next_rr = now;
                } else if (i == 1) {                 /* BTN1: new run */
                    if (rr_file != NULL) fclose(rr_file);
                    rr_file = new_run(now);
                    written = 0;
                    next_rr = now;
                    printf("new run: R-R plot and rr.csv cleared\n");
                }
            }
            btn[i] = b;
        }

        /* new beats to rr.csv, and the plot (every 2 s) */
        pthread_mutex_lock(&lock);
        int n = rr_n;
        for (i = written; i < n; i++) {
            copy_t[i] = rr_t[i];
            copy_ms[i] = rr_ms[i];
        }
        pthread_mutex_unlock(&lock);
        for (i = written; i < n && rr_file != NULL; i++) fprintf(rr_file, "%.3f,%.1f\n", copy_t[i], copy_ms[i]);
        written = n;
        if (screen && view == 1 && now >= next_rr) {
            /* the R-R plot: interval (ms) against time (s) for the whole run, axes with their
             * scale. One vertical line per pixel column, from the lowest to the highest point. */
            char s[32];
            float tmax = 60, rlo = 1e9f, rhi = 0;
            int x, lo_ms, hi_ms, t_end;
            short cmin[188], cmax[188];            /* per pixel column: x 44..231 */

            for (i = 0; i < n; i++) {
                if (copy_ms[i] < rlo) rlo = copy_ms[i];
                if (copy_ms[i] > rhi) rhi = copy_ms[i];
                if (copy_t[i] > tmax) tmax = copy_t[i];
            }
            if (n == 0) rlo = 200, rhi = 1000;
            lo_ms = (int)(rlo / 100) * 100;        /* round the scale to whole 100 ms and 60 s */
            hi_ms = ((int)(rhi / 100) + 1) * 100;
            t_end = ((int)(tmax / 60) + 1) * 60;

            snprintf(s, sizeof s, "R-R INTERVAL  %d beats", n);
            text(0, fx16, 8, 20, 26, s, RGB_WHITE);
            displayDrawFillRect(&d, 0, 22, 239, 239, RGB_BLACK);
            memset(shown + 1, 0, sizeof shown - sizeof shown[0]);
            text(1, fx16, 4, 38, 5, "ms", RGB_GRAY);
            snprintf(s, sizeof s, "%4d", hi_ms);
            displayDrawString(&d, fx16, 4, 54, (uint8_t *)s, RGB_GRAY);
            snprintf(s, sizeof s, "%4d", lo_ms);
            displayDrawString(&d, fx16, 4, 196, (uint8_t *)s, RGB_GRAY);
            displayDrawString(&d, fx16, 40, 214, (uint8_t *)"0", RGB_GRAY);
            snprintf(s, sizeof s, "%ds", t_end);
            displayDrawString(&d, fx16, 231 - 8 * (int)strlen(s), 214, (uint8_t *)s, RGB_GRAY);
            displayDrawString(&d, fx16, 92, 214, (uint8_t *)"time", RGB_GRAY);
            displayDrawLine(&d, 44, 40, 44, 196, RGB_GRAY);           /* y axis */
            displayDrawLine(&d, 44, 196, 231, 196, RGB_GRAY);         /* x axis */
            for (i = 1; i < 4; i++) {                                 /* tick marks at quarters */
                int gx = 44 + 187 * i / 4, gy = 196 - 156 * i / 4;
                displayDrawLine(&d, gx, 193, gx, 196, RGB_GRAY);
                displayDrawLine(&d, 44, gy, 47, gy, RGB_GRAY);
            }

            for (x = 0; x <= 187; x++) cmin[x] = 9999, cmax[x] = -1;
            for (i = 0; i < n; i++) {
                int y = 196 - (int)((copy_ms[i] - lo_ms) / (float)(hi_ms - lo_ms) * 156);
                x = (int)(copy_t[i] / t_end * 187);
                if (y < 40) y = 40;
                if (y > 195) y = 195;
                if (y < cmin[x]) cmin[x] = (short)y;
                if (y > cmax[x]) cmax[x] = (short)y;
            }
            for (x = 1; x <= 187; x++)
                if (cmax[x] >= 0) displayDrawLine(&d, 44 + x, cmin[x], 44 + x, cmax[x], RGB_GREEN);
            next_rr = now + 2000;
        }

        /* the live view, every 250 ms */
        if (screen && view == 0 && now >= next_display) {
            float wmin = 9, wmax = -9;
            pthread_mutex_lock(&lock);
            for (i = 0; i < 300; i++) {
                int k = (wave_head + i) % 300;       /* oldest first */
                w[i] = wave[k];
                wb[i] = wave_beat[k];
                wave_beat[k] = 0;                    /* a tick is drawn once, then scrolls away */
                if (wave[k] < wmin) wmin = wave[k];
                if (wave[k] > wmax) wmax = wave[k];
            }
            pthread_mutex_unlock(&lock);
            /* BPM, trend, state, and the strip with the threshold and a red tick per beat */
            {
                char s[48];
                uint16_t color = bpm > 0 ? RGB_GREEN : RGB_YELLOW;
                int lastx = -1, lasty = -1, ty;
                float wlo = wmin, whi = wmax;

                snprintf(s, sizeof s, "HEARTBEAT  %s", state_names[state]);
                text(0, fx16, 8, 22, 26, s, RGB_WHITE);
                if (bpm > 0) snprintf(s, sizeof s, "%3.0f", bpm);
                else snprintf(s, sizeof s, " --");
                text(1, fx32, 8, 72, 3, s, color);
                snprintf(s, sizeof s, "BPM %s", trend_names[tr]);
                text(2, fx16, 64, 66, 12, s, color);

                /* the strip is the box x 8..231, y 86..186 */
                displayDrawFillRect(&d, 8, 86, 231, 186, RGB_BLACK);
                displayDrawRect(&d, 8, 86, 231, 186, RGB_GRAY);
                if (whi - wlo < 0.05f) whi = wlo + 0.05f;
                wlo -= (whi - wlo) * 0.05f;
                whi += (whi - wlo) * 0.05f;
                ty = 186 - (int)((thr - wlo) / (whi - wlo) * 100);
                if (ty > 86 && ty < 186) displayDrawLine(&d, 9, ty, 230, ty, RGB_GRAY);
                for (i = 0; i < 300; i++) {
                    int x = 9 + i * 221 / 300;
                    int y = 186 - (int)((w[i] - wlo) / (whi - wlo) * 100);
                    if (y < 87) y = 87;
                    if (y > 185) y = 185;
                    if (lastx >= 0 && x != lastx) displayDrawLine(&d, lastx, lasty, x, y, RGB_CYAN);
                    if (wb[i]) displayDrawLine(&d, x, 176, x, 185, RGB_RED);
                    lastx = x;
                    lasty = y;
                }

                snprintf(s, sizeof s, "%.2f-%.2fV  1.5s  tx %lu", wmin, wmax, sent % 100000);
                text(3, fx16, 8, 206, 26, s, RGB_CYAN);
            }
            next_display += 250;
            if (next_display < now) next_display = now + 250;
        }

        /* once a second: one status line (docs/test-readings.md explains it) */
        if (now >= next_log) {
            printf("%-9s bpm %6.1f %-7s | signal %.3f..%.3f V threshold %.3f | sent %lu dropped %lu late %lu\n",
                   state_names[state], bpm, trend_names[tr], lo, hi, thr, sent, dropped, late);
            fflush(stdout);
            if (rr_file != NULL) fflush(rr_file);
            pthread_mutex_lock(&lock);
            vmin = 9;
            vmax = -9;
            pthread_mutex_unlock(&lock);
            next_log += 1000;
        }
        sleep_msec(10);
    }

    pthread_join(thread, NULL);
    printf("stopping: sent=%lu dropped=%lu late=%lu\n", sent, dropped, late);
    if (rr_file != NULL) fclose(rr_file);
    if (screen) display_destroy(&d);
    buttons_destroy();
    uart_destroy(UART0);
    adc_destroy();
    pynq_destroy();
    printf("stopped cleanly\n");
    return 0;
}
