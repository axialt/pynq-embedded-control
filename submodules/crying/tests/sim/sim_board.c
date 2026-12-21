/*
 * Simulated board for the PC tests: a scripted baby + microphone circuit on
 * the ADC pin, a UART that logs every byte with its time, an optional UART
 * input fed from a log file, and a display that ends the program when
 * something is drawn out of bounds, like the real library does.
 *
 *   SIM_SCENARIO  baby (default) | spike | saturated
 *   SIM_SPIKE_AT  start time of the 100 ms spike in seconds (default 5.0)
 *   SIM_UART_OUT  file for transmitted bytes   (default /tmp/ryb_uart_out.txt)
 *   SIM_UART_IN   file with "time byte" lines to feed to uart_recv()
 *   SIM_UI_LOG    file for display drawing     (default /tmp/ryb_ui.txt)
 */
#define _POSIX_C_SOURCE 200809L
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include "libpynq.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static double t0 = -1.0;
static FILE *uart_out = NULL, *ui_log = NULL;
static double *rx_t = NULL;
static unsigned char *rx_b = NULL;
static size_t rx_n = 0, rx_i = 0;
static int font_ok = 0;

static double now_s(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}
static double elapsed(void) { return now_s() - t0; }

void pynq_init(void) {
  const char *o = getenv("SIM_UART_OUT");
  const char *u = getenv("SIM_UI_LOG");
  const char *in = getenv("SIM_UART_IN");
  t0 = now_s();
  uart_out = fopen(o ? o : "/tmp/ryb_uart_out.txt", "w");
  ui_log = fopen(u ? u : "/tmp/ryb_ui.txt", "w");
  if (in != NULL) {
    FILE *f = fopen(in, "r");
    double t;
    unsigned b;
    size_t cap = 4096;
    rx_t = malloc(cap * sizeof *rx_t);
    rx_b = malloc(cap);
    while (f != NULL && fscanf(f, "%lf %u", &t, &b) == 2 && rx_n < cap) {
      rx_t[rx_n] = t;
      rx_b[rx_n++] = (unsigned char)b;
    }
    if (f != NULL) fclose(f);
  }
}
void pynq_destroy(void) {
  if (uart_out) fclose(uart_out);
  if (ui_log) fclose(ui_log);
  free(rx_t);
  free(rx_b);
}
void adc_init(void) {}
void adc_destroy(void) {}
void switchbox_set_pin(const io_t p, const io_configuration_t t) { (void)p; (void)t; }
void uart_init(const int u) { (void)u; }
void uart_destroy(const int u) { (void)u; }
void uart_reset_fifos(const int u) { (void)u; }
bool uart_has_space(const int u) { (void)u; return true; }
void uart_send(const int u, const uint8_t d) {
  (void)u;
  fprintf(uart_out, "%.4f %u\n", elapsed(), d);
}
bool uart_has_data(const int u) {
  (void)u;
  return rx_i < rx_n && rx_t[rx_i] <= elapsed();
}
uint8_t uart_recv(const int u) { (void)u; return rx_b[rx_i++]; }
void sleep_msec(int m) {
  struct timespec ts;
  if (m <= 0) return;
  ts.tv_sec = m / 1000;
  ts.tv_nsec = (long)(m % 1000) * 1000000L;
  nanosleep(&ts, NULL);
}

/* The simulated ADC pin: audio around 1.65 V, as the microphone circuit delivers it.
 * The baby's loudness (rms volts at the pin) follows a script; the real maximum is 0.55 V
 * rms, the code is never told that. The XADC delivers a new conversion about every 7 us
 * (135 000 per second, docs/pynq); a read waits for it, so a 40 ms window holds about 5400
 * distinct samples, as on the board. The cry is a 440 Hz tone with a second harmonic. */
#define SIM_AUDIO_HZ 440.0
#define SIM_CONV_S   7.4e-6
#define SIM_MID_V    1.65

static double envelope_rms(double t, const char *sc, double spike_at) {
  if (sc != NULL && strcmp(sc, "spike") == 0) { /* steady loud baby + one spike */
    if (t >= spike_at && t < spike_at + 0.1) return 0.9;
    return t < 1.0 ? 0.0015 : 0.55;
  }
  double v;
  if (t < 1.0) v = 0.0015;                         /* mic on, baby not started */
  else if (t < 4.0) v = 0.55;                      /* starts at maximum loudness */
  else if (t < 8.0) v = 0.55 - (t - 4.0) / 4.0 * 0.495; /* calms down to 10 % */
  else v = 0.055;
  if (t >= spike_at && t < spike_at + 0.1) v = 0.9; /* 100 ms EMI burst */
  if (t >= 9.0 && t < 10.5) v = 0.0;               /* microphone unplugged: flat line */
  if (t >= 10.5) v = 0.30;                         /* plugged back in */
  return v;
}

double adc_read_channel(adc_channel_t c) {
  static unsigned n = 0;
  static double last = 0.0;
  const char *sc = getenv("SIM_SCENARIO");
  const char *sp = getenv("SIM_SPIKE_AT");
  double spike_at = sp ? atof(sp) : 5.0;
  double t;
  (void)c;
  while (now_s() - last < SIM_CONV_S) { /* wait for the next conversion */ }
  last = now_s();
  t = elapsed();
  n++;
  double noise = 0.001 * sin(n * 12.9898) * cos(n * 78.233); /* about 1 ADC step */
  if (sc != NULL && strcmp(sc, "saturated") == 0) {
    if (t < 1.0) return SIM_MID_V + 0.3 * 1.414 * sin(2 * M_PI * SIM_AUDIO_HZ * t);
    return 3.3; /* front end drives the ADC to its limit */
  }
  double ph = 2 * M_PI * SIM_AUDIO_HZ * t;
  double wave = (sin(ph) + 0.3 * sin(2 * ph + 1.0)) / 1.044; /* unit rms */
  double v = SIM_MID_V + envelope_rms(t, sc, spike_at) * 1.414 * wave + noise;
  return v < 0.0 ? 0.0 : (v > 3.3 ? 3.3 : v);
}

/* ---- display: ends the program when out of bounds, like libpynq ---- */
static void oob(const char *what, int x, int y) {
  fprintf(stderr, "DISPLAY OUT OF BOUNDS in %s at (%d,%d): the real library would exit\n", what, x, y);
  exit(3);
}
void display_init(display_t *d) { (void)d; }
void display_destroy(display_t *d) { (void)d; }
void displaySetFontDirection(display_t *d, uint16_t dir) { (void)d; (void)dir; }
void displaySetFontFill(display_t *d, uint16_t c) { (void)d; (void)c; }
void displayFillScreen(display_t *d, uint16_t c) { (void)d; (void)c; }
void InitFontx(FontxFile *f, const char *f0, const char *f1) {
  (void)f1;
  f->path = f0;
  font_ok = (f0 != NULL && access(f0, R_OK) == 0);
}
void displayDrawFillRect(display_t *d, uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2, uint16_t c) {
  (void)d;
  if (x1 > x2 || y1 > y2) oob("rect (corners swapped)", x1, y1);
  if (x2 >= DISPLAY_WIDTH || y2 >= DISPLAY_HEIGHT) oob("rect", x2, y2);
  fprintf(ui_log, "%.3f rect %u %u %u %u %u\n", elapsed(), x1, y1, x2, y2, c);
}
int displayDrawString(display_t *d, FontxFile *f, uint16_t x, uint16_t y, uint8_t *s, uint16_t c) {
  size_t n = strlen((char *)s);
  (void)d; (void)f;
  if (!font_ok) {
    fprintf(stderr, "cannot get font from font file (real library exits here)\n");
    exit(4);
  }
  /* 8 x 16 font; y might be the top or the bottom of the row: check both */
  if (x + n * 8 > DISPLAY_WIDTH || y < 16 || y + 16 > DISPLAY_HEIGHT) oob("string", x, y);
  fprintf(ui_log, "%.3f text %u %u %u |%s|\n", elapsed(), x, y, c, (char *)s);
  return (int)(x + n * 8);
}
