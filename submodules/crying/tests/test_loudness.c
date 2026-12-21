#include <math.h>
#include <stdio.h>
#ifdef SIMPLE
#include "simple_shim.h" /* test the one-file version in ../simple/main.c */
#define CHECK_REJECT(cond, msg) ((void)0) /* (ld_config_ok does not exist here, so the macro drops its argument) */ /* simple has no config checks: nothing to test */
#else
#include "loudness.h"
#define CHECK_REJECT(cond, msg) CHECK(cond, msg)
#endif

static int failures = 0;

#define CHECK(cond, msg)                                            \
  do {                                                              \
    if (cond) {                                                     \
      printf("ok    %s\n", msg);                                    \
    } else {                                                        \
      printf("FAIL  %s  (line %d)\n", msg, __LINE__);               \
      failures++;                                                   \
    }                                                               \
  } while (0)

#define BURST 8 /* samples per window in these tests (the real one has thousands) */
#define DT 50 /* ms between bursts: the real module runs at 20 Hz */

#define MID 1.65 /* the circuit's bias: the audio sits around the middle of the ADC range */

/* A window of audio with loudness v (rms volts): a square wave of +-v around MID, so its
 * rms is exactly v. This is what the circuit gives the ADC; DC alone is no loudness. */
static void fill(double *buf, size_t n, double v) {
  for (size_t i = 0; i < n; i++) buf[i] = MID + ((i & 1) ? -v : v);
}

/* Feeds `count` identical bursts. Returns the last percent and whether the
 * last call said "send". */
static double run(ld_t *ld, double v, int count, bool *sent_out) {
  double buf[BURST], pct = -1.0;
  bool sent = false;
  fill(buf, BURST, v);
  for (int i = 0; i < count; i++) sent = ld_update(ld, buf, BURST, DT, &pct);
  if (sent_out) *sent_out = sent;
  return pct;
}

/* Moves the level in a straight line from v0 to v1 over `seconds`. */
static void ramp(ld_t *ld, double v0, double v1, double seconds) {
  int n = (int)(seconds * 1000.0 / DT);
  double buf[BURST], pct;
  for (int i = 1; i <= n; i++) {
    fill(buf, BURST, v0 + (v1 - v0) * i / n);
    ld_update(ld, buf, BURST, DT, &pct);
  }
}

int main(void) {
  double buf[BURST], pct = -1.0;
  bool sent = false;
  ld_config_t cfg;
  ld_t ld;

  ld_default_config(&cfg);
  CHECK_REJECT(ld_config_ok(&cfg), "default config is valid");

  /* --- start-up: nothing is sent until a baseline is trustworthy --- */
  ld_init(&ld, &cfg);
  fill(buf, BURST, 0.8);
  bool early = false;
  for (int i = 0; i < 6; i++) early |= ld_update(&ld, buf, BURST, DT, &pct);
  CHECK(!early && ld.state == LD_STARTING, "nothing is sent in the first 6 bursts");
  CHECK(ld_update(&ld, buf, BURST, DT, &pct) && fabs(pct - 100.0) < 0.01,
        "7th burst (350 ms): first value is sent and it is 100 %");

  /* --- the formula: new / baseline * 100 --- */
  ld_init(&ld, &cfg);
  run(&ld, 0.8, 10, NULL); /* baseline = 0.8 V */
  pct = run(&ld, 0.4, 30, NULL);
  CHECK(fabs(pct - 50.0) < 0.5, "0.4 V with baseline 0.8 V gives 50 %");
  pct = run(&ld, 0.2, 30, NULL);
  CHECK(fabs(pct - 25.0) < 0.5, "0.2 V with baseline 0.8 V gives 25 %");
  pct = run(&ld, 0.08, 30, NULL);
  CHECK(fabs(pct - 10.0) < 0.5, "0.08 V with baseline 0.8 V gives 10 %");

  /* works the same at a different scale: nothing is tied to a voltage */
  ld_init(&ld, &cfg);
  run(&ld, 0.12, 10, NULL);
  pct = run(&ld, 0.06, 30, NULL);
  CHECK(fabs(pct - 50.0) < 0.5, "baseline 0.12 V: half of it gives 50 %");
  ld_init(&ld, &cfg);
  run(&ld, 1.2, 10, NULL);
  pct = run(&ld, 0.6, 30, NULL);
  CHECK(fabs(pct - 50.0) < 0.5, "baseline 1.2 V: half of it gives 50 %");

  /* --- baseline follows a louder level only when it is SUSTAINED --- */
  ld_init(&ld, &cfg);
  run(&ld, 0.4, 12, NULL);
  run(&ld, 0.8, 9, NULL); /* 450 ms louder: not enough */
  CHECK(fabs(ld.v_ref - 0.4) < 0.001, "a louder level of 450 ms does not move the baseline");
  run(&ld, 0.4, 12, NULL);
  run(&ld, 0.8, 14, NULL); /* 700 ms louder: sustained */
  CHECK(fabs(ld.v_ref - 0.8) < 0.001, "a louder level held for 700 ms becomes the baseline");

  /* --- spikes can never change the baseline --- */
  ld_init(&ld, &cfg);
  run(&ld, 0.55, 14, NULL);
  /* the pattern a 100 ms spike really makes: 2 full bursts and 1 half-hit */
  run(&ld, 0.43, 1, NULL);
  run(&ld, 1.5, 2, NULL);
  run(&ld, 0.74, 1, NULL);
  run(&ld, 0.42, 12, NULL);
  CHECK(fabs(ld.v_ref - 0.55) < 0.001, "100 ms spike (2 full + 1 half-hit burst): baseline unchanged");
  ld_init(&ld, &cfg);
  run(&ld, 0.55, 14, NULL);
  run(&ld, 1.5, 5, NULL); /* 250 ms spike */
  run(&ld, 0.55, 12, NULL);
  CHECK(fabs(ld.v_ref - 0.55) < 0.001, "250 ms spike: baseline unchanged");
  ld_init(&ld, &cfg);
  run(&ld, 0.55, 14, NULL);
  run(&ld, 1.5, 9, NULL); /* 450 ms spike */
  run(&ld, 0.55, 12, NULL);
  CHECK(fabs(ld.v_ref - 0.55) < 0.001, "450 ms spike: baseline unchanged");

  /* the reported value may blip for a short spike, but recovers at once */
  ld_init(&ld, &cfg);
  run(&ld, 0.8, 14, NULL);
  run(&ld, 0.4, 14, NULL); /* settled at 50 % */
  fill(buf, BURST, 1.5);
  for (int i = 0; i < 2; i++) ld_update(&ld, buf, BURST, DT, &pct);
  CHECK(fabs(pct - 50.0) < 0.5, "a 2-burst spike does not change the reported 50 %");
  run(&ld, 1.5, 1, NULL);
  run(&ld, 1.5, 1, NULL); /* 4 bursts in total: the blip passes the median */
  pct = run(&ld, 0.4, 6, NULL);
  CHECK(fabs(pct - 50.0) < 0.5 && fabs(ld.v_ref - 0.8) < 0.001,
        "after a longer spike the output is back at 50 % and the baseline is still 0.8 V");

  /* --- weak but plausible: 5..10 % is raised to 10 % --- */
  ld_init(&ld, &cfg);
  run(&ld, 0.8, 10, NULL);
  pct = run(&ld, 0.05, 40, &sent); /* 0.05 / 0.8 = 6.25 % */
  CHECK(sent && fabs(pct - 10.0) < 0.01, "6 % reading is raised to 10 % and sent");

  /* --- dead signal: below 5 %, hold then fault --- */
  ld_init(&ld, &cfg);
  run(&ld, 0.8, 10, NULL);
  fill(buf, BURST, 0.0);
  int holds = 0;
  bool fault_silent = false;
  for (int i = 0; i < 30; i++) {
    bool s = ld_update(&ld, buf, BURST, DT, &pct);
    if (ld.state == LD_HOLD && s) holds++;
    if (ld.state == LD_FAULT && !s) fault_silent = true;
  }
  CHECK(holds >= 5 && holds <= 12, "0 V: last value is resent for about 0.5 s (HOLD)");
  CHECK(fault_silent && ld.state == LD_FAULT, "0 V for longer: FAULT and nothing is sent");

  /* --- no stale value after a fault: silence continues while input is bad --- */
  fill(buf, BURST, 0.0);
  bool resent = false;
  for (int i = 0; i < 12; i++) resent |= ld_update(&ld, buf, BURST, DT, &pct);
  CHECK(!resent && ld.state == LD_FAULT, "FAULT never resends the stale value");

  /* --- recovery keeps the baseline: 3 bursts to flip the median + 3 good in a row --- */
  fill(buf, BURST, 0.4);
  int first_send = -1;
  for (int i = 1; i <= 10; i++) {
    if (ld_update(&ld, buf, BURST, DT, &pct) && first_send < 0) first_send = i;
  }
  CHECK(first_send == 5, "after FAULT the first value is sent on the 5th good burst (250 ms)");
  CHECK(fabs(pct - 50.0) < 0.5, "recovered reading still uses the old baseline (50 %)");

  /* --- ADC range: impossible readings are ignored --- */
  ld_init(&ld, &cfg);
  fill(buf, BURST, 0.8);
  buf[0] = 3.5; buf[1] = 3.6; buf[2] = -0.2; buf[3] = NAN;
  run(&ld, 0.8, 10, NULL);
  bool r = ld_update(&ld, buf, BURST, DT, &pct);
  CHECK(r && ld.state == LD_OK && fabs(pct - 100.0) < 0.5,
        "4 good readings out of 8 are enough; impossible ones are ignored");
  buf[4] = NAN; /* now only 3 good readings */
  ld_update(&ld, buf, BURST, DT, &pct);
  CHECK(ld.state == LD_HOLD, "only 3 good readings: burst rejected (HOLD)");

  /* --- baseline needs a real signal --- */
  ld_init(&ld, &cfg);
  run(&ld, 0.002, 20, &sent); /* 2 mV is noise */
  CHECK(!sent && ld.state == LD_STARTING, "2 mV of noise never gets scaled up to 100 %");

  /* --- the audio is measured, the DC is not --- */
  {
    enum { N = 1000 }; /* 10 periods of a sine, mean 1.2 V (not the usual 1.65), amplitude 0.5 V */
    double a[N];
    ld_win_t w;
    for (int i = 0; i < N; i++) a[i] = 1.2 + 0.5 * sin(2.0 * 3.14159265358979 * 10.0 * i / N);
    ld_init(&ld, &cfg);
    ld_win_start(&w);
    for (int i = 0; i < N; i++) ld_win_add(&ld, &w, a[i]);
    for (int k = 0; k < 6; k++) ld_update_window(&ld, &w, DT, &pct);
    CHECK(fabs(ld.v_level - 0.5 / sqrt(2.0)) < 0.002,
          "a sine of 0.5 V amplitude around 1.2 V reads 0.354 V rms: the DC is removed");
    CHECK(w.good == N && !ld.saturated, "ld_win_* counted the samples, no saturation");
    for (int i = 0; i < N; i++) a[i] = 1.4; /* a steady voltage, no sound */
    ld_init(&ld, &cfg);
    for (int k = 0; k < 20; k++) ld_update(&ld, a, N, DT, &pct);
    CHECK(ld.v_level < 0.001 && ld.state == LD_STARTING, "a steady DC voltage is not loudness");
  }

  /* --- bad configuration --- */
  ld_config_t bad = cfg;
  bad.guard_bursts = 4;
  CHECK_REJECT(!ld_config_ok(&bad), "even median window is rejected");
  bad = cfg; bad.min_ref_v = 0.0;
  CHECK_REJECT(!ld_config_ok(&bad), "min_ref_v = 0 is rejected");
  bad = cfg; bad.pct_floor_tol = 20.0;
  CHECK_REJECT(!ld_config_ok(&bad), "tolerance larger than pct_min is rejected");
  ld_init(&ld, &bad);
  fill(buf, BURST, 0.8);
  CHECK_REJECT(!ld_update(&ld, buf, BURST, DT, &pct) && ld.state == LD_FAULT,
        "bad config: module stays in FAULT");

  /* --- saturation is reported, not hidden --- */
  ld_init(&ld, &cfg);
  fill(buf, BURST, 0.0);
  for (int i = 0; i < BURST; i++) buf[i] = 3.3;
  ld_update(&ld, buf, BURST, DT, &pct);
  CHECK(ld.saturated, "readings stuck at 3.3 V set the saturated flag");
  fill(buf, BURST, 1.62); /* a wave that touches 0.03 V and 3.27 V: clipped */
  ld_update(&ld, buf, BURST, DT, &pct);
  CHECK(ld.saturated, "a wave running into both ADC limits sets the saturated flag");
  ld_init(&ld, &cfg);
  run(&ld, 0.8, 10, NULL);
  CHECK(!ld.saturated, "normal readings do not set the saturated flag");
  bad = cfg; bad.sat_margin_v = -1.0;
  CHECK_REJECT(!ld_config_ok(&bad), "negative saturation margin is rejected");

  /* --- trend: slope of the percent over the last 6 s --- */
  ld_init(&ld, &cfg);
  run(&ld, 0.8, 10, NULL); /* baseline 0.8 V = 100 % */
  CHECK(ld.trend == LD_TREND_UNKNOWN, "no trend before 6 s of data");
  run(&ld, 0.8, 130, NULL); /* 6.5 s at 100 % */
  CHECK(ld.trend == LD_TREND_STABLE, "6 s at a constant level is STABLE");
  ramp(&ld, 0.8, 0.32, 8.0); /* 100 % -> 40 % in 8 s = -7.5 %/s */
  CHECK(ld.trend == LD_TREND_FALLING && ld.slope < -5.0 && ld.slope > -10.0,
        "100 % to 40 % in 8 s is FALLING at about -7.5 %/s");
  run(&ld, 0.32, 130, NULL);
  CHECK(ld.trend == LD_TREND_STABLE && fabs(ld.slope) < 0.2,
        "constant again for 6.5 s: back to STABLE");
  ramp(&ld, 0.32, 0.6, 8.0); /* 40 % -> 75 % in 8 s = +4.4 %/s */
  CHECK(ld.trend == LD_TREND_RISING && ld.slope > 3.0, "40 % to 75 % in 8 s is RISING");
  run(&ld, 0.6, 130, NULL);

  /* a slow drift of 0.4 %/s (24 % in a minute) is not a trend; the hysteresis
   * band (0.7 to 1.5 %/s) keeps the old answer instead of flickering */
  ld_init(&ld, &cfg);
  run(&ld, 0.8, 140, NULL);
  ramp(&ld, 0.8, 0.608, 60.0); /* 100 % -> 76 % in 60 s */
  CHECK(ld.trend == LD_TREND_STABLE, "0.4 %/s drift stays STABLE");
  ld_init(&ld, &cfg);
  run(&ld, 0.8, 140, NULL);
  ramp(&ld, 0.8, 0.64, 20.0); /* -0.8 %/s: inside the hysteresis band */
  CHECK(ld.trend == LD_TREND_STABLE, "-0.8 %/s: inside the band, the old answer (STABLE) stays");
  ramp(&ld, 0.64, 0.4, 20.0); /* -1.5 %/s: needs > 1.5, hovers at the edge */
  ramp(&ld, 0.4, 0.2, 10.0);  /* -2.5 %/s: clearly falling */
  CHECK(ld.trend == LD_TREND_FALLING, "-2.5 %/s is FALLING");
  ramp(&ld, 0.2, 0.16, 20.0); /* -0.25 %/s */
  CHECK(ld.trend == LD_TREND_STABLE, "back under 0.7 %/s: STABLE again");

  /* losing the signal forgets the trend */
  ld_init(&ld, &cfg);
  run(&ld, 0.8, 140, NULL);
  run(&ld, 0.001, 20, NULL); /* silence: HOLD, then FAULT after 0.5 s */
  CHECK(ld.state == LD_FAULT && ld.trend == LD_TREND_UNKNOWN,
        "FAULT clears the trend");
  bad = cfg; bad.trend_points = 1;
  CHECK_REJECT(!ld_config_ok(&bad), "one trend point is rejected");
  bad = cfg; bad.trend_flat = bad.trend_up + 1.0;
  CHECK_REJECT(!ld_config_ok(&bad), "flat limit above the rise limit is rejected");

  printf("\n%s (%d failure%s)\n", failures ? "SOME TESTS FAILED" : "ALL PASSED",
         failures, failures == 1 ? "" : "s");
  return failures ? 1 : 0;
}
