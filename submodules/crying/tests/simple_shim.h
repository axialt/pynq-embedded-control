/* Lets test_loudness.c run against ../simple/main.c without changing main.c.
 * main.c is #included here (its main() renamed to board_main) and this file
 * gives the old ld_* names to its plain globals and functions. */
#include <stdbool.h>
#include <stddef.h>
#define main board_main /* main.c has the board program's main(); the test has its own */
#include "../simple/main.c"
#undef main

#define LD_STARTING 0
#define LD_OK 1
#define LD_HOLD 2
#define LD_FAULT 3
#define LD_TREND_UNKNOWN 0
#define LD_TREND_STABLE 1
#define LD_TREND_RISING 2
#define LD_TREND_FALLING 3

/* simple has no config: the numbers are in main.c. These fields only let the tests compile;
 * the tests that need a config to be rejected are skipped (CHECK_REJECT). */
typedef struct { size_t guard_bursts, trend_points; double min_ref_v, pct_floor_tol, sat_margin_v, trend_up, trend_flat; } ld_config_t;
typedef struct { int state, trend; double v_level, v_ref, slope; bool saturated; } ld_t;
typedef struct { size_t good; } ld_win_t;

static void ld_default_config(ld_config_t *c) { (void)c; }
static void ld_copy_out(ld_t *ld) {
  ld->state = state; ld->trend = trend; ld->v_level = v_level;
  ld->v_ref = v_ref; ld->slope = slope; ld->saturated = saturated;
}
/* main.c has no reset function (its globals start at 0 and state = STARTING), so the test does it here */
static void ld_init(ld_t *ld, const ld_config_t *c) {
  (void)c;
  state = STARTING; trend = 0; saturated = 0; v_level = 0; v_ref = 0;
  hist_n = hist_i = lvl_n = lvl_i = tr_n = tr_ms = 0; slope = 0;
  have_last = 0; invalid_ms = 0; good_streak = 0;
  ld_copy_out(ld);
}
static void ld_win_start(ld_win_t *w) { w_good = w_edge = 0; w_sum = w_sumsq = 0; w_min = 1e9; w_max = -1e9; w->good = 0; }
static void ld_win_add(const ld_t *ld, ld_win_t *w, double v) { (void)ld; window_add(v); w->good = (size_t)w_good; }
static bool ld_update_window(ld_t *ld, const ld_win_t *w, unsigned dt, double *pct_out) {
  (void)w;
  bool s = update_window((int)dt) != 0;
  if (s) *pct_out = pct;
  ld_copy_out(ld);
  return s;
}
static bool ld_update(ld_t *ld, const double *samples, size_t n, unsigned dt, double *pct_out) {
  ld_win_t w;
  ld_win_start(&w);
  for (size_t i = 0; i < n; i++) ld_win_add(ld, &w, samples[i]);
  return ld_update_window(ld, &w, dt, pct_out);
}
