/*
 * Crying (sound) module - PYNQ side.
 *
 * Every 50 ms (20 updates per second; the spec needs at least 10):
 *   1. read pin IO_A0 (ADC0) as fast as the ADC allows for 40 ms: that is the
 *      audio itself (the circuit only amplifies and biases it near 1.65 V)
 *   2. loudness.c removes the DC (the window's mean), takes the RMS and turns
 *      it into a percent: loudness / baseline * 100, where the baseline is
 *      the loudest level heard (the baby starts loud)
 *   3. if it says "send", send the text "87.50000\n" on UART1 (volume_link.c)
 *   4. five times per second, update the display (ui.c)
 *
 * Wiring (the A-pins are used
 * as in Section 2 of the design document):
 *      IO_A0  <- output of the sound circuit (amplified audio around 1.65 V)
 *      IO_AR1 -> UART1 TX -> RX of the decision module (A-pins are input only through the shield)
 *      GND shared between both boards
 *
 * Run:   ./main              normal
 *        ./main --no-display run without the LCD (bench test)
 * Stop with Ctrl+C: the libpynq hardware is shut down cleanly.
 */
#define _POSIX_C_SOURCE 200809L /* clock_gettime, access */

#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <libpynq.h>
#include "loudness.h"
#include "ui.h"
#include "volume_link.h"

/* ---- Wiring: change here if your pins differ ---- */
#define CRY_ADC     ADC0          /* analog input = pin IO_A0 */
#define CRY_UART    UART1         /* Section 2: Crying -> Decision uses UART1 */
#define CRY_TX_PIN  IO_AR1
#define CRY_TX_FUNC SWB_UART1_TX

/* ---- Timing ---- */
#define PERIOD_MS         50   /* one update every 50 ms = 20 Hz */
/* The XADC converts on its own, at least 135 000 times per second (docs/pynq), and the
 * register always holds the newest result, so reading in a tight loop is the fastest
 * sampling there is (reading faster than a conversion just repeats a value, which does
 * not change an RMS). 40 ms = 5400+ new samples = 16 periods of a 400 Hz cry. */
#define WINDOW_MS         40
#define DISPLAY_PERIOD_MS 200
#define LOG_PERIOD_MS     1000
#define MAX_DT_MS         1000 /* ignore absurd time jumps */
#define UART_WAIT_MS      5    /* never wait longer than this for the UART */

static volatile sig_atomic_t g_stop = 0;

static void on_signal(int sig) {
  (void)sig;
  g_stop = 1; /* the main loop sees this and leaves */
}

/* Milliseconds from a clock that only counts forward. */
static uint64_t now_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

/* The display library ends the whole program when the font file is missing,
 * and the sound module must keep working without a screen. So look first. */
static const char *find_font(void) {
  static const char *candidates[] = {
      "../../fonts/ILGH16XB.FNT", /* from applications/<project>/ */
      "/home/student/libpynq-5EWC0-2023-v0.2.6/fonts/ILGH16XB.FNT", NULL};
  const char *env = getenv("RYB_FONT"); /* optional override */
  if (env != NULL && access(env, R_OK) == 0) return env;
  for (int i = 0; candidates[i] != NULL; i++) {
    if (access(candidates[i], R_OK) == 0) return candidates[i];
  }
  return NULL;
}

/* Sends len bytes. Gives up (returns false) if the UART stays full. */
static bool send_bytes(const char *msg, int len) {
  for (int i = 0; i < len; i++) {
    int waited = 0;
    while (!uart_has_space(CRY_UART)) {
      if (++waited > UART_WAIT_MS) return false;
      sleep_msec(1);
    }
    uart_send(CRY_UART, (uint8_t)msg[i]);
  }
  return true;
}

int main(int argc, char **argv) {
  bool want_display = true;
  for (int i = 1; i < argc; i++) {
    if (strcmp(argv[i], "--no-display") == 0 || strcmp(argv[i], "-n") == 0) {
      want_display = false;
    } else {
      fprintf(stderr, "usage: %s [--no-display]\n", argv[0]);
      return 2; /* before any hardware was touched */
    }
  }

  /* sigaction, not signal(): under strict C11 signal() resets the handler after the first
   * signal, and `timeout` sends the INT twice, so the second one would kill us uncleanly. */
  struct sigaction sa;
  memset(&sa, 0, sizeof sa);
  sa.sa_handler = on_signal;
  sigemptyset(&sa.sa_mask);
  sigaction(SIGINT, &sa, NULL);
  sigaction(SIGTERM, &sa, NULL);

  pynq_init();
  adc_init();
  switchbox_set_pin(CRY_TX_PIN, CRY_TX_FUNC);
  uart_init(CRY_UART);
  uart_reset_fifos(CRY_UART);

  ui_t ui;
  bool ui_on = false;
  if (want_display) {
    const char *font = find_font();
    if (font != NULL) {
      ui_init(&ui, font);
      ui_on = true;
    } else {
      printf("font file not found: running without display "
             "(set RYB_FONT=/path/ILGH16XB.FNT to fix)\n");
    }
  }

  ld_config_t cfg;
  ld_default_config(&cfg);
  ld_t ld;
  ld_init(&ld, &cfg);

  unsigned long sent = 0, dropped = 0, overruns = 0;
  double pct = 0.0;
  double raw_min = 1e9, raw_max = -1e9; /* seen since the last log line */
  uint64_t next_tick = now_ms();
  uint64_t last_update = next_tick;
  uint64_t next_log = next_tick + LOG_PERIOD_MS;
  uint64_t next_display = next_tick;

  while (!g_stop) {
    /* 1. one window of audio, read as fast as the ADC delivers */
    ld_win_t w;
    ld_win_start(&w);
    uint64_t window_end = now_ms() + WINDOW_MS;
    do {
      for (int i = 0; i < 64; i++) ld_win_add(&ld, &w, adc_read_channel(CRY_ADC)); /* volts */
    } while (now_ms() < window_end);
    if (w.vmin < raw_min) raw_min = w.vmin;
    if (w.vmax > raw_max) raw_max = w.vmax;

    /* 2. real time since the last update, then the signal logic */
    uint64_t now = now_ms();
    uint64_t dt = now - last_update;
    if (dt > MAX_DT_MS) dt = MAX_DT_MS;
    last_update = now;
    bool send = ld_update_window(&ld, &w, (unsigned)dt, &pct);

    /* 3. send the message */
    if (send) {
      char msg[VL_MAX_MSG + 1];
      int len = vl_format(msg, sizeof msg, pct);
      if (len > 0 && send_bytes(msg, len)) {
        sent++;
      } else {
        dropped++;
      }
    }

    /* 4. display, five times per second */
    if (ui_on && now >= next_display) {
      ui_data_t u = {pct, ld.state, ld.v_ref, ld.v_level, ld.trend, ld.slope,
                     ld.saturated, sent, dropped, overruns};
      ui_update(&ui, &u);
      next_display = now + DISPLAY_PERIOD_MS;
    }

    /* a status line once per second, for bench tuning */
    if (now >= next_log) {
      printf("state=%-8s pct=%6.2f | rms=%.4fV baseline=%.4fV | "
             "raw %.3f..%.3fV%s | sent=%lu dropped=%lu slow=%lu | trend=%s %+.2f%%/s\n",
             ld_state_name(ld.state), pct, ld.v_level, ld.v_ref, raw_min,
             raw_max, ld.saturated ? " SATURATED: lower the gain" : "", sent,
             dropped, overruns, ld_trend_name(ld.trend), ld.slope);
      fflush(stdout);
      raw_min = 1e9;
      raw_max = -1e9;
      next_log = now + LOG_PERIOD_MS;
    }

    /* 5. wait for the next 50 ms slot (fixed slots, so no drift) */
    next_tick += PERIOD_MS;
    now = now_ms();
    if (now < next_tick) {
      sleep_msec((int)(next_tick - now));
    } else {
      overruns++; /* we were too slow: restart the schedule */
      next_tick = now;
    }
  }

  printf("stopping: sent=%lu dropped=%lu slow=%lu\n", sent, dropped, overruns);
  if (ui_on) ui_close(&ui);
  uart_destroy(CRY_UART);
  adc_destroy();
  pynq_destroy();
  printf("stopped cleanly\n");
  return EXIT_SUCCESS;
}
