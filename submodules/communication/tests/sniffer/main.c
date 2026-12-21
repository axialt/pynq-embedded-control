/*
 * Bus sniffer: which backbone lines carry data? A test tool, drives nothing.
 *
 *   ./main            every A and AR pin as an input; once a second, per pin: edges counted,
 *                     share of time high. A UART line idles high and has edges when it sends.
 *   ./main adc        the voltage on A0..A5 once a second (a sending UART line idles near 2.4 to 3.3 V)
 *   ./main drive A1 A3 pins as outputs, held high (3.3 V) until Ctrl+C: a known level to look for
 *                     on the receiving board or the backbone (this mode does drive pins)
 *   ./main uart A0    UART0 RX on that pin (A0..A5, AR0..AR13), prints every byte received:
 *                     printable text as is, other bytes as <hex>. 9600 baud 8N1.
 * Stop with Ctrl+C.
 */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <libpynq.h>

static volatile sig_atomic_t stop_flag;
static void on_signal(int sig) { (void)sig; stop_flag = 1; }

static double now_s(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec + t.tv_nsec / 1e9;
}

/* pin number from a name such as A0 or AR13; -1 if unknown */
static int pin_from_name(const char *s)
{
    if (s[0] == 'A' && s[1] == 'R') return atoi(s + 2) <= 13 ? IO_AR0 + atoi(s + 2) : -1;
    if (s[0] == 'A') return atoi(s + 1) <= 5 ? IO_A0 + atoi(s + 1) : -1;
    return -1;
}

static void pin_name(int pin, char *buf)
{
    if (pin >= IO_A0) sprintf(buf, "A%d", pin - IO_A0);
    else sprintf(buf, "AR%d", pin - IO_AR0);
}

static void watch_all(void)
{
    enum { N = 20 };                       /* IO_AR0..IO_AR13 = 0..13, IO_A0..IO_A5 = 14..19 */
    long edges[N], high[N], samples = 0;
    int last[N];
    double next = now_s() + 1;
    for (int p = 0; p < N; p++) {
        switchbox_set_pin(p, SWB_GPIO);
        gpio_set_direction(p, GPIO_DIR_INPUT);
        last[p] = gpio_get_level(p) == GPIO_LEVEL_HIGH;
        edges[p] = high[p] = 0;
    }
    printf("edges per second and %% of time high, per pin (UART sending: high most of the time, edges > 0)\n");
    while (!stop_flag) {
        for (int p = 0; p < N; p++) {
            int v = gpio_get_level(p) == GPIO_LEVEL_HIGH;
            if (v != last[p]) edges[p]++;
            last[p] = v;
            high[p] += v;
        }
        samples++;
        if (now_s() >= next) {
            char name[8];
            printf("[%ld samples/s]", samples);
            for (int p = 0; p < N; p++) {
                pin_name(p, name);
                printf(" %s:%ld/%ld%%", name, edges[p], 100 * high[p] / samples);
                edges[p] = high[p] = 0;
            }
            printf("\n");
            fflush(stdout);
            samples = 0;
            next += 1;
        }
    }
}

static void read_uart(int pin)
{
    long count = 0;
    double next = now_s() + 1;
    switchbox_set_pin(pin, SWB_UART0_RX);
    uart_init(UART0);
    uart_reset_fifos(UART0);
    while (!stop_flag) {
        while (uart_has_data(UART0)) {
            uint8_t b = uart_recv(UART0);
            count++;
            if (b == '\n') printf("\\n\n");
            else if (b >= 32 && b < 127) putchar(b);
            else printf("<%02x>", b);
        }
        if (now_s() >= next) {
            printf("  [%ld bytes so far]\n", count);
            next += 1;
        }
        fflush(stdout);
        sleep_msec(1);
    }
    uart_destroy(UART0);
}

static void read_adc(void)
{
    adc_init();
    while (!stop_flag) {
        const adc_channel_t ch[6] = {ADC0, ADC1, ADC2, ADC3, ADC4, ADC5};   /* not consecutive numbers */
        for (int i = 0; i < 6; i++) printf("A%d %.2f V  ", i, adc_read_channel(ch[i]));
        printf("\n");
        fflush(stdout);
        sleep_msec(1000);
    }
    adc_destroy();
}

static void drive_high(int n, char **names)
{
    for (int i = 0; i < n; i++) {
        int p = pin_from_name(names[i]);
        if (p < 0) { printf("unknown pin %s\n", names[i]); continue; }
        switchbox_set_pin(p, SWB_GPIO);
        gpio_set_direction(p, GPIO_DIR_OUTPUT);
        gpio_set_level(p, GPIO_LEVEL_HIGH);
        printf("%s high\n", names[i]);
    }
    fflush(stdout);
    adc_init();                            /* the pins' own voltage, measured in this program */
    while (!stop_flag) {
        const adc_channel_t ch[6] = {ADC0, ADC1, ADC2, ADC3, ADC4, ADC5};
        for (int i = 0; i < 6; i++) printf("A%d %.2f V  ", i, adc_read_channel(ch[i]));
        printf("\n");
        fflush(stdout);
        sleep_msec(1000);
    }
    adc_destroy();
    for (int i = 0; i < n; i++) {
        int p = pin_from_name(names[i]);
        if (p >= 0) gpio_set_direction(p, GPIO_DIR_INPUT);
    }
}

int main(int argc, char **argv)
{
    int pin = -1;
    if (argc == 3 && !strcmp(argv[1], "uart")) pin = pin_from_name(argv[2]);
    if (argc == 2 && !strcmp(argv[1], "adc")) pin = -2;
    if (argc >= 3 && !strcmp(argv[1], "drive")) pin = -3;
    if (argc != 1 && pin == -1) {
        fprintf(stderr, "usage: %s            (edges on every A and AR pin)\n       %s uart A0    (bytes on one pin)\n", argv[0], argv[0]);
        return 1;
    }
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    pynq_init();
    if (pin == -3) drive_high(argc - 2, argv + 2);
    else if (pin == -2) read_adc();
    else if (pin < 0) watch_all();
    else read_uart(pin);
    pynq_destroy();
    printf("stopped\n");
    return 0;
}
