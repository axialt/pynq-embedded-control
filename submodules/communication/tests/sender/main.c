/*
 * Sender board: a test tool for the communication module.
 * It pretends to be the heartbeat board (channel 1) and the crying board (channel 2),
 * so the receiving side can be tested without those circuits.
 *
 *   ./main text   every 100 ms each channel that is on sends "60.00000\n" (like the real boards)
 *   ./main byte   every 100 ms each channel that is on sends one raw byte (0..255)
 *
 * Channel 1 = UART0 TX on IO_AR1.  Channel 2 = UART1 TX on IO_AR3.  Both start off.
 *
 * Commands, one per line, typed or piped in ("./main byte < steps.txt"):
 *   1 60        channel 1 sends 60 (text mode also takes decimals: 2 150.5)
 *   1 x         byte mode: one character, sends its ASCII code
 *   1 off       channel 1 stops sending
 *   1 on        channel 1 sends its last value again
 *   1 once 4    send 4 exactly once at the next tick, then go back to what it was doing
 *   wait 5      do not read commands for 5 s (sending goes on)
 *   q           quit
 *   # ...       a comment, ignored (for command files)
 * Ctrl+C also quits.
 */
#include <errno.h>
#include <math.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <libpynq.h>

#define TICK_MS  100
#define LINE_LEN 120   /* longer lines are cut */

typedef struct {
    const char *pin_name;  /* for the status line */
    int uart;
    int pin;
    int pin_function;
    int on;                /* sending the value every tick */
    int has_value;
    double value;
    int once_pending;      /* one extra value for the next tick */
    double once_value;
    long sent;             /* messages sent */
    long skipped;          /* messages not sent because the UART FIFO was full */
} channel_t;

static channel_t ch[2] = {
    {"AR1", UART0, IO_AR1, SWB_UART0_TX, 0, 0, 0, 0, 0, 0, 0},
    {"AR3", UART1, IO_AR3, SWB_UART1_TX, 0, 0, 0, 0, 0, 0, 0},
};
static int text_mode;
static volatile sig_atomic_t stop_flag;
static struct timespec t_start;

static void on_signal(int sig) { (void)sig; stop_flag = 1; }

static double now_s(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - t_start.tv_sec) + (t.tv_nsec - t_start.tv_nsec) / 1e9;
}

/* ---- sending ---- */

/* Sends one message. Text: "60.00000\n". Byte: the number as one byte.
 * We check uart_has_space first: sending into a full FIFO would block or lose data. */
static void send_value(channel_t *c, double v)
{
    char msg[40];
    int n;
    if (text_mode) {
        n = snprintf(msg, sizeof msg, "%.5f\n", v);
    } else {
        msg[0] = (char)(int)v;
        n = 1;
    }
    for (int i = 0; i < n; i++) {
        if (!uart_has_space(c->uart)) {
            c->skipped++;
            return;
        }
        uart_send(c->uart, (uint8_t)msg[i]);
    }
    c->sent++;
}

/* Called every 100 ms: a "once" value goes first and only once, then the normal value. */
static void tick(void)
{
    for (int i = 0; i < 2; i++) {
        if (ch[i].once_pending) {
            ch[i].once_pending = 0;
            send_value(&ch[i], ch[i].once_value);
        } else if (ch[i].on) {
            send_value(&ch[i], ch[i].value);
        }
    }
}

static void print_status(void)
{
    char part[2][60];
    for (int i = 0; i < 2; i++) {
        if (!ch[i].on) {
            snprintf(part[i], sizeof part[i], "ch%d %s off", i + 1, ch[i].pin_name);
        } else if (text_mode) {
            snprintf(part[i], sizeof part[i], "ch%d %s sends %.5f (on)", i + 1, ch[i].pin_name, ch[i].value);
        } else {
            snprintf(part[i], sizeof part[i], "ch%d %s sends %d (on)", i + 1, ch[i].pin_name, (int)ch[i].value);
        }
    }
    printf("t=%.0fs  %s  %s  | sent 1: %ld 2: %ld", now_s(), part[0], part[1], ch[0].sent, ch[1].sent);
    if (ch[0].skipped || ch[1].skipped)
        printf("  skipped 1: %ld 2: %ld", ch[0].skipped, ch[1].skipped);
    printf("\n");
    fflush(stdout);
}

/* ---- commands ---- */

/* printf with the time stamp in front: "[  12.3] ch1 = 60 (text)" */
static void say(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static void say(const char *fmt, ...)
{
    char buf[160];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    printf("[%6.1f] %s\n", now_s(), buf);
    fflush(stdout);
}

/* Turns the text of a value into a number. Returns 0 if it is not allowed in this mode. */
static int parse_value(const char *s, double *out)
{
    char *end;
    if (!text_mode && s[0] != '\0' && s[1] == '\0' && (s[0] < '0' || s[0] > '9')) {
        *out = (unsigned char)s[0];      /* a single character: its ASCII code */
        return 1;
    }
    double v = strtod(s, &end);
    if (end == s || *end != '\0' || !isfinite(v)) return 0;
    if (!text_mode && (v < 0 || v > 255 || v != floor(v))) return 0;
    *out = v;
    return 1;
}

static void show(char *dst, size_t n, double v)
{
    if (text_mode) snprintf(dst, n, "%g", v);
    else snprintf(dst, n, "%d", (int)v);
}

static void help(void)
{
    printf("commands: '1 60' | '2 150.5' | '1 x' (byte mode) | '1 off' | '1 on' | '1 once 4' | 'wait 5' | 'q'\n");
    fflush(stdout);
}

/* Handles one command line. Returns the number of seconds to wait afterwards (0 = none). */
static double run_command(char *line)
{
    char whole[LINE_LEN];
    snprintf(whole, sizeof whole, "%s", line);       /* strtok cuts line up: keep a copy for messages */
    char *a = strtok(line, " \t\r\n");
    char *b = strtok(NULL, " \t\r\n");
    char *c = strtok(NULL, " \t\r\n");
    char *d = strtok(NULL, " \t\r\n");
    char text[40];
    double v;

    if (!a || a[0] == '#') return 0;                  /* empty line or a comment */
    if (!strcmp(a, "q") && !b) { stop_flag = 1; return 0; }
    if (!strcmp(a, "wait") && b && !c && strtod(b, NULL) > 0) {
        double s = strtod(b, NULL);
        say("wait %g s", s);
        return s;
    }
    if ((!strcmp(a, "1") || !strcmp(a, "2")) && b && !d) {
        channel_t *k = &ch[a[0] - '1'];
        int n = a[0] - '0';
        if (!strcmp(b, "off") && !c) {
            k->on = 0;
            say("ch%d off", n);
            return 0;
        }
        if (!strcmp(b, "on") && !c) {
            if (!k->has_value) { say("ch%d has no value yet: give one first, e.g. '%d 60'", n, n); return 0; }
            k->on = 1;
            show(text, sizeof text, k->value);
            say("ch%d on, value %s", n, text);
            return 0;
        }
        if (!strcmp(b, "once") && c && parse_value(c, &v)) {
            k->once_pending = 1;
            k->once_value = v;
            show(text, sizeof text, v);
            say("ch%d once %s (%s)", n, text, text_mode ? "text" : "byte");
            return 0;
        }
        if (!c && parse_value(b, &v)) {
            k->value = v;
            k->has_value = 1;
            k->on = 1;
            show(text, sizeof text, v);
            say("ch%d = %s (%s)", n, text, text_mode ? "text" : "byte");
            return 0;
        }
    }
    printf("[%6.1f] not understood: '%s'\n", now_s(), whole);
    help();
    return 0;
}

/* ---- main loop ---- */

int main(int argc, char **argv)
{
    if (argc != 2 || (strcmp(argv[1], "text") && strcmp(argv[1], "byte"))) {
        fprintf(stderr, "usage: %s text|byte\n", argv[0]);
        return 1;
    }
    text_mode = !strcmp(argv[1], "text");

    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    clock_gettime(CLOCK_MONOTONIC, &t_start);

    pynq_init();
    for (int i = 0; i < 2; i++) {
        switchbox_set_pin(ch[i].pin, ch[i].pin_function);
        uart_init(ch[i].uart);
        uart_reset_fifos(ch[i].uart);
    }
    printf("sender board, %s mode: ch1 = UART0 TX on AR1, ch2 = UART1 TX on AR3, both off.\n", argv[1]);
    help();

    char inbuf[512];
    size_t inlen = 0;
    int stdin_open = 1;
    double wait_until = 0;
    long ticks = 0;
    double next_tick = 0;

    while (!stop_flag) {
        /* sleep until the next tick, but wake up early if a command arrives.
         * While waiting (or after EOF) we do not read: fd -1 makes poll() a plain sleep. */
        int can_read = stdin_open && now_s() >= wait_until && inlen < sizeof inbuf - 1;
        struct pollfd p = {can_read ? 0 : -1, POLLIN, 0};
        int left_ms = (int)((next_tick - now_s()) * 1000) + 1;
        if (left_ms > 0 && poll(&p, 1, left_ms) > 0) {
            ssize_t n = read(0, inbuf + inlen, sizeof inbuf - 1 - inlen);
            if (n > 0) {
                inlen += (size_t)n;
            } else if (n == 0) {
                stdin_open = 0;
                printf("end of input: still sending the last values, Ctrl+C to stop\n");
                fflush(stdout);
            }
        }

        /* run complete lines, unless we are waiting */
        char *nl;
        while (now_s() >= wait_until && !stop_flag && (nl = memchr(inbuf, '\n', inlen)) != NULL) {
            *nl = '\0';
            char line[LINE_LEN];
            snprintf(line, sizeof line, "%.*s", LINE_LEN - 1, inbuf);
            inlen -= (size_t)(nl + 1 - inbuf);
            memmove(inbuf, nl + 1, inlen);
            double w = run_command(line);
            if (w > 0) wait_until = now_s() + w;
        }
        if (inlen >= sizeof inbuf - 1 && !memchr(inbuf, '\n', inlen)) inlen = 0;   /* junk, drop it */

        if (now_s() >= next_tick) {
            tick();
            ticks++;
            if (ticks % 10 == 0) print_status();
            next_tick += TICK_MS / 1000.0;
            if (next_tick < now_s()) next_tick = now_s();    /* fell behind: do not burst */
        }
    }

    for (int i = 0; i < 2; i++) uart_destroy(ch[i].uart);
    pynq_destroy();
    printf("stopped\n");
    return 0;
}
