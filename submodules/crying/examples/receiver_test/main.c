/*
 * Receiver test for the crying volume link - run it on a SECOND PYNQ (or use
 * the code as the starting point of the Decision Making receive loop).
 *
 * It reads UART1 RX, validates every message with volume_link.c, and checks
 * the two requirements of Section 2: a fresh valid value at least every
 * 100 ms, and only values inside 10..100 %.
 *
 * Wiring: IO_A1 = UART1 RX  <- TX of the crying board (IO_AR1), common GND.
 * Build it as its own project: copy applications/template, then put this
 * main.c, volume_link.c and volume_link.h in it.
 */
#define _POSIX_C_SOURCE 200809L
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <libpynq.h>
#include "volume_link.h"

#define RX_UART    UART1
#define RX_PIN     IO_A1
#define RX_FUNC    SWB_UART1_RX
#define STALE_MS   100 /* Section 2: a fresh value at least every 100 ms */
#define LOG_MS     1000

static volatile sig_atomic_t g_stop = 0;
static void on_signal(int sig) { (void)sig; g_stop = 1; }

static uint64_t now_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (uint64_t)ts.tv_sec * 1000u + (uint64_t)ts.tv_nsec / 1000000u;
}

int main(void) {
  signal(SIGINT, on_signal);
  signal(SIGTERM, on_signal);

  pynq_init();
  switchbox_set_pin(RX_PIN, RX_FUNC);
  uart_init(RX_UART);
  uart_reset_fifos(RX_UART);

  vl_rx_t rx;
  vl_rx_init(&rx);

  unsigned long valid = 0, stale_episodes = 0;
  uint64_t last_valid = 0, max_gap = 0;
  bool have_value = false, is_stale = false;
  double pct = 0.0, last_pct = 0.0;
  uint64_t next_log = now_ms() + LOG_MS;

  while (!g_stop) {
    while (uart_has_data(RX_UART)) {
      uint8_t b = uart_recv(RX_UART);
      if (vl_rx_byte(&rx, b, &pct)) {
        uint64_t now = now_ms();
        if (have_value) {
          uint64_t gap = now - last_valid;
          if (gap > max_gap) max_gap = gap;
        }
        have_value = true;
        is_stale = false;
        last_valid = now;
        last_pct = pct;
        valid++;
      }
    }
    uint64_t now = now_ms();
    if (have_value && !is_stale && now - last_valid > STALE_MS) {
      is_stale = true; /* the decision module must now treat the value as old */
      stale_episodes++;
    }
    if (now >= next_log) {
      printf("last=%6.2f%% valid=%lu bad_lines=%lu stale_episodes=%lu "
             "max_gap=%llu ms%s\n", last_pct, valid, rx.bad_lines,
             stale_episodes, (unsigned long long)max_gap,
             is_stale ? "  STALE" : "");
      fflush(stdout);
      next_log = now + LOG_MS;
    }
    sleep_msec(1);
  }

  printf("summary: valid=%lu bad_lines=%lu stale_episodes=%lu max_gap=%llu ms\n",
         valid, rx.bad_lines, stale_episodes, (unsigned long long)max_gap);
  uart_destroy(RX_UART);
  pynq_destroy();
  return EXIT_SUCCESS;
}
