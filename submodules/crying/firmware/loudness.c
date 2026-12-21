#include "loudness.h"
#include <math.h>

void ld_default_config(ld_config_t *c) {
  c->adc_min_v = 0.0;      /* ADC range from the libpynq docs: 0.0 .. 3.3 V */
  c->adc_max_v = 3.3;
  c->pct_min = 10.0;       /* main doc Figure 2: volume never below 10 %    */
  c->pct_max = 100.0;
  c->pct_floor_tol = 5.0;  /* 5..10 % is raised to 10 %, below 5 % = dead   */
  c->min_ref_v = 0.005;    /* 5 mV rms, about 6 ADC steps (12 bit over 3.3 V) */
  c->sat_margin_v = 0.05;  /* within 50 mV of 3.3 V: the ADC is saturated   */
  c->guard_bursts = 5;     /* median of 5 windows (250 ms) hides tiny spikes  */
  c->sustain_updates = 10; /* the baseline needs a level held for 500 ms     */
  c->sustain_min = 3;      /* ... but at start-up 150 ms are enough          */
  c->min_valid_samples = 4;
  c->hold_ms = 500;        /* bridge up to 0.5 s, then stop sending         */
  c->recover_good = 3;     /* 3 good windows in a row (150 ms) to (re)start  */
  c->trend_every_ms = 500; /* 12 points = the last 6 s                      */
  c->trend_points = 12;
  c->trend_up = 1.5;       /* 9 percent in 6 s is a clear rise or fall      */
  c->trend_flat = 0.7;     /* under 4 percent in 6 s counts as stable       */
}

bool ld_config_ok(const ld_config_t *c) {
  if (!isfinite(c->adc_min_v) || !isfinite(c->adc_max_v) ||
      !isfinite(c->pct_min) ||
      !isfinite(c->pct_max) || !isfinite(c->pct_floor_tol) ||
      !isfinite(c->min_ref_v) || !isfinite(c->sat_margin_v)) {
    return false;
  }
  if (c->adc_min_v >= c->adc_max_v) return false;
  if (c->pct_min < 0.0 || c->pct_max > 100.0 || c->pct_min >= c->pct_max) {
    return false;
  }
  if (c->pct_floor_tol < 0.0 || c->pct_floor_tol > c->pct_min) return false;
  if (c->min_ref_v <= 0.0 || c->min_ref_v >= c->adc_max_v) return false;
  if (c->sat_margin_v < 0.0 || c->sat_margin_v >= c->adc_max_v - c->adc_min_v) {
    return false;
  }
  if (c->guard_bursts < 1 || c->guard_bursts > LD_MAX_GUARD) return false;
  if (c->guard_bursts % 2 == 0) return false; /* median needs an odd count */
  if (c->sustain_updates < 1 || c->sustain_updates > LD_MAX_SUSTAIN) return false;
  if (c->sustain_min < 1 || c->sustain_min > c->sustain_updates) return false;
  if (c->min_valid_samples < 1) return false;
  if (c->recover_good < 1) return false;
  if (c->trend_every_ms < 1) return false;
  if (c->trend_points < 2 || c->trend_points > LD_MAX_TREND) return false;
  if (!isfinite(c->trend_up) || !isfinite(c->trend_flat)) return false;
  if (c->trend_flat <= 0.0 || c->trend_flat > c->trend_up) return false;
  return true;
}

static void reset_trend(ld_t *ld) {
  ld->tr_n = 0;
  ld->tr_ms = 0;
  ld->slope = 0.0;
  ld->trend = LD_TREND_UNKNOWN;
}

/* Called for every good update. Every trend_every_ms the percent becomes a
 * point; with enough points the slope (least squares, percent per second)
 * gives the trend. Between -trend_flat and -trend_up the old answer stays. */
static void update_trend(ld_t *ld, double pct, unsigned dt_ms) {
  const ld_config_t *c = &ld->cfg;
  if (ld->tr_n > 0) {
    ld->tr_ms += dt_ms;
    if (ld->tr_ms < c->trend_every_ms) return;
  }
  ld->tr_ms = 0;
  if (ld->tr_n == c->trend_points) {
    for (size_t i = 1; i < ld->tr_n; i++) ld->tr_pct[i - 1] = ld->tr_pct[i];
    ld->tr_n--;
  }
  ld->tr_pct[ld->tr_n++] = pct;
  if (ld->tr_n < c->trend_points) return;

  double dx = c->trend_every_ms / 1000.0;
  double mx = 0.0, my = 0.0, sxy = 0.0, sxx = 0.0;
  for (size_t i = 0; i < ld->tr_n; i++) {
    mx += (double)i * dx;
    my += ld->tr_pct[i];
  }
  mx /= (double)ld->tr_n;
  my /= (double)ld->tr_n;
  for (size_t i = 0; i < ld->tr_n; i++) {
    double x = (double)i * dx - mx;
    sxy += x * (ld->tr_pct[i] - my);
    sxx += x * x;
  }
  ld->slope = sxy / sxx;
  if (ld->slope > c->trend_up) ld->trend = LD_TREND_RISING;
  else if (ld->slope < -c->trend_up) ld->trend = LD_TREND_FALLING;
  else if (fabs(ld->slope) < c->trend_flat) ld->trend = LD_TREND_STABLE;
  else if (ld->trend == LD_TREND_UNKNOWN) ld->trend = LD_TREND_STABLE;
}

static void reset_history(ld_t *ld) {
  ld->hist_count = 0;
  ld->hist_next = 0;
  ld->lvl_count = 0;
  ld->lvl_next = 0;
  ld->v_level = 0.0;
}

void ld_init(ld_t *ld, const ld_config_t *cfg) {
  ld->cfg = *cfg;
  ld->state = ld_config_ok(cfg) ? LD_STARTING : LD_FAULT;
  reset_history(ld);
  ld->lvl_count = 0;
  ld->lvl_next = 0;
  for (size_t i = 0; i < LD_MAX_SUSTAIN; i++) ld->lvl[i] = 0.0;
  ld->v_ref = 0.0;
  ld->have_last_valid = false;
  ld->last_valid_pct = 0.0;
  ld->invalid_ms = 0;
  ld->good_streak = 0;
  ld->saturated = false;
  reset_trend(ld);
  for (size_t i = 0; i < LD_MAX_GUARD; i++) ld->hist[i] = 0.0;
}

/* Median of the first n values (n <= LD_MAX_GUARD). Works on a copy. */
static double median(const double *v, size_t n) {
  double t[LD_MAX_GUARD];
  for (size_t i = 0; i < n; i++) t[i] = v[i];
  for (size_t i = 1; i < n; i++) { /* insertion sort */
    double x = t[i];
    size_t j = i;
    while (j > 0 && t[j - 1] > x) {
      t[j] = t[j - 1];
      j--;
    }
    t[j] = x;
  }
  return t[n / 2];
}

/* Bad input: resend the last good value for a while, then stop sending. */
static bool handle_invalid(ld_t *ld, unsigned dt_ms, double *pct_out) {
  ld->good_streak = 0;
  if (ld->state == LD_FAULT) {
    return false; /* stay silent until the signal has really recovered */
  }
  if (ld->invalid_ms <= ld->cfg.hold_ms) {
    ld->invalid_ms += dt_ms; /* stops growing once past hold_ms */
  }
  if (ld->invalid_ms > ld->cfg.hold_ms) {
    ld->state = LD_FAULT;
    ld->have_last_valid = false; /* the old value is stale: never resend it */
    reset_history(ld);           /* old data must not leak into the recovery */
    reset_trend(ld);
    return false;                /* nothing sent: the decision module sees silence */
  }
  if (ld->have_last_valid) {
    ld->state = LD_HOLD;
    *pct_out = ld->last_valid_pct;
    return true;
  }
  ld->state = LD_STARTING;
  return false;
}

void ld_win_start(ld_win_t *w) {
  w->good = 0;
  w->edge = 0;
  w->sum = 0.0;
  w->sumsq = 0.0;
  w->vmin = 1e9;
  w->vmax = -1e9;
}

/* Sums are taken around the middle of the ADC range, so they stay small and
 * the RMS does not lose digits to the DC bias. */
void ld_win_add(const ld_t *ld, ld_win_t *w, double v) {
  const ld_config_t *c = &ld->cfg;
  if (!isfinite(v) || v < c->adc_min_v || v > c->adc_max_v) return;
  if (v <= c->adc_min_v + c->sat_margin_v || v >= c->adc_max_v - c->sat_margin_v) w->edge++;
  double d = v - 0.5 * (c->adc_min_v + c->adc_max_v);
  w->sum += d;
  w->sumsq += d * d;
  if (v < w->vmin) w->vmin = v;
  if (v > w->vmax) w->vmax = v;
  w->good++;
}

bool ld_update(ld_t *ld, const double *samples, size_t n, unsigned dt_ms,
               double *pct_out) {
  ld_win_t w;
  ld_win_start(&w);
  for (size_t i = 0; i < n; i++) ld_win_add(ld, &w, samples[i]);
  return ld_update_window(ld, &w, dt_ms, pct_out);
}

bool ld_update_window(ld_t *ld, const ld_win_t *w, unsigned dt_ms,
                      double *pct_out) {
  const ld_config_t *c = &ld->cfg;

  if (!ld_config_ok(c)) {
    ld->state = LD_FAULT;
    return false;
  }

  /* 1. Loudness of this window = RMS around the window's own mean: the DC
   *    bias (and a slow drift of it) is removed. */
  /* Samples at the very edge of the ADC range (1 % or at least 2): the signal
   * is being cut off. Reported, not corrected. */
  ld->saturated = (w->good > 0 && w->edge >= 2 && w->edge * 100 >= w->good);
  if (w->good < c->min_valid_samples) {
    return handle_invalid(ld, dt_ms, pct_out);
  }
  double mean = w->sum / (double)w->good;
  double var = w->sumsq / (double)w->good - mean * mean;
  double level = var > 0.0 ? sqrt(var) : 0.0; /* this window's loudness, V rms */

  /* 2. Remember the window. */
  ld->hist[ld->hist_next] = level;
  ld->hist_next = (ld->hist_next + 1) % c->guard_bursts;
  if (ld->hist_count < c->guard_bursts) ld->hist_count++;

  /* 3. Current loudness = median of the last windows (hides tiny spikes).
   *    Baseline = the highest SUSTAINED level: the lowest of the recent
   *    levels. A spike lasts only a few updates, so it can never be the
   *    lowest of ten, and it cannot raise the baseline. */
  bool window_full = (ld->hist_count == c->guard_bursts);
  if (window_full) {
    ld->v_level = median(ld->hist, c->guard_bursts);
    ld->lvl[ld->lvl_next] = ld->v_level;
    ld->lvl_next = (ld->lvl_next + 1) % c->sustain_updates;
    if (ld->lvl_count < c->sustain_updates) ld->lvl_count++;
    if (ld->lvl_count >= c->sustain_min) {
      double sustained = ld->lvl[0];
      for (size_t i = 1; i < ld->lvl_count; i++) {
        if (ld->lvl[i] < sustained) sustained = ld->lvl[i];
      }
      if (sustained > ld->v_ref) ld->v_ref = sustained;
    }
  }
  bool baseline_ready = window_full && ld->v_ref >= c->min_ref_v;

  /* 4. percent = loudness / baseline * 100 */
  double pct = c->pct_max;
  if (baseline_ready) {
    pct = 100.0 * ld->v_level / ld->v_ref;
    if (pct < c->pct_min - c->pct_floor_tol) {
      return handle_invalid(ld, dt_ms, pct_out); /* far too quiet: no signal */
    }
    if (pct < c->pct_min) pct = c->pct_min;
    if (pct > c->pct_max) pct = c->pct_max;
  }

  /* 5. This window is good. Count it, even while the baseline is still
   *    being established, so start-up takes only as long as it must. */
  ld->invalid_ms = 0;
  if (ld->good_streak < 0xFFFFu) ld->good_streak++;
  if (!baseline_ready) {
    return false; /* no usable baseline yet: nothing to send */
  }
  if ((ld->state == LD_STARTING || ld->state == LD_FAULT) &&
      ld->good_streak < c->recover_good) {
    return false;
  }

  ld->state = LD_OK;
  ld->have_last_valid = true;
  ld->last_valid_pct = pct;
  update_trend(ld, pct, dt_ms);
  *pct_out = pct;
  return true;
}

const char *ld_trend_name(ld_trend_t t) {
  switch (t) {
    case LD_TREND_UNKNOWN: return "--";
    case LD_TREND_STABLE:  return "STABLE";
    case LD_TREND_RISING:  return "RISING";
    case LD_TREND_FALLING: return "FALLING";
  }
  return "?";
}

const char *ld_state_name(ld_state_t s) {
  switch (s) {
    case LD_STARTING: return "STARTING";
    case LD_OK:       return "OK";
    case LD_HOLD:     return "HOLD";
    case LD_FAULT:    return "FAULT";
  }
  return "?";
}
