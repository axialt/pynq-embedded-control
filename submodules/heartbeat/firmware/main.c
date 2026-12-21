/*
 * Heartbeat module - PYNQ side.
 *
 * A thread reads the light sensor on IO_A1 (ADC1) 1000 times per second and
 * gives every reading to beat.c. It has its own thread because drawing on the
 * LCD takes tens of ms, and an R wave at 240 BPM lasts 5 ms: sampled in the
 * same loop, about one beat in ten is lost (see tests/test_beat.c).
 *
 * The main loop:
 *   - every 100 ms sends the BPM as text, "123.45000\n", on UART0 TX (IO_AR1),
 *     the same format the crying board sends and the decision board reads.
 *     Nothing is sent while there is no valid BPM.
 *   - every 250 ms updates the LCD (ui.c)
 *   - every second prints one status line
 *   - writes the R-R interval of every beat to rr.csv (time_s,rr_ms)
 *
 * Buttons: BTN0 switches the LCD between the live view and the R-R plot of the run
 * (ECG bonus: R-R interval against time for the whole calming run). BTN1 starts a new run:
 * clears the plot and rr.csv. Press BTN1 when the calming run starts.
 *
 * Wiring:  IO_A1  <- output of the sensor circuit (hardware/README.md)
 *          IO_AR1 -> UART0 TX -> backbone -> decision board UART0 RX
 *          GND shared
 *
 * Run:   ./main              normal
 *        ./main --no-display without the LCD
 * Stop with Ctrl+C.
 */
#define _POSIX_C_SOURCE 200809L

#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <libpynq.h>
#include "beat.h"
#include "ui.h"

/* ---- Wiring: change here if your pins differ ---- */
#define HB_ADC     ADC1          /* analog input = pin IO_A1 */
#define HB_UART    UART0
#define HB_TX_PIN  IO_AR1
#define HB_TX_FUNC SWB_UART0_TX

#define SAMPLE_US     1000       /* 1 kHz */
#define SEND_MS       100   /* the decision board asks for at least 10 values a second (Section 2) */
#define DISPLAY_MS    250
#define LOG_MS        1000
#define UART_WAIT_MS  5

#define FONT_DIR_BOARD "/home/student/libpynq-5EWC0-2023-v0.2.6/fonts/"

static volatile sig_atomic_t stop = 0;

/* shared between the sampling thread and the main loop, under the lock */
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static struct beat det;
static float wave[UI_WAVE];      /* the strip: the highest reading of every 5 ms */
static unsigned char wave_beat[UI_WAVE];
static int wave_head;
static float vmin = 9, vmax = -9; /* of the last second, for the log */
static unsigned long late;        /* samples more than 1 ms late */
static float rr_t[UI_RR_MAX], rr_ms[UI_RR_MAX];   /* the run's beats: time (s), R-R (ms) */
static int rr_n;
static double run_start, prev_beat = -1;

static void on_signal(int sig) {
    (void)sig;
    stop = 1;
}

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

static void *sampler(void *arg) {
    struct timespec next;
    float slot_max = 0;
    int slot_n = 0, slot_beat = 0;
    (void)arg;

    clock_gettime(CLOCK_MONOTONIC, &next);
    while (!stop) {
        double t, v;
        next.tv_nsec += SAMPLE_US * 1000;
        if (next.tv_nsec >= 1000000000) {
            next.tv_nsec -= 1000000000;
            next.tv_sec++;
        }
        clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &next, NULL);

        t = now_ms();
        v = adc_read_channel(HB_ADC);

        pthread_mutex_lock(&lock);
        if (t - (next.tv_sec * 1000.0 + next.tv_nsec / 1e6) > 1.0) late++;
        if (beat_sample(&det, t, v)) {
            slot_beat = 1;
            if (prev_beat >= 0 && det.last_beat - prev_beat < BEAT_MAX_GAP && rr_n < UI_RR_MAX) {
                rr_t[rr_n] = (float)((det.last_beat - run_start) / 1000.0);
                rr_ms[rr_n] = (float)(det.last_beat - prev_beat);
                rr_n++;
            }
            prev_beat = det.last_beat;
        }
        if (v < vmin) vmin = (float)v;
        if (v > vmax) vmax = (float)v;
        if (slot_n == 0 || v > slot_max) slot_max = (float)v;
        if (++slot_n == 5) {
            wave[wave_head] = slot_max;
            wave_beat[wave_head] = (unsigned char)slot_beat;
            wave_head = (wave_head + 1) % UI_WAVE;
            slot_n = 0;
            slot_beat = 0;
        }
        pthread_mutex_unlock(&lock);
    }
    return NULL;
}

/* The display library ends the program when a font file is missing, so look first.
 * At boot the program does not start in its own folder: hence the absolute path. */
static const char *find_font(const char *name) {
    static char path[2][256];
    static int which;
    const char *dirs[] = {"../../fonts/", FONT_DIR_BOARD, NULL};
    const char *env = getenv("RYB_FONT_DIR");
    int i;
    which = !which;
    if (env != NULL) {
        snprintf(path[which], sizeof path[which], "%s/%s", env, name);
        if (access(path[which], R_OK) == 0) return path[which];
    }
    for (i = 0; dirs[i] != NULL; i++) {
        snprintf(path[which], sizeof path[which], "%s%s", dirs[i], name);
        if (access(path[which], R_OK) == 0) return path[which];
    }
    return NULL;
}

/* sends a text, gives up if the UART stays full */
static int send_text(const char *msg) {
    int i;
    for (i = 0; msg[i] != 0; i++) {
        int waited = 0;
        while (!uart_has_space(HB_UART)) {
            if (++waited > UART_WAIT_MS) return 0;
            sleep_msec(1);
        }
        uart_send(HB_UART, (uint8_t)msg[i]);
    }
    return 1;
}

static FILE *new_run(double now) {
    FILE *f;
    pthread_mutex_lock(&lock);
    rr_n = 0;
    run_start = now;
    prev_beat = -1;
    pthread_mutex_unlock(&lock);
    f = fopen("rr.csv", "w");
    if (f == NULL) f = fopen("/home/student/rr.csv", "w");     /* started at boot, elsewhere */
    if (f != NULL) fprintf(f, "time_s,rr_ms\n");
    else printf("cannot write rr.csv: the R-R plot is on the LCD only\n");
    return f;
}

int main(int argc, char **argv) {
    int want_display = 1, ui_on = 0, i, view = 0, written = 0, btn[2] = {0, 0};
    FILE *rr_file;
    static float copy_t[UI_RR_MAX], copy_ms[UI_RR_MAX];
    struct ui ui;
    struct ui_data ud;
    pthread_t thread;
    double next_send, next_display, next_log, next_rr;
    unsigned long sent = 0, dropped = 0;

    for (i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--no-display") == 0 || strcmp(argv[i], "-n") == 0) {
            want_display = 0;
        } else {
            fprintf(stderr, "usage: %s [--no-display]\n", argv[0]);
            return 2;
        }
    }
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);

    pynq_init();
    adc_init();
    buttons_init();
    switchbox_set_pin(HB_TX_PIN, HB_TX_FUNC);
    uart_init(HB_UART);
    uart_reset_fifos(HB_UART);

    if (want_display) {
        const char *f16 = find_font("ILGH16XB.FNT");
        const char *f32 = find_font("ILGH32XB.FNT");
        if (f16 != NULL) {
            ui_init(&ui, f16, f32);
            ui_on = 1;
        } else {
            printf("font file not found: running without display\n");
        }
    }

    beat_init(&det);
    rr_file = new_run(now_ms());
    if (pthread_create(&thread, NULL, sampler, NULL) != 0) {
        printf("could not start the sampling thread\n");
        if (ui_on) ui_close(&ui);
        buttons_destroy();
        uart_destroy(HB_UART);
        adc_destroy();
        pynq_destroy();
        return 1;
    }
    printf("heartbeat: ADC1 (IO_A1) at 1 kHz, BPM on UART0 TX (IO_AR1)\n");

    next_send = next_display = next_log = next_rr = now_ms();
    while (!stop) {
        double now = now_ms(), bpm;
        enum beat_state st;
        enum trend tr;
        float thr, lo, hi;

        pthread_mutex_lock(&lock);
        bpm = beat_bpm(&det, now);
        st = beat_state(&det, now);
        tr = det.trend;
        thr = (float)det.threshold;
        lo = vmin;
        hi = vmax;
        pthread_mutex_unlock(&lock);

        if (now >= next_send) {
            if (bpm > 0) {
                char msg[24];
                snprintf(msg, sizeof msg, "%.5f\n", bpm);
                if (send_text(msg)) sent++;
                else dropped++;
            }
            next_send += SEND_MS;
        }

        /* buttons, on the press */
        for (i = 0; i < 2; i++) {
            int b = get_button_state(i);
            if (b && !btn[i]) {
                if (i == 0 && ui_on) {
                    view = !view;
                    ui_clear(&ui);
                    next_display = next_rr = now;
                } else if (i == 1) {
                    if (rr_file != NULL) fclose(rr_file);
                    rr_file = new_run(now);
                    written = 0;
                    next_rr = now;
                    printf("new run: R-R plot and rr.csv cleared\n");
                }
            }
            btn[i] = b;
        }

        /* new beats to rr.csv, and the plot */
        {
            int n;
            pthread_mutex_lock(&lock);
            n = rr_n;
            for (i = written; i < n; i++) {
                copy_t[i] = rr_t[i];
                copy_ms[i] = rr_ms[i];
            }
            pthread_mutex_unlock(&lock);
            for (i = written; i < n && rr_file != NULL; i++) fprintf(rr_file, "%.3f,%.1f\n", copy_t[i], copy_ms[i]);
            written = n;
            if (ui_on && view == 1 && now >= next_rr) {
                ui_rr(&ui, copy_t, copy_ms, n);
                next_rr = now + 2000;
            }
        }

        if (ui_on && view == 0 && now >= next_display) {
            float wmin = 9, wmax = -9;
            pthread_mutex_lock(&lock);
            for (i = 0; i < UI_WAVE; i++) {
                int k = (wave_head + i) % UI_WAVE;
                ud.wave[i] = wave[k];
                ud.beat[i] = wave_beat[k];
                wave_beat[k] = 0;      /* a tick is drawn once, then scrolls away with the strip */
                if (wave[k] < wmin) wmin = wave[k];
                if (wave[k] > wmax) wmax = wave[k];
            }
            pthread_mutex_unlock(&lock);
            ud.bpm = bpm;
            ud.ok = bpm > 0;
            ud.trend = trend_name(tr);
            ud.state = beat_state_name(st);
            ud.threshold = thr;
            ud.vmin = wmin;
            ud.vmax = wmax;
            ud.sent = sent;
            ui_update(&ui, &ud);
            next_display += DISPLAY_MS;
            if (next_display < now) next_display = now + DISPLAY_MS;
        }

        if (now >= next_log) {
            printf("%-9s bpm %6.1f %-7s | signal %.3f..%.3f V threshold %.3f | sent %lu dropped %lu late %lu\n",
                   beat_state_name(st), bpm, trend_name(tr), lo, hi, thr, sent, dropped, late);
            fflush(stdout);
            if (rr_file != NULL) fflush(rr_file);
            pthread_mutex_lock(&lock);
            vmin = 9;
            vmax = -9;
            pthread_mutex_unlock(&lock);
            next_log += LOG_MS;
        }
        sleep_msec(10);
    }

    pthread_join(thread, NULL);
    printf("stopping: sent=%lu dropped=%lu late=%lu\n", sent, dropped, late);
    if (rr_file != NULL) fclose(rr_file);
    if (ui_on) ui_close(&ui);
    buttons_destroy();
    uart_destroy(HB_UART);
    adc_destroy();
    pynq_destroy();
    printf("stopped cleanly\n");
    return 0;
}
