/* Crying (sound) board, everything in one file.
 *
 * Every 50 ms (20 times per second):
 *   1. read the microphone circuit on A0 for 40 ms (as fast as the ADC goes)
 *   2. loudness = RMS of those samples (the DC bias is removed)
 *      percent  = loudness / baseline * 100  (baseline = loudest level held for 0.5 s)
 *   3. send the percent as text, for example "87.50000\n", on UART1 (pin A1)
 *   4. show it on the display (5 times per second)
 * Wiring: A0 <- sound circuit, A1 -> UART1 TX to the decision board, GND shared.
 * Stop with Ctrl+C. */
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <math.h>
#include <libpynq.h>

/* ---- loudness state (all the numbers below are the tuned values) ---- */
const int STARTING = 0, OK = 1, HOLD = 2, FAULT = 3; /* state: STARTING = no baseline yet, nothing sent;
                                                        OK = value sent; HOLD = bad input, last value resent;
                                                        FAULT = bad input too long, nothing sent */
char *state_name[] = {"STARTING", "OK", "HOLD", "FAULT"};
char *trend_name[] = {"--", "STABLE", "RISING", "FALLING"}; /* trend 0..3 */
int state = 0, trend = 0, saturated = 0;
double pct = 0;                    /* the percent that is sent / shown */
double v_level = 0, v_ref = 0;     /* current loudness and baseline, in volts RMS */
double hist[5]; int hist_n = 0, hist_i = 0;  /* last 5 window loudnesses (median hides short spikes) */
double lvl[10]; int lvl_n = 0, lvl_i = 0;    /* last 10 medians = 500 ms (baseline only rises to a level held this long) */
int have_last = 0, invalid_ms = 0, good_streak = 0;
double last_pct = 0;               /* what HOLD resends */
double tr[12]; int tr_n = 0, tr_ms = 0;      /* one percent every 0.5 s, 12 points = 6 s */
double slope = 0;                  /* percent per second over those 6 s */
/* the window being collected */
int w_good = 0, w_edge = 0;
double w_sum = 0, w_sumsq = 0, w_min = 1e9, w_max = -1e9;

volatile int stop = 0;
void on_signal(int sig) { (void)sig; stop = 1; } /* Ctrl+C: leave the main loop */

/* milliseconds from a clock that only counts forward */
long long now_ms(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}


/* add one ADC reading (volts) to the window; sums are taken around 1.65 V to keep them small */
void window_add(double v) {
  if (!(v >= 0.0 && v <= 3.3)) return; /* impossible reading (also catches NaN): ignore */
  if (v <= 0.05 || v >= 3.25) w_edge++; /* within 50 mV of the ADC limit */
  double d = v - 1.65;
  w_sum += d;
  w_sumsq += d * d;
  if (v < w_min) w_min = v;
  if (v > w_max) w_max = v;
  w_good++;
}

/* Process the finished window. dt_ms = time since the last call.
 * Returns 1 when pct should be sent now. */
int update_window(int dt_ms) {
  /* more than 1 % of the readings (and at least 2) at the ADC limit: signal is cut off */
  saturated = (w_good > 0 && w_edge >= 2 && w_edge * 100 >= w_good);
  int bad = (w_good < 4); /* too few good readings */
  int ready = 0;
  double p = 100;

  if (!bad) {
    /* loudness of this window = RMS around its own mean */
    double mean = w_sum / w_good;
    double var = w_sumsq / w_good - mean * mean;
    hist[hist_i] = var > 0 ? sqrt(var) : 0;
    hist_i = (hist_i + 1) % 5;
    if (hist_n < 5) hist_n++;

    /* current loudness = median of the last 5 windows; baseline = lowest of the last
     * 10 medians if that is higher than the baseline (so a spike can never raise it) */
    if (hist_n == 5) {
      double t[5];
      for (int i = 0; i < 5; i++) t[i] = hist[i];
      for (int i = 1; i < 5; i++) { /* sort the copy (insertion sort) */
        double x = t[i];
        int j = i;
        while (j > 0 && t[j - 1] > x) { t[j] = t[j - 1]; j--; }
        t[j] = x;
      }
      v_level = t[2];
      lvl[lvl_i] = v_level;
      lvl_i = (lvl_i + 1) % 10;
      if (lvl_n < 10) lvl_n++;
      if (lvl_n >= 3) { /* at start-up 3 medians (150 ms) are enough */
        double lowest = lvl[0];
        for (int i = 1; i < lvl_n; i++) if (lvl[i] < lowest) lowest = lvl[i];
        if (lowest > v_ref) v_ref = lowest;
      }
      ready = v_ref >= 0.005; /* 5 mV RMS: smaller is noise, not a signal */
    }

    /* percent = loudness / baseline * 100, kept between 10 and 100 */
    if (ready) {
      p = 100.0 * v_level / v_ref;
      if (p < 5) bad = 1; /* below 5 %: no signal; 5..10 % is raised to 10 % */
      if (p < 10) p = 10;
      if (p > 100) p = 100;
    }
  }

  /* bad input: resend the last good value for 0.5 s, then go silent */
  if (bad) {
    good_streak = 0;
    if (state == FAULT) return 0;
    if (invalid_ms <= 500) invalid_ms += dt_ms;
    if (invalid_ms > 500) {
      state = FAULT;
      have_last = 0; /* the old value is stale */
      hist_n = hist_i = lvl_n = lvl_i = 0; v_level = 0;
      tr_n = tr_ms = 0; slope = 0; trend = 0;
      return 0;
    }
    if (have_last) { state = HOLD; pct = last_pct; return 1; }
    state = STARTING;
    return 0;
  }

  invalid_ms = 0;
  good_streak++;
  if (!ready) return 0;
  if ((state == STARTING || state == FAULT) && good_streak < 3) return 0; /* 3 good windows in a row to (re)start */
  state = OK;
  have_last = 1;
  last_pct = p;

  /* trend: one point per 0.5 s, fit a straight line through the last 6 s */
  int add = 1;
  if (tr_n > 0) {
    tr_ms += dt_ms;
    if (tr_ms < 500) add = 0;
  }
  if (add) {
    tr_ms = 0;
    if (tr_n == 12) { /* full: drop the oldest point */
      for (int i = 1; i < 12; i++) tr[i - 1] = tr[i];
      tr_n--;
    }
    tr[tr_n++] = p;
    if (tr_n == 12) {
      double mx = 0, my = 0, sxy = 0, sxx = 0; /* least squares; x = time in seconds */
      for (int i = 0; i < 12; i++) { mx += i * 0.5; my += tr[i]; }
      mx /= 12; my /= 12;
      for (int i = 0; i < 12; i++) { sxy += (i * 0.5 - mx) * (tr[i] - my); sxx += (i * 0.5 - mx) * (i * 0.5 - mx); }
      slope = sxy / sxx;
      if (slope > 1.5) trend = 2;        /* RISING */
      else if (slope < -1.5) trend = 3;  /* FALLING */
      else if (fabs(slope) < 0.7) trend = 1; /* STABLE; in between 0.7 and 1.5 the old answer stays */
      else if (trend == 0) trend = 1;
    }
  }
  pct = p;
  return 1;
}

/* ---- display (240 x 240, font 8 x 16) ---- */
display_t disp;
FontxFile font[2];
char shown[5][32];   /* the text each of the 5 lines shows now, so we only redraw what changed */
int line_y[5] = {26, 56, 136, 166, 196};
int bar_px = -1, bar_color = 0;

int main(void) {
  signal(SIGINT, on_signal);
  signal(SIGTERM, on_signal);

  pynq_init();
  adc_init();
  switchbox_set_pin(IO_AR1, SWB_UART1_TX);  /* A-pins are input only through the shield */
  uart_init(UART1);
  uart_reset_fifos(UART1);

  /* The display library ends the whole program if the font file is missing, but the
   * sound must keep working without a screen, so look for the font first. */
  char *font_path = getenv("RYB_FONT"); /* optional: set it to use another font file */
  if (font_path == NULL || access(font_path, R_OK) != 0) {
    font_path = "../../fonts/ILGH16XB.FNT";
    if (access(font_path, R_OK) != 0) font_path = "/home/student/libpynq-5EWC0-2023-v0.2.6/fonts/ILGH16XB.FNT";
    if (access(font_path, R_OK) != 0) font_path = NULL;
  }
  if (font_path != NULL) {
    display_init(&disp);
    displayFillScreen(&disp, RGB_BLACK);
    InitFontx(font, font_path, "");
    displaySetFontDirection(&disp, TEXT_DIRECTION0);
    displaySetFontFill(&disp, RGB_BLACK);
  } else {
    printf("font file not found: running without display "
           "(set RYB_FONT=/path/ILGH16XB.FNT to fix)\n");
  }

  state = STARTING; /* everything else starts at 0 */
  int sent = 0, dropped = 0, slow = 0;
  double raw_min = 1e9, raw_max = -1e9; /* lowest/highest raw voltage since the last log line */
  long long next_tick = now_ms(), last_update = next_tick;
  long long next_log = next_tick + 1000, next_display = next_tick;

  while (!stop) {
    /* 1. one window of audio: read A0 as fast as possible for 40 ms */
    w_good = w_edge = 0; w_sum = w_sumsq = 0; w_min = 1e9; w_max = -1e9;
    long long window_end = now_ms() + 40;
    do {
      for (int i = 0; i < 64; i++) window_add(adc_read_channel(ADC0));
    } while (now_ms() < window_end);
    if (w_min < raw_min) raw_min = w_min;
    if (w_max > raw_max) raw_max = w_max;

    /* 2. loudness and percent */
    long long now = now_ms();
    int send = update_window((int)(now - last_update));
    last_update = now;

    /* 3. send "87.50000\n" on UART1, give up on a byte if the UART stays full for 5 ms */
    if (send) {
      char msg[16];
      int len = snprintf(msg, sizeof msg, "%.5f\n", pct);
      int ok = 1;
      for (int i = 0; i < len && ok; i++) {
        int waited = 0;
        while (!uart_has_space(UART1) && waited < 5) { sleep_msec(1); waited++; }
        if (waited < 5) uart_send(UART1, (uint8_t)msg[i]);
        else ok = 0;
      }
      if (ok) sent++; else dropped++;
    }

    /* 4. display, 5 times per second */
    if (font_path != NULL && now >= next_display) {
      next_display = now + 200;
      int color = RGB_GRAY;
      if (state == OK) color = RGB_GREEN;
      if (state == HOLD) color = RGB_YELLOW;
      if (state == FAULT) color = RGB_RED;
      if (saturated) color = RGB_PURPLE;
      int shows_pct = (state == OK || state == HOLD);
      char text[5][48];
      int text_color[5] = {RGB_WHITE, color, color, RGB_WHITE, RGB_CYAN};

      snprintf(text[0], 48, "CRYING VOLUME");
      if (shows_pct) snprintf(text[1], 48, "%.1f %%  %s", pct, trend == 0 ? "" : trend_name[trend]);
      else snprintf(text[1], 48, "-- %%");
      snprintf(text[2], 48, "STATE %s%s", state_name[state], saturated ? " ADC FULL" : "");
      snprintf(text[3], 48, "base %.3fV now %.3fV", v_ref, v_level);
      snprintf(text[4], 48, "tx %d drop %d slow %d", sent % 100000, dropped % 1000, slow % 1000);

      /* bar from x = 8 to 231 (224 px), filled in proportion to the percent */
      int fill = shows_pct ? (int)(pct / 100.0 * 224 + 0.5) : 0;
      if (fill != bar_px || color != bar_color) {
        bar_px = fill;
        bar_color = color;
        displayDrawFillRect(&disp, 8, 84, 231, 112, RGB_GRAY);
        if (fill > 0) displayDrawFillRect(&disp, 8, 84, 8 + fill - 1, 112, color);
      }

      /* the text is padded with spaces to 26 characters, so it also erases the old text */
      for (int n = 0; n < 5; n++) {
        char padded[32];
        snprintf(padded, sizeof padded, "%-26.26s", text[n]);
        if (strcmp(padded, shown[n]) != 0) {
          strcpy(shown[n], padded);
          displayDrawString(&disp, font, 8, line_y[n], (uint8_t *)padded, text_color[n]);
        }
      }
    }

    /* a status line once per second (rms, baseline, % are read from here) */
    if (now >= next_log) {
      printf("state=%-8s pct=%6.2f | rms=%.4fV baseline=%.4fV | "
             "raw %.3f..%.3fV%s | sent=%d dropped=%d slow=%d | trend=%s %+.2f%%/s\n",
             state_name[state], pct, v_level, v_ref, raw_min, raw_max,
             saturated ? " SATURATED: lower the gain" : "", sent, dropped, slow, trend_name[trend], slope);
      fflush(stdout);
      raw_min = 1e9;
      raw_max = -1e9;
      next_log = now + 1000;
    }

    /* 5. wait for the next 50 ms slot */
    next_tick += 50;
    now = now_ms();
    if (now < next_tick) sleep_msec((int)(next_tick - now));
    else { slow++; next_tick = now; } /* too slow: restart the schedule */
  }

  printf("stopping: sent=%d dropped=%d slow=%d\n", sent, dropped, slow);
  if (font_path != NULL) display_destroy(&disp);
  uart_destroy(UART1);
  adc_destroy();
  pynq_destroy();
  printf("stopped cleanly\n");
  return 0;
}
