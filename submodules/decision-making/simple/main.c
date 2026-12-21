/* Decision making board, everything in one file.
 * The board reads the heart rate (A0) and the crying (A2) as text from the other boards,
 * searches the 5 x 5 matrix for the cell with the lowest stress and sends the cell (F, A)
 * to the motor board (A1 = F, A3 = A) every 100 ms. With SW0 up it uses a simulated baby. */
#include <libpynq.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* ---------------------------- the state of the search ---------------------------- */

int ts = 30;                 /* longest we wait for a reaction, in steps of 1 s (30 real, 8 demo) */
double gap = 90.0 / 8.0;     /* stress difference between two levels K */

int region_F = 5, region_A = 5;   /* the cell we are in */
int mode;                    /* 0 just moved, 1 judging, 2 going back, 3 recovery, 4 replaying,
                                5 done, 6 error, 7 settling */
int mode_before_error;
int last_result;             /* 0 none, 1 better, 2 same, 3 rise, 4 panic */
int err_code;                /* 0 none, 1 heart rate fault, 2 no next move, 3 too many panics */
int started;
int path_F[9], path_A[9];    /* the cells kept so far (a path is at most 9 cells) */
float path_stress[9];        /* the settled stress in each of them */
int path_len;
int failed[5][5];            /* [A-1][F-1] = 1: this cell did not help */
int try_F, try_A;            /* the cell being tried */
float base;                  /* stress before the move */
float prev_base;             /* baseline before the cell just accepted */
int wait_count, wait_target; /* seconds since the move, seconds we may wait */
int attempt;                 /* 1, or 2 for the second round with longer waiting */
int replay_index;
int settling;
int moves, panics;
float stress;                /* stress now, -1 = no valid reading */
int hr_bad, cry_bad;         /* seconds in a row without a valid heart rate / crying */
float hist[8];               /* last 8 stress readings, one per second (ring) */
int hist_n;                  /* how many readings in total */
int confirm;                 /* seconds in a row the stress was clearly lower */
int steady;                  /* seconds in a row the readings were steady */
int resp_max;                /* slowest reaction (s) seen on a move that worked */

char *mode_names[8] = {"JUST MOVED", "JUDGING", "GOING BACK", "RECOVERY", "REPLAYING",
                       "DONE", "ERROR", "SETTLING"};
char *result_names[5] = {"-", "BETTER", "SAME", "RISE", "PANIC"};
char *error_names[4] = {"-", "HEART RATE FAULT", "NO NEXT MOVE", "TOO MANY PANICS"};

/* ----------------------------------- stress ------------------------------------- */

float stress_from_heartrate(float bpm) {
    if (bpm < 60 || bpm > 240) return -1;   /* not a valid heart rate */
    return bpm / 2.0 - 20.0;
}

float stress_from_crying(float volume) {
    if (volume < 10 || volume > 100) return -1;
    return 10 + 40 * (volume - 10) / 90;    /* 10..100 % crying -> stress 10..50 */
}

/* ------------------------------- the search -------------------------------------
 * Every cell on the path has K one lower than the cell before it, so from a cell only F-1
 * and A-1 can lead down. A trial ends in one of two ways:
 *   stress falls    -> right cell, keep it
 *   nothing happens -> wrong cell, go back and try the other one
 * Before every trial the readings must be steady. If the stress shoots up (panic) we go
 * straight to the second cell of the path and walk the known path again. */

void move_to(int F, int A) {
    if (F != region_F || A != region_A) moves++;
    region_F = F;
    region_A = A;
    wait_count = 0;
    confirm = 0;
    steady = 0;
}

/* wait for steady readings in the cell we are in */
void start_settling(int new_mode) {
    mode = new_mode;
    wait_count = 0;
    wait_target = ts * attempt;
}

/* Panic: the stress went far up and stays there. Only the second cell of the path takes a
 * baby out of it, then the known path is walked again, no trials. */
void start_recovery(void) {
    last_result = 4;
    panics++;
    if (panics > 3) {
        mode = 6;
        err_code = 3;
        return;
    }
    settling = 0;
    if (path_len < 2) {
        start_settling(7);
        return;
    }
    replay_index = 1;
    move_to(path_F[1], path_A[1]);
    start_settling(3);
}

/* start from the beginning: cell F5 A5, nothing learned */
void reset(void) {
    region_F = 5;
    region_A = 5;
    mode_before_error = 0;
    last_result = 0;
    err_code = 0;
    started = 0;
    for (int i = 0; i < 9; i++) {
        path_F[i] = 0;
        path_A[i] = 0;
        path_stress[i] = 0;
    }
    path_F[0] = 5;
    path_A[0] = 5;
    path_len = 1;
    for (int i = 0; i < 5; i++) for (int j = 0; j < 5; j++) failed[i][j] = 0;
    for (int i = 0; i < 8; i++) hist[i] = 0;
    hist_n = 0;
    try_F = 5;
    try_A = 5;
    base = 0;
    prev_base = 0;
    attempt = 1;
    replay_index = 0;
    settling = 0;
    confirm = 0;
    steady = 0;
    resp_max = 0;
    moves = 0;
    panics = 0;
    stress = -1;
    hr_bad = 0;
    cry_bad = 0;
    start_settling(7);
}

/* one second: bpm and cry are the readings of that second (-100 = nothing received) */
void step(float bpm, float cry) {
    float s_hr = stress_from_heartrate(bpm);
    float s_cry = stress_from_crying(cry);

    if (s_hr >= 0) hr_bad = 0;
    else hr_bad++;
    if (s_cry >= 0) cry_bad = 0;
    else cry_bad++;

    /* The stress comes from the heart rate. The crying is too coarse to steer by (above
     * stress 50 it is saturated, from 95 %), so it is only the fallback when the heart rate
     * is missing for a second. */
    if (s_hr >= 0) stress = s_hr;
    else if (s_cry >= 0 && cry < 95) stress = s_cry;
    else stress = -1;

    if (hr_bad >= 3) {
        /* heart rate missing for 3 s: stop until it is back */
        if (mode != 6) {
            mode_before_error = mode;
            mode = 6;
            err_code = 1;
        }
        return;
    }
    if (mode == 6 && err_code == 1) {
        mode = mode_before_error;
        err_code = 0;
    }
    if (mode == 5 || mode == 6) return;
    if (stress < 0) return;

    hist[hist_n % 8] = stress;
    hist_n++;
    wait_count++;

    /* the stress of the last 4 seconds, averaged against noise (the reading k seconds ago is
     * hist[(hist_n - 1 - k + 64) % 8]; the +64 keeps the number above zero) */
    float now = 0;
    for (int i = 0; i < 4; i++) now = now + hist[(hist_n - 1 - i + 64) % 8];
    now = now / 4;

    if (mode == 0 || mode == 1) {
        /* a trial is running: look at what the stress did since the move */
        float change = now - base;   /* negative: better */

        if (change <= -0.65 * gap) confirm++;
        else confirm = 0;
        if (wait_count >= 2) mode = 1;

        if (confirm >= 2) {
            /* the trial cell lowered the stress: keep it on the path */
            last_result = 1;
            if (resp_max < wait_count) resp_max = wait_count;
            if (path_len < 9) {
                path_F[path_len] = try_F;
                path_A[path_len] = try_A;
                path_stress[path_len] = base - gap;
                path_len++;
            }
            prev_base = base;
            attempt = 1;
            settling = 1;
            start_settling(7);
        } else if (change >= 1.5 * gap) {
            failed[try_A - 1][try_F - 1] = 1;
            start_recovery();
        } else if (wait_count >= wait_target) {
            if (change >= 0.65 * gap) last_result = 3;
            else last_result = 2;
            failed[try_A - 1][try_F - 1] = 1;
            /* back to the last good cell, wait there until the readings are steady */
            move_to(path_F[path_len - 1], path_A[path_len - 1]);
            start_settling(2);
        }
    } else if (mode == 3 || mode == 4) {
        /* walking the known path again after a panic: no trials, each cell is left when the
         * stress has come down to what it was there the first time */
        float target = path_stress[replay_index];
        int ready = 0;

        if (wait_count >= 3 && now <= target + 3.0) ready = 1;
        if (wait_count >= wait_target) {
            if (now > target + 1.5 * gap) {
                start_recovery();
                return;
            }
            ready = 1;
        }
        if (ready == 0) return;
        replay_index++;
        if (replay_index >= path_len) {
            start_settling(7);
        } else {
            move_to(path_F[replay_index], path_A[replay_index]);
            start_settling(4);
        }
    } else {
        /* settling or going back: wait for steady readings, 3 s in a row. Steady: the last 4
         * readings are as high as the 4 before them (within 1), and none of the last 6 jumps
         * away (the heartbeat sensor glitches for a few seconds sometimes) */
        float older = 0;
        float low = hist[(hist_n - 1 + 64) % 8];
        float high = low;
        for (int i = 0; i < 4; i++) older = older + hist[(hist_n - 1 - (4 + i) + 64) % 8];
        older = older / 4;
        for (int i = 1; i < 6; i++) {
            if (hist[(hist_n - 1 - i + 64) % 8] < low) low = hist[(hist_n - 1 - i + 64) % 8];
            if (hist[(hist_n - 1 - i + 64) % 8] > high) high = hist[(hist_n - 1 - i + 64) % 8];
        }
        float d = now - older;
        if (d < 0) d = -d;
        if (hist_n >= 8 && d < 1.0 && high - low < 6.0) steady++;
        else steady = 0;

        if (started == 1 && low - base >= 1.5 * gap) {
            start_recovery();
        } else if (steady >= 3 || wait_count >= wait_target) {
            /* the readings are steady in the cell we are in: this is the new baseline */
            int F = path_F[path_len - 1];
            int A = path_A[path_len - 1];
            int pick = 1;   /* 1 = choose the next cell to try */

            base = now;
            if (started == 0) {
                started = 1;
            } else {
                if (settling == 1) {
                    settling = 0;
                    if (prev_base - base < 0.6 * gap && path_len > 1) {
                        /* the fall that made us keep this cell was noise: undo it */
                        failed[A - 1][F - 1] = 1;
                        path_len--;
                        last_result = 2;
                        move_to(path_F[path_len - 1], path_A[path_len - 1]);
                        start_settling(2);
                        pick = 0;
                    } else {
                        path_stress[path_len - 1] = base;
                    }
                }
                if (pick == 1 && F == 1 && A == 1) {
                    mode = 5;
                    pick = 0;
                }
            }

            if (pick == 1) {
                /* pick the next cell to try from the last cell of the path: F-1 first, then A-1 */
                int found = 0;

                if (F > 1 && failed[A - 1][F - 2] == 0) {
                    try_F = F - 1;
                    try_A = A;
                    found = 1;
                } else if (A > 1 && failed[A - 2][F - 1] == 0) {
                    try_F = F;
                    try_A = A - 1;
                    found = 1;
                } else if (attempt == 1) {
                    /* both failed: maybe a reaction was slower than we waited. Once more, longer. */
                    attempt = 2;
                    if (F > 1) failed[A - 1][F - 2] = 0;
                    if (A > 1) failed[A - 2][F - 1] = 0;
                    if (F > 1) {
                        try_F = F - 1;
                        try_A = A;
                        found = 1;
                    } else if (A > 1) {
                        try_F = F;
                        try_A = A - 1;
                        found = 1;
                    }
                }
                if (found == 0) {
                    mode = 6;
                    err_code = 2;
                } else {
                    move_to(try_F, try_A);
                    mode = 0;
                    /* how long a trial may run before "no reaction" is decided: a little
                     * longer than the slowest reaction seen on a move that worked, never more
                     * than Ts (times 2 on the second round) */
                    wait_target = ts * attempt;
                    if (resp_max > 0 && resp_max + resp_max / 2 + 4 < wait_target)
                        wait_target = resp_max + resp_max / 2 + 4;
                }
            }
        }
    }
}

/* ------------------------------ the simulated baby -------------------------------- */

int figure_4[5][5] = {
    { 1, 2, 3, 7, 9 },
    { 5, 4, 4, 6, 9 },
    { 6, 5, 5, 6, 9 },
    { 9, 8, 7, 7, 9 },
    { 9, 9, 8, 8, 9 }
};

int baby_matrix[5][5];   /* K of every cell: [A-1][F-1] */
int baby_level;          /* K nearest to the true stress */
float baby_stress;       /* true stress, 10..100 */
float conv_rate = 0.33;       /* share of the gap to the cell's stress closed per second */
float hr_rate = 0.25;         /* share of the gap the heart rate closes per second */
float bpm_shown;
float noise_bpm = 2;     /* +- uniform noise on the BPM */
float noise_cry = 1;     /* +- uniform noise on the crying */

/* a random matrix with one path from K9 (F5 A5) down to K1 (F1 A1), 9 everywhere else */
void make_random_matrix(int m[5][5]) {
    int f = 5, a = 5, k = 9;

    for (a = 0; a < 5; a++) for (f = 0; f < 5; f++) m[a][f] = 9;
    f = 5;
    a = 5;
    while (k > 1) {
        int go_f;                       /* 1 = next cell has F-1, 0 = A-1 */
        if (f == 1) go_f = 0;
        else if (a == 1) go_f = 1;
        else go_f = rand() % 2;
        /* the cell we skip gets the same K as the one we leave (the "wrong" cell) */
        if (go_f == 1 && a > 1) m[a - 2][f - 1] = k;
        if (go_f == 0 && f > 1) m[a - 1][f - 2] = k;
        if (go_f == 1) f--;
        else a--;
        k--;
        m[a - 1][f - 1] = k;
    }
}

void baby_start(int m[5][5]) {
    for (int a = 0; a < 5; a++) for (int f = 0; f < 5; f++) baby_matrix[a][f] = m[a][f];
    baby_level = 9;
    baby_stress = 10 + (9 - 1) * gap;
    bpm_shown = 2.0 * baby_stress + 40.0;
}

/* One second of rocking in cell F, A. The cell has a suitable stress (its K). Stress above
 * it, but less than 1.5 levels: it comes down over several seconds. Below it: it goes up.
 * 1.5 levels or more above (motion far too soft): panic, it goes to 100 and stays.
 * 1.5 levels or more below (motion far too wild): panic jump, immediately to 100.
 * The heart rate follows the stress with a delay. */
void baby_rock(int F, int A) {
    float opt = 10 + (baby_matrix[A - 1][F - 1] - 1) * gap;
    float diff = (baby_stress - opt) / gap;
    float target = opt;

    if (diff <= -1.5) {
        baby_stress = 100;
        target = 100;
    } else if (diff >= 1.5) {
        target = 100;
    }
    baby_stress = baby_stress + (target - baby_stress) * conv_rate;
    if (baby_stress - target < 0.3 && target - baby_stress < 0.3) baby_stress = target;
    baby_level = (int)((baby_stress - 10) / gap + 0.5) + 1;
    bpm_shown = bpm_shown + (2.0 * baby_stress + 40.0 - bpm_shown) * hr_rate;
}

/* what the sensors would read: the heart rate and the crying, with noise, held to their range */
void baby_measure(float *bpm, float *cry) {
    float c = 100;
    float n_bpm = ((float)rand() / RAND_MAX * 2.0 - 1.0) * noise_bpm;   /* between -noise and +noise */
    float n_cry = ((float)rand() / RAND_MAX * 2.0 - 1.0) * noise_cry;

    if (baby_stress < 50) c = 10 + 90 * (baby_stress - 10) / 40;
    *bpm = bpm_shown + n_bpm;
    *cry = c + n_cry;
    if (*bpm < 60) *bpm = 60;
    if (*bpm > 240) *bpm = 240;
    if (*cry < 10) *cry = 10;
    if (*cry > 100) *cry = 100;
}

/* --------------------------------- UART input ------------------------------------
 * Channel 0 = heart rate (UART0), channel 1 = crying (UART1). The other boards send numbers
 * as text, one per line, e.g. "120.00226\n". Each valid number is kept; once a second the
 * median of them is used. */

char in_text[2][16];        /* the number being received */
int in_len[2];
float in_values[2][64];     /* the valid readings since the last second */
int in_count[2];
float in_last[2];           /* the newest valid reading */
int in_has[2];              /* 1 once a valid reading has come in */
float in_min[2] = {60, 10};
float in_max[2] = {240, 100};

void input_byte(int ch, unsigned char c) {
    if ((c >= '0' && c <= '9') || c == '.' || c == '-') {
        if (in_len[ch] < 15) {
            in_text[ch][in_len[ch]] = c;
            in_len[ch]++;
        } else {
            in_len[ch] = 0;    /* too long to be a number: start again */
        }
        return;
    }
    if (in_len[ch] == 0) return;
    /* a separator: the number is complete */
    in_text[ch][in_len[ch]] = '\0';
    in_len[ch] = 0;
    float v = atof(in_text[ch]);
    /* a sensor at the edge of its range reads a little past it (a baby at rest can measure
     * 59.8 BPM): up to 10 % outside counts as the edge, further is dropped as nonsense */
    float range = in_max[ch] - in_min[ch];
    if (v < in_min[ch] - 0.1f * range || v > in_max[ch] + 0.1f * range) return;
    if (v < in_min[ch]) v = in_min[ch];
    if (v > in_max[ch]) v = in_max[ch];
    if (in_count[ch] < 64) {
        in_values[ch][in_count[ch]] = v;
        in_count[ch]++;
    }
    in_last[ch] = v;
    in_has[ch] = 1;
}

/* The median of the second's readings, not the mean: a byte garbled on the line can still
 * parse as a number in range, and one such value moved the mean far enough to look like a
 * panic. Returns -100 when nothing came in. */
float input_average(int ch) {
    float result = -100;
    int n = in_count[ch];

    /* sort the readings, smallest first (insertion sort) */
    for (int i = 1; i < n; i++) {
        float x = in_values[ch][i];
        int j = i;
        while (j > 0 && in_values[ch][j - 1] > x) {
            in_values[ch][j] = in_values[ch][j - 1];
            j--;
        }
        in_values[ch][j] = x;
    }
    if (n % 2 == 1) result = in_values[ch][n / 2];
    if (n > 0 && n % 2 == 0) result = (in_values[ch][n / 2 - 1] + in_values[ch][n / 2]) / 2.0f;
    in_count[ch] = 0;
    return result;
}

/* The UART hardware keeps only 16 received bytes. The crying board sends about 20 bytes every
 * 100 ms, and the main loop sleeps 100 ms and then draws the LCD, so emptying the UARTs once
 * per loop would lose bytes. This thread empties both every 1 ms instead. The lock makes sure
 * the main loop never reads the inputs while the thread is adding a byte to them. */
pthread_mutex_t input_lock = PTHREAD_MUTEX_INITIALIZER;
volatile int keep_reading = 1;   /* volatile: set by main, read by the thread */

void *reader(void *arg) {
    (void)arg;
    while (keep_reading == 1) {
        pthread_mutex_lock(&input_lock);
        while (uart_has_data(UART0)) input_byte(0, uart_recv(UART0));
        while (uart_has_data(UART1)) input_byte(1, uart_recv(UART1));
        pthread_mutex_unlock(&input_lock);
        sleep_msec(1);
    }
    return NULL;
}

/* ---------------------------------- the LCD --------------------------------------- */

display_t display;
FontxFile font[2];
char shown[14][64];   /* what each line of the screen shows now */

int show_have_bpm, show_have_cry;   /* is there a reading to show? */
float show_bpm, show_cry;
long seconds;                       /* running time */

/* write one line (16 pixels high), only when its text changed */
void draw_line(int line, char *text, uint16_t color) {
    if (strcmp(shown[line], text) == 0) return;
    strcpy(shown[line], text);
    displayDrawFillRect(&display, 0, line * 16, 239, line * 16 + 15, RGB_BLACK);
    displayDrawString(&display, font, 2, line * 16 + 15, (uint8_t *)shown[line], color);
}

/* ----------------------------------- main ----------------------------------------- */

int main(int argc, char **argv) {
    pthread_t reader_thread;
    char font_file[256] = "../../fonts/ILGH16XB.FNT";   /* when started from the libpynq examples */
    int demo, printed_done = 0;
    int level = 0;   /* K nearest to the stress now, 0 = no reading */
    char buf[64];
    time_t start, next_step;

    pynq_init();
    switches_init();
    buttons_init();
    demo = get_switch_state(SWITCH0);   /* SW0 up: simulated baby instead of the UART inputs */
    /* "./main normal" or "./main demo" overrides SW0 (a switch left up, or no hands on the board) */
    if (argc > 1 && strcmp(argv[1], "normal") == 0) demo = 0;
    if (argc > 1 && strcmp(argv[1], "demo") == 0) demo = 1;

    if (access(font_file, R_OK) != 0)   /* started at boot: the board's own path */
        strcpy(font_file, "/home/student/libpynq-5EWC0-2023-v0.2.6/fonts/ILGH16XB.FNT");
    display_init(&display);
    displayFillScreen(&display, RGB_BLACK);
    InitFontx(font, font_file, "");

    if (demo == 1) {
        ts = 8;   /* the demo baby reacts 2 to 3 x faster, so Ts is shorter */
        srand(time(NULL));
        conv_rate = 0.7;
        hr_rate = 0.7;
        if (get_switch_state(SWITCH1) == 1) {   /* SW1 up: random matrix, else Figure 4 */
            make_random_matrix(baby_matrix);
            baby_start(baby_matrix);
            printf("Decision Making: DEMO mode, random matrix, Ts = %d s\n", ts);
        } else {
            baby_start(figure_4);
            printf("Decision Making: DEMO mode, Figure 4 matrix, Ts = %d s\n", ts);
        }
    } else {
        ts = 30;
        printf("Decision Making: NORMAL mode (UART inputs), Ts = %d s\n", ts);
        switchbox_set_pin(IO_A0, SWB_UART0_RX);   /* heart rate in */
        switchbox_set_pin(IO_AR1, SWB_UART0_TX);  /* F out to the motor board (A-pins are input only through the shield) */
        switchbox_set_pin(IO_A2, SWB_UART1_RX);   /* crying in */
        switchbox_set_pin(IO_AR3, SWB_UART1_TX);  /* A out to the motor board */
        uart_init(UART0);
        uart_init(UART1);
        uart_reset_fifos(UART0);
        uart_reset_fifos(UART1);
        pthread_create(&reader_thread, NULL, reader, NULL);
    }

    reset();
    printf("Press BTN3 to stop.\n");
    fflush(stdout);

    start = time(NULL);
    next_step = start + 1;

    while (get_button_state(BUTTON3) == 0) {
        float bpm, cry;

        if (demo == 0) {
            /* copy what the reader thread collected, under the lock */
            pthread_mutex_lock(&input_lock);
            show_have_bpm = in_has[0];
            show_bpm = in_last[0];
            show_have_cry = in_has[1];
            show_cry = in_last[1];
            pthread_mutex_unlock(&input_lock);
        }

        if (time(NULL) >= next_step) {   /* once a second */
            next_step = next_step + 1;
            if (demo == 1) {
                baby_rock(region_F, region_A);
                baby_measure(&bpm, &cry);
                show_bpm = bpm;
                show_cry = cry;
                show_have_bpm = 1;
                show_have_cry = 1;
            } else {
                pthread_mutex_lock(&input_lock);
                bpm = input_average(0);
                cry = input_average(1);
                pthread_mutex_unlock(&input_lock);
            }
            if (mode != 5) seconds = time(NULL) - start;
            step(bpm, cry);
            level = 0;
            if (stress >= 0) level = (int)((stress - 10) / gap + 0.5) + 1;

            if (printed_done == 0) {   /* the once-a-second line on the terminal */
                printf("[%02ld:%02ld]  F%d A%d", seconds / 60, seconds % 60, region_F, region_A);
                if (level > 0) printf("  K%d  stress %5.1f %%", level, stress);
                else printf("  K-  stress   ---  ");
                if (show_have_bpm == 1) printf("  heart %3.0f BPM", show_bpm);
                else printf("  heart  ---    ");
                if (show_have_cry == 1) printf("  crying %3.0f %%", show_cry);
                else printf("  crying ---  ");
                printf("  %-10s  last %-6s  moves %2d  panics %d",
                       mode_names[mode], result_names[last_result], moves, panics);
                if (mode == 6) printf("  ERROR: %s", error_names[err_code]);
                else if (cry_bad >= 3) printf("  WARNING: crying fault");
                printf("\n");
                fflush(stdout);
            }
            if (mode == 5 && printed_done == 0) {
                printf("DONE: K1 reached at F1 A1 after %d moves and %d panics, time %02ld:%02ld\n",
                       moves, panics, seconds / 60, seconds % 60);
                fflush(stdout);
                printed_done = 1;
            }
        }

        if (demo == 0) {   /* tell the motor board the cell, F on UART0 and A on UART1 */
            if (uart_has_space(UART0)) uart_send(UART0, (uint8_t)region_F);
            if (uart_has_space(UART1)) uart_send(UART1, (uint8_t)region_A);
        }

        /* the LCD */
        uint16_t color = RGB_YELLOW;

        if (demo == 1) draw_line(0, "DECISION MAKING  DEMO", RGB_WHITE);
        else draw_line(0, "DECISION MAKING", RGB_WHITE);

        if (mode == 5) color = RGB_GREEN;
        if (mode == 6) color = RGB_RED;
        sprintf(buf, "STATUS  %s", mode_names[mode]);
        draw_line(2, buf, color);
        sprintf(buf, "LAST    %s", result_names[last_result]);
        draw_line(3, buf, RGB_WHITE);

        if (level > 0) sprintf(buf, "CELL    F%d A%d   K%d", region_F, region_A, level);
        else sprintf(buf, "CELL    F%d A%d   K-", region_F, region_A);
        draw_line(5, buf, RGB_WHITE);
        if (stress >= 0) sprintf(buf, "STRESS  %.1f %%", stress);
        else sprintf(buf, "STRESS  no reading");
        draw_line(6, buf, RGB_WHITE);

        if (show_have_bpm == 1) sprintf(buf, "HEART   %.0f BPM", show_bpm);
        else sprintf(buf, "HEART   no reading");
        draw_line(7, buf, RGB_WHITE);

        /* the BPM range that belongs to this level K (half a level either side of it) */
        buf[0] = '\0';
        if (level > 0) {
            float centre = 10 + (level - 1) * gap;
            int low = (int)(2.0 * (centre - gap / 2.0) + 40.0 + 0.5);
            int high = (int)(2.0 * (centre + gap / 2.0) + 40.0 + 0.5);
            if (low < 60) low = 60;
            if (high > 240) high = 240;
            sprintf(buf, "  K%d range %d-%d BPM", level, low, high);
        }
        draw_line(8, buf, RGB_WHITE);

        if (show_have_cry == 1 && show_cry >= 95) sprintf(buf, "CRYING  %.0f %%  saturated", show_cry);
        else if (show_have_cry == 1) sprintf(buf, "CRYING  %.0f %%", show_cry);
        else sprintf(buf, "CRYING  no reading");
        draw_line(9, buf, RGB_WHITE);

        sprintf(buf, "MOVES %d  PANICS %d", moves, panics);
        draw_line(11, buf, RGB_WHITE);
        sprintf(buf, "TIME    %02ld:%02ld", seconds / 60, seconds % 60);
        draw_line(12, buf, RGB_WHITE);

        buf[0] = '\0';
        if (mode == 6) sprintf(buf, "ERROR %s", error_names[err_code]);
        else if (cry_bad >= 3) sprintf(buf, "WARNING crying fault");
        draw_line(13, buf, RGB_RED);

        sleep_msec(100);
    }

    printf("Stopped.\n");
    displayFillScreen(&display, RGB_BLACK);
    display_destroy(&display);
    if (demo == 0) {
        keep_reading = 0;
        pthread_join(reader_thread, NULL);
        uart_destroy(UART0);
        uart_destroy(UART1);
    }
    pynq_destroy();
    return 0;
}
