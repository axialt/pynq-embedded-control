/*
 * Motor driver, all in one file.
 *
 * The decision board sends the frequency region (F) and the amplitude region (A), one byte
 * 1..5 every 100 ms, on two UARTs. Each region becomes a 1 kHz PWM on the 12 V stage.
 *
 *   IO_A0   <- UART0 RX  (F)        IO_AR10 -> PWM0 (F motor)
 *   IO_A2   <- UART1 RX  (A)        IO_AR11 -> PWM1 (A motor)
 *
 * SW0 up at start = test sweep (regions 1 2 3 4 5 4 3 2, 3 s each), no decision board needed.
 * Stop with Ctrl+C: both duties go back to 0.
 */
#include <libpynq.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

/* index 0 is the F channel, index 1 is the A channel */
int rx_pin[2] = {IO_A0, IO_A2};
int rx_func[2] = {SWB_UART0_RX, SWB_UART1_RX};
int rx_uart[2] = {UART0, UART1};
int pwm_pin[2] = {IO_AR10, IO_AR11};
int pwm_func[2] = {SWB_PWM0, SWB_PWM1};

double duty_table[6] = {0, 5, 20, 40, 60, 80};          /* percent per region, middle of each band */
double freq_table[6] = {0, 0.20, 0.35, 0.50, 0.65, 0.70}; /* Hz the cradle gets for F region 1..5 */
double max_duty = 85;       /* never more: the cradle's red light trips at 90 % */
double quiet_ms = 1000;     /* no valid byte for this long = link lost */

int region[2];              /* 0 until the first command, then 1..5 */
int pending[2], pending_n[2]; /* a new value waiting for its second confirmation */
double last_ms[2];          /* time of the last valid byte */
unsigned long bytes[2], rejected[2];
int stop = 0;

char shown[10][32];         /* text on each screen line, so we only redraw what changed */
int bar_w[2] = {-1, -1};    /* bar width drawn last */
display_t d;
FontxFile fx[2];

void on_ctrl_c(int sig) {
    (void)sig;
    stop = 1;
}

/* handle one received byte on channel i: 1..5 (or the ASCII digits '1'..'5' typed in a terminal)
 * count, and a new region needs two in a row */
void take_byte(int i, int b, double now) {
    bytes[i]++;
    if (b >= '1' && b <= '5') b -= '0';
    if (b < 1 || b > 5) {
        rejected[i]++;
        return;
    }
    last_ms[i] = now;
    if (b == region[i]) {
        pending_n[i] = 0;
        return;
    }
    if (b == pending[i]) pending_n[i]++;
    else {
        pending[i] = b;
        pending_n[i] = 1;
    }
    if (pending_n[i] == 2) {
        region[i] = b;
        pending_n[i] = 0;
    }
}

/* duty in PWM ticks (period 100000 ticks = 1 kHz), held at max_duty */
unsigned int duty_ticks(double pct) {
    if (pct < 0) pct = 0;
    if (pct > max_duty) pct = max_duty;
    return (unsigned int)(pct / 100.0 * 100000 + 0.5);
}

/* test sweep: region 1 2 3 4 5 4 3 2, one step every 3 s; phase 4 starts half a cycle later */
int sweep_region(double ms, int phase) {
    int step = ((int)(ms / 3000.0) + phase) % 8;
    return step < 5 ? step + 1 : 9 - step;
}

/* draw a line of text, padded to width so the old text is erased, only if it changed */
void text(int line, int x, int y, int width, const char *s, int color) {
    char p[32];
    snprintf(p, sizeof p, "%-*.*s", width, width, s);
    if (strcmp(p, shown[line]) == 0) return;
    strcpy(shown[line], p);
    displayDrawString(&d, fx, x, y, (uint8_t *)p, color);
}

int main(void) {
    char s[40];
    int i, c, r, y, w, test, display_on = 0;
    double t0 = -1, next_display = 0, next_log = 0, now, duty[2] = {0, 0};
    struct timespec ts;

    signal(SIGINT, on_ctrl_c);
    signal(SIGTERM, on_ctrl_c);

    pynq_init();
    switches_init();
    test = get_switch_state(0);
    for (i = 0; i < 2; i++) {
        pwm_init(i, 100000);                       /* duty 0 before the pin is connected */
        switchbox_set_pin(pwm_pin[i], pwm_func[i]);
        switchbox_set_pin(rx_pin[i], rx_func[i]);
        uart_init(rx_uart[i]);
        uart_reset_fifos(rx_uart[i]);
        last_ms[i] = -1e9;
    }

    /* libpynq ends the program when a font file is missing, so look first */
    const char *font = "../../fonts/ILGH16XB.FNT";
    if (access(font, R_OK) != 0) font = "/home/student/libpynq-5EWC0-2023-v0.2.6/fonts/ILGH16XB.FNT";
    if (access(font, R_OK) == 0) {
        display_init(&d);
        displayFillScreen(&d, RGB_BLACK);
        InitFontx(fx, font, "");
        displaySetFontDirection(&d, TEXT_DIRECTION0);
        displaySetFontFill(&d, RGB_BLACK);
        display_on = 1;
    } else {
        printf("font file not found: running without display\n");
    }

    while (!stop) {
        const char *status;

        clock_gettime(CLOCK_MONOTONIC, &ts);
        now = ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
        if (t0 < 0) t0 = next_display = next_log = now;

        for (i = 0; i < 2; i++) {
            while (uart_has_data(rx_uart[i])) take_byte(i, uart_recv(rx_uart[i]), now);
            if (test) region[i] = sweep_region(now - t0, i * 4);
            duty[i] = duty_table[region[i]];
            pwm_set_duty_cycle(i, duty_ticks(duty[i]));
        }
        if (test) status = "TEST SWEEP";
        else if (region[0] == 0 && region[1] == 0) status = "NO LINK YET";
        else if (now - last_ms[0] > quiet_ms || now - last_ms[1] > quiet_ms) status = "LINK LOST, HOLDING";
        else status = "LINK OK";

        if (display_on && now >= next_display) {
            text(0, 8, 20, 26, status, strcmp(status, "LINK OK") == 0 ? RGB_GREEN : strcmp(status, "TEST SWEEP") == 0 ? RGB_CYAN : RGB_YELLOW);
            /* one half of the screen per channel c (0 = F, 1 = A), its first line at y = top */
            for (c = 0; c < 2; c++) {
                int top = 28 + 84 * c;
                r = region[c];
                int color = r ? RGB_GREEN : RGB_YELLOW;
                y = top + 62;
                w = (int)(223 * duty[c] / 100.0 + 0.5);

                text(1 + 4 * c, 8, top + 16, 26, c ? "AMPLITUDE (A)" : "FREQUENCY (F)", RGB_WHITE);
                if (r) snprintf(s, sizeof s, "%c%d", c ? 'A' : 'F', r);
                else snprintf(s, sizeof s, "--");
                text(2 + 4 * c, 8, top + 50, 2, s, color);
                if (r == 0) snprintf(s, sizeof s, "no command");
                else if (c == 0) snprintf(s, sizeof s, "%.2f Hz", freq_table[r]);
                else snprintf(s, sizeof s, "%d %%", 20 * r);        /* amplitude: 20 % per region */
                text(3 + 4 * c, 56, top + 34, 10, s, color);
                snprintf(s, sizeof s, "duty %4.1f%%", duty[c]);
                text(4 + 4 * c, 56, top + 50, 11, s, RGB_CYAN);

                /* duty bar (x 8 to 231) with a red tick at 90 %, which is x 208; redrawn only when it changed */
                if (w != bar_w[c]) {
                    bar_w[c] = w;
                    displayDrawFillRect(&d, 8, y, 231, y + 14, RGB_BLACK);
                    displayDrawRect(&d, 8, y, 231, y + 14, RGB_GRAY);
                    if (w > 1) displayDrawFillRect(&d, 9, y + 1, 8 + w - 1, y + 13, RGB_CYAN);
                    displayDrawLine(&d, 208, y - 3, 208, y + 17, RGB_RED);
                }
            }
            snprintf(s, sizeof s, "1kHz rx F%lu A%lu bad %lu", bytes[0] % 100000, bytes[1] % 100000, (rejected[0] + rejected[1]) % 10000);
            text(9, 8, 222, 26, s, RGB_GRAY);
            next_display = now + 250;
        }
        if (now >= next_log) {
            printf("%-18s F%d %4.1f%%  A%d %4.1f%%  | bytes F %lu A %lu rejected %lu\n", status,
                   region[0], duty[0], region[1], duty[1], bytes[0], bytes[1], rejected[0] + rejected[1]);
            fflush(stdout);
            next_log += 1000;
        }
        sleep_msec(5);
    }

    /* a PWM keeps running after the program ends, so stop it first */
    for (i = 0; i < 2; i++) {
        pwm_set_duty_cycle(i, 0);
        uart_destroy(rx_uart[i]);
    }
    if (display_on) display_destroy(&d);
    switches_destroy();
    pynq_destroy();
    printf("stopped, both duties 0\n");
    return 0;
}
