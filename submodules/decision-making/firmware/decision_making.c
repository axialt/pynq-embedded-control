#include <libpynq.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "decide.h"

#define PIN_HR_RX    IO_A0     /* UART0 in:  heart rate from Heartbeat      */
#define PIN_F_TX     IO_AR1    /* UART0 out: frequency region to Motor (A-pins are input only through the shield) */
#define PIN_CRY_RX   IO_A2     /* UART1 in:  crying volume from Crying      */
#define PIN_A_TX     IO_AR3    /* UART1 out: amplitude region to Motor      */

#define TS_REAL      30
#define TS_DEMO      8     /* demo baby reacts about 2 to 3 x faster than the simulated course baby, so Ts is shorter */
#define DEMO_RATE    0.7   /* demo baby: share of the gap closed per second (decide.h: CONV_RATE, HR_RATE) */

#define FONT_NAME    "ILGH16XB.FNT"
#define FONT_DIR_BOARD "/home/student/libpynq-5EWC0-2023-v0.2.6/fonts/"

/* ================================ INPUTS =================================== */

/* The UART hardware keeps only 16 received bytes. The crying board sends about 20 bytes every
 * 100 ms, and the main loop sleeps 100 ms and then draws the LCD, so emptying the UARTs once per
 * loop would lose bytes. This thread empties both every 1 ms instead. The lock makes sure the
 * main loop never reads hr or cry while the thread is adding a byte to them. */

struct input hr;
struct input cry;
pthread_mutex_t input_lock = PTHREAD_MUTEX_INITIALIZER;
volatile int keep_reading = 1;   /* volatile: set by main, read by the thread */

void *reader(void *unused) {
    (void)unused;
    while (keep_reading == 1) {
        pthread_mutex_lock(&input_lock);
        while (uart_has_data(UART0)) {
            input_byte(&hr, uart_recv(UART0));
        }
        while (uart_has_data(UART1)) {
            input_byte(&cry, uart_recv(UART1));
        }
        pthread_mutex_unlock(&input_lock);
        sleep_msec(1);
    }
    return NULL;
}

/* ================================ DISPLAY ================================== */

display_t display;
FontxFile font[2];
char shown[14][64];

void draw_line(int line, char *text, uint16_t color) {
    if (strcmp(shown[line], text) == 0) {
        return;
    }
    strcpy(shown[line], text);
    displayDrawFillRect(&display, 0, line * 16, 239, line * 16 + 15, RGB_BLACK);
    displayDrawString(&display, font, 2, line * 16 + 15, (uint8_t *)shown[line], color);
}

void draw_screen(struct decision_state *s, int demo, long seconds,
                 int have_bpm, float bpm, int have_cry, float cry) {
    char buf[64];
    int level = stress_to_level(s->stress);
    int low;
    int high;
    uint16_t color = RGB_YELLOW;

    if (demo == 1) {
        draw_line(0, "DECISION MAKING  DEMO", RGB_WHITE);
    } else {
        draw_line(0, "DECISION MAKING", RGB_WHITE);
    }

    if (s->mode == MODE_DONE) {
        color = RGB_GREEN;
    } else if (s->mode == MODE_ERROR) {
        color = RGB_RED;
    }
    sprintf(buf, "STATUS  %s", mode_name(s->mode));
    draw_line(2, buf, color);
    sprintf(buf, "LAST    %s", result_name(s->last_result));
    draw_line(3, buf, RGB_WHITE);

    if (level > 0) {
        sprintf(buf, "CELL    F%d A%d   K%d", s->region_F, s->region_A, level);
    } else {
        sprintf(buf, "CELL    F%d A%d   K-", s->region_F, s->region_A);
    }
    draw_line(5, buf, RGB_WHITE);
    if (s->stress >= 0.0) {
        sprintf(buf, "STRESS  %.1f %%", s->stress);
    } else {
        sprintf(buf, "STRESS  no reading");
    }
    draw_line(6, buf, RGB_WHITE);

    if (have_bpm == 1) {
        sprintf(buf, "HEART   %.0f BPM", bpm);
    } else {
        sprintf(buf, "HEART   no reading");
    }
    draw_line(7, buf, RGB_WHITE);
    buf[0] = '\0';
    if (level > 0) {
        low = (int)(2.0 * (level_to_stress(level) - T_BETTER) + 40.0 + 0.5);
        high = (int)(2.0 * (level_to_stress(level) + T_BETTER) + 40.0 + 0.5);
        if (low < 60) {
            low = 60;
        }
        if (high > 240) {
            high = 240;
        }
        sprintf(buf, "  K%d range %d-%d BPM", level, low, high);
    }
    draw_line(8, buf, RGB_WHITE);

    if (have_cry == 1 && crying_is_saturated(cry) == 1) {
        sprintf(buf, "CRYING  %.0f %%  saturated", cry);
    } else if (have_cry == 1) {
        sprintf(buf, "CRYING  %.0f %%", cry);
    } else {
        sprintf(buf, "CRYING  no reading");
    }
    draw_line(9, buf, RGB_WHITE);

    sprintf(buf, "MOVES %d  PANICS %d", s->moves, s->panics);
    draw_line(11, buf, RGB_WHITE);
    sprintf(buf, "TIME    %02ld:%02ld", seconds / 60, seconds % 60);
    draw_line(12, buf, RGB_WHITE);

    buf[0] = '\0';
    if (s->mode == MODE_ERROR) {
        sprintf(buf, "ERROR %s", error_name(s->error));
    } else if (s->cry_invalid_count >= MAX_INVALID) {
        sprintf(buf, "WARNING crying fault");
    }
    draw_line(13, buf, RGB_RED);
}

/* =============================== TERMINAL ================================== */

void print_status(struct decision_state *s, long seconds,
                  int have_bpm, float bpm, int have_cry, float cry) {
    int level = stress_to_level(s->stress);

    printf("[%02ld:%02ld]  F%d A%d", seconds / 60, seconds % 60, s->region_F, s->region_A);
    if (level > 0) {
        printf("  K%d  stress %5.1f %%", level, s->stress);
    } else {
        printf("  K-  stress   ---  ");
    }
    if (have_bpm == 1) {
        printf("  heart %3.0f BPM", bpm);
    } else {
        printf("  heart  ---    ");
    }
    if (have_cry == 1) {
        printf("  crying %3.0f %%", cry);
    } else {
        printf("  crying ---  ");
    }
    printf("  %-10s  last %-6s  moves %2d  panics %d",
           mode_name(s->mode), result_name(s->last_result), s->moves, s->panics);
    if (s->mode == MODE_ERROR) {
        printf("  ERROR: %s", error_name(s->error));
    } else if (s->cry_invalid_count >= MAX_INVALID) {
        printf("  WARNING: crying fault");
    }
    printf("\n");
    fflush(stdout);
}


/* ================================== MAIN =================================== */

/* the font file, or NULL: libpynq exits the program when the file is missing, so look first.
 * Same search as the heartbeat: RYB_FONT_DIR, ../../fonts/ (started from the libpynq examples),
 * then the board's absolute path (started at boot). */
static const char *find_font(void) {
    static char path[256];
    const char *dirs[] = {"../../fonts/", FONT_DIR_BOARD, NULL};
    const char *env = getenv("RYB_FONT_DIR");
    int i;

    if (env != NULL) {
        snprintf(path, sizeof path, "%s/%s", env, FONT_NAME);
        if (access(path, R_OK) == 0) {
            return path;
        }
    }
    for (i = 0; dirs[i] != NULL; i++) {
        snprintf(path, sizeof path, "%s%s", dirs[i], FONT_NAME);
        if (access(path, R_OK) == 0) {
            return path;
        }
    }
    return NULL;
}

int main(int argc, char **argv) {
    struct decision_state state;
    pthread_t reader_thread;
    int have_bpm = 0;
    int have_cry = 0;
    float last_bpm = 0.0;
    float last_cry = 0.0;
    struct baby baby;
    int demo;
    int i;
    time_t start;
    time_t next_step;
    long seconds = 0;
    float bpm;
    float c;
    float demo_bpm = 0.0;
    float demo_cry = 0.0;
    int demo_have = 0;
    int printed_done = 0;
    int use_display = 0;
    const char *font_file;

    pynq_init();
    switches_init();
    buttons_init();
    demo = get_switch_state(SWITCH0);
    /* "./main normal" or "./main demo" overrides SW0 (a switch left up, or no hands on the board) */
    if (argc > 1 && strcmp(argv[1], "normal") == 0) demo = 0;
    if (argc > 1 && strcmp(argv[1], "demo") == 0) demo = 1;

    font_file = find_font();
    if (font_file != NULL) {
        display_init(&display);
        displayFillScreen(&display, RGB_BLACK);
        InitFontx(font, font_file, "");
        use_display = 1;
    } else {
        printf("font file not found: running without display\n");
    }
    for (i = 0; i < 14; i++) {
        shown[i][0] = '\0';
    }

    if (demo == 1) {
        ts_steps = TS_DEMO;
        srand(time(NULL));
        if (get_switch_state(SWITCH1) == 1) {
            make_random_matrix(baby.matrix);
            baby_start(&baby, baby.matrix);
            baby.conv_rate = DEMO_RATE;
            baby.hr_rate = DEMO_RATE;
            printf("Decision Making: DEMO mode, random matrix, Ts = %d s\n", ts_steps);
        } else {
            baby_start(&baby, figure_4);
            baby.conv_rate = DEMO_RATE;
            baby.hr_rate = DEMO_RATE;
            printf("Decision Making: DEMO mode, Figure 4 matrix, Ts = %d s\n", ts_steps);
        }
    } else {
        ts_steps = TS_REAL;
        printf("Decision Making: NORMAL mode (UART inputs), Ts = %d s\n", ts_steps);
        switchbox_set_pin(PIN_HR_RX, SWB_UART0_RX);
        switchbox_set_pin(PIN_F_TX, SWB_UART0_TX);
        switchbox_set_pin(PIN_CRY_RX, SWB_UART1_RX);
        switchbox_set_pin(PIN_A_TX, SWB_UART1_TX);
        uart_init(UART0);
        uart_init(UART1);
        uart_reset_fifos(UART0);
        uart_reset_fifos(UART1);
    }

    dm_init(&state);
    input_init(&hr, BPM_MIN, BPM_MAX);
    input_init(&cry, CRY_MIN, CRY_MAX);
    if (demo == 0) {
        if (pthread_create(&reader_thread, NULL, reader, NULL) != 0) {
            printf("cannot start the UART reader thread\n");
            return 1;
        }
    }

    printf("Press BTN3 to stop.\n");
    fflush(stdout);

    start = time(NULL);
    next_step = start + 1;

    while (get_button_state(BUTTON3) == 0) {
        if (demo == 0) {
            /* copy what the reader thread collected, under the lock */
            pthread_mutex_lock(&input_lock);
            have_bpm = hr.has_valid;
            last_bpm = hr.last_valid;
            have_cry = cry.has_valid;
            last_cry = cry.last_valid;
            pthread_mutex_unlock(&input_lock);
        }

        if (time(NULL) >= next_step) {
            next_step = next_step + 1;
            if (demo == 1) {
                baby_rock(&baby, state.region_F, state.region_A);
                baby_measure(&baby, &bpm, &c);
                demo_bpm = bpm;
                demo_cry = c;
                demo_have = 1;
            } else {
                pthread_mutex_lock(&input_lock);
                bpm = input_average(&hr);
                c = input_average(&cry);
                pthread_mutex_unlock(&input_lock);
            }
            if (state.mode != MODE_DONE) {
                seconds = time(NULL) - start;
            }
            dm_step(&state, bpm, c);

            if (printed_done == 0) {
                if (demo == 1) {
                    print_status(&state, seconds, demo_have, demo_bpm, demo_have, demo_cry);
                } else {
                    print_status(&state, seconds, have_bpm, last_bpm, have_cry, last_cry);
                }
            }
            if (state.mode == MODE_DONE && printed_done == 0) {
                printf("DONE: K1 reached at F1 A1 after %d moves and %d panics, time %02ld:%02ld\n",
                       state.moves, state.panics, seconds / 60, seconds % 60);
                fflush(stdout);
                printed_done = 1;
            }
        }

        if (demo == 0) {
            if (uart_has_space(UART0)) {
                uart_send(UART0, (uint8_t)state.region_F);
            }
            if (uart_has_space(UART1)) {
                uart_send(UART1, (uint8_t)state.region_A);
            }
        }

        if (use_display == 1) {
            if (demo == 1) {
                draw_screen(&state, demo, seconds, demo_have, demo_bpm, demo_have, demo_cry);
            } else {
                draw_screen(&state, demo, seconds, have_bpm, last_bpm, have_cry, last_cry);
            }
        }

        sleep_msec(100);
    }

    printf("Stopped.\n");
    if (use_display == 1) {
        displayFillScreen(&display, RGB_BLACK);
        display_destroy(&display);
    }
    if (demo == 0) {
        keep_reading = 0;
        pthread_join(reader_thread, NULL);
        uart_destroy(UART0);
        uart_destroy(UART1);
    }
    pynq_destroy();
    return 0;
}
