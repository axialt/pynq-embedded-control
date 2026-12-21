/*
 * Motor driver - PYNQ side.
 *
 * Reads the frequency (F) and amplitude (A) regions the decision board sends, one byte
 * 1..5 every 100 ms on each of two UARTs, and turns each into a 1 kHz PWM whose duty cycle
 * sits in the middle of the region's band (drive.c). The 12 V stage on the breadboard
 * (hardware/README.md) switches the cradle's motor inputs with it.
 *
 * Wiring:  IO_A0  <- UART0 RX <- backbone <- decision board UART0 TX (F)
 *          IO_A2  <- UART1 RX <- backbone <- decision board UART1 TX (A)
 *          IO_AR10 -> PWM0 -> 12 V stage, channel F -> Motor F +/-
 *          IO_AR11 -> PWM1 -> 12 V stage, channel A -> Motor A +/-
 *
 * SW0 up at start: test sweep, no decision board needed. Both channels step through
 * regions 1 2 3 4 5 4 3 2 every 3 s, A half a cycle behind F (for the scope, rubric
 * "dynamic PWM generation").
 *
 * Run:   ./main   or   ./main --no-display.   Ctrl+C sets both duties to 0 and stops.
 */
#define _POSIX_C_SOURCE 200809L

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <libpynq.h>
#include "drive.h"
#include "ui.h"

/* ---- Wiring: change here if your pins differ ---- */
static const int RX_PIN[2] = {IO_A0, IO_A2};
static const int RX_FUNC[2] = {SWB_UART0_RX, SWB_UART1_RX};
static const int RX_UART[2] = {UART0, UART1};
static const int PWM_PIN[2] = {IO_AR10, IO_AR11};
static const int PWM_FUNC[2] = {SWB_PWM0, SWB_PWM1};
static const int PWM_CH[2] = {0, 1};

#define LOOP_MS     5
#define DISPLAY_MS  250
#define LOG_MS      1000
#define FONT_DIR_BOARD "/home/student/libpynq-5EWC0-2023-v0.2.6/fonts/"

static volatile sig_atomic_t stop = 0;

static void on_signal(int sig) {
    (void)sig;
    stop = 1;
}

/* A PWM keeps running after the program dies. On a crash, zero both duties (a register
 * write each) before dying. A hang inside libpynq (pynq_error loops forever) cannot be
 * caught: then the 12 V switch is the stop. */
static void on_fatal(int sig) {
    pwm_set_duty_cycle(0, 0);
    pwm_set_duty_cycle(1, 0);
    signal(sig, SIG_DFL);
    raise(sig);
}

static double now_ms(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

/* libpynq ends the program when a font file is missing, so look first */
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

int main(int argc, char **argv) {
    int want_display = 1, ui_on = 0, test, i;
    struct channel ch[2];
    struct ui ui;
    struct ui_data ud;
    double t0, next_display, next_log, duty[2] = {0, 0};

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
    signal(SIGHUP, on_signal);     /* the ssh session that started it closed */
    signal(SIGQUIT, on_signal);

    pynq_init();
    switches_init();
    test = get_switch_state(0);
    for (i = 0; i < 2; i++) {
        pwm_init(PWM_CH[i], DRIVE_PERIOD);          /* duty 0 before the pin is routed */
        switchbox_set_pin(PWM_PIN[i], PWM_FUNC[i]);
        switchbox_set_pin(RX_PIN[i], RX_FUNC[i]);
        uart_init(RX_UART[i]);
        uart_reset_fifos(RX_UART[i]);
        ch_init(&ch[i]);
    }

    signal(SIGSEGV, on_fatal);     /* after pwm_init: the handler writes the PWM registers */
    signal(SIGBUS, on_fatal);
    signal(SIGFPE, on_fatal);
    signal(SIGABRT, on_fatal);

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
    printf("motor driver: F on IO_A0 (UART0 RX), A on IO_A2 (UART1 RX), PWM 1 kHz on IO_AR10 (F) and IO_AR11 (A)%s\n",
           test ? ", TEST SWEEP (SW0 up)" : "");

    t0 = next_display = next_log = now_ms();
    while (!stop) {
        double now = now_ms();
        const char *status;

        for (i = 0; i < 2; i++) {
            while (uart_has_data(RX_UART[i])) ch_byte(&ch[i], uart_recv(RX_UART[i]), now);
            if (test) ch[i].region = sweep_region(now - t0, i * 4);
            duty[i] = region_duty(ch[i].region);
            pwm_set_duty_cycle(PWM_CH[i], duty_ticks(duty[i]));
        }
        if (test) status = "TEST SWEEP";
        else if (ch[0].region == 0 && ch[1].region == 0) status = "NO LINK YET";
        else if (ch_quiet(&ch[0], now) || ch_quiet(&ch[1], now)) status = "LINK LOST, HOLDING";
        else status = "LINK OK";

        if (ui_on && now >= next_display) {
            ud.status = status;
            for (i = 0; i < 2; i++) {
                ud.region[i] = ch[i].region;
                ud.duty[i] = duty[i];
                ud.bytes[i] = ch[i].bytes;
                ud.rejected[i] = ch[i].rejected;
            }
            ui_update(&ui, &ud);
            next_display += DISPLAY_MS;
            if (next_display < now) next_display = now + DISPLAY_MS;
        }
        if (now >= next_log) {
            printf("%-18s F%d %4.1f%%  A%d %4.1f%%  | bytes F %lu A %lu rejected %lu\n", status,
                   ch[0].region, duty[0], ch[1].region, duty[1], ch[0].bytes, ch[1].bytes,
                   ch[0].rejected + ch[1].rejected);
            fflush(stdout);
            next_log += LOG_MS;
        }
        sleep_msec(LOOP_MS);
    }

    /* a PWM keeps running after the program ends: stop it first */
    for (i = 0; i < 2; i++) {
        pwm_set_duty_cycle(PWM_CH[i], 0);
        uart_destroy(RX_UART[i]);
    }
    if (ui_on) ui_close(&ui);
    switches_destroy();
    pynq_destroy();
    printf("stopped, both duties 0\n");
    return 0;
}
