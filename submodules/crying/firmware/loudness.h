/*
 * loudness.h - turns windows of AUDIO samples (ADC volts) into a loudness
 * percent (10..100) and decides when a byte may be sent to the decision module.
 *
 * The circuit only amplifies the microphone and biases it near mid-range; the
 * ADC samples the audio itself. Per window (about 40 ms):
 *     loudness = RMS of the samples around their own mean (the DC bias drops out)
 *
 * The method (no voltage calibration, no voltage limits except the ADC range):
 *     baseline = the highest SUSTAINED loudness seen (the baby starts at max)
 *     percent  = current loudness / baseline * 100
 *
 * Precautions on top of that:
 *     - each window gives one loudness reading (ld_win_* collects the samples)
 *     - "current loudness" is the MEDIAN of the last few window readings, so a
 *       very short noise spike hardly changes the percent
 *     - the baseline can only rise to a level that was held for the whole
 *       sustain window (default 500 ms), so no spike can ever change it
 *     - bad input is bridged briefly, then sending stops (FAULT)
 *
 * Trend (GUI): least-squares slope of the percent over the last 6 s, with
 * hysteresis, as the heartbeat's BPM trend: RISING / STABLE / FALLING.
 *
 * No libpynq calls in here, so it can be tested on a PC (see tests/).
 */
#ifndef LOUDNESS_H
#define LOUDNESS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define LD_MAX_GUARD 9    /* longest median window for the current level     */
#define LD_MAX_SUSTAIN 40 /* longest sustain window, in updates              */
#define LD_MAX_TREND 16   /* most points the trend looks at                  */

typedef enum {
  LD_STARTING = 0, /* no trusted baseline yet, nothing is sent             */
  LD_OK,           /* fresh valid measurement, value is sent               */
  LD_HOLD,         /* short bad input, last good value is sent again       */
  LD_FAULT         /* bad input too long, nothing is sent                  */
} ld_state_t;

typedef enum {
  LD_TREND_UNKNOWN = 0, /* not enough points yet                            */
  LD_TREND_STABLE,
  LD_TREND_RISING,
  LD_TREND_FALLING
} ld_trend_t;

typedef struct {
  double adc_min_v;         /* lowest possible ADC reading (0.0 V, libpynq)   */
  double adc_max_v;         /* highest possible ADC reading (3.3 V, libpynq)  */
  double pct_min;           /* 10: lowest value the spec allows               */
  double pct_max;           /* 100: highest value the spec allows             */
  double pct_floor_tol;     /* readings up to this many percent below pct_min
                               are raised to pct_min; lower = no signal       */
  double min_ref_v;         /* smallest baseline that counts as a real signal;
                               stops noise from being scaled up to 100 %      */
  double sat_margin_v;      /* readings this close to adc_max_v mean the ADC
                               is saturated (front-end gain too high)         */
  size_t guard_bursts;      /* odd, 1..LD_MAX_GUARD: median window for the
                               current level (hides very short spikes)        */
  size_t sustain_updates;   /* baseline may only rise to a level that stayed
                               this high for this many updates (10 = 500 ms)  */
  size_t sustain_min;       /* start-up: baseline is allowed once this many
                               levels exist (3 = 150 ms), then the window
                               grows to sustain_updates                       */
  size_t min_valid_samples; /* a window needs at least this many good samples */
  unsigned hold_ms;         /* how long bad input may be bridged              */
  unsigned recover_good;    /* good windows needed before (re)starting         */
  unsigned trend_every_ms;  /* one trend point (the percent) this often       */
  size_t trend_points;      /* 2..LD_MAX_TREND points in the slope (12 x 0.5 s
                               = the last 6 s)                                */
  double trend_up;          /* slope above +this (percent/s) = RISING, below
                               -this = FALLING                                */
  double trend_flat;        /* slope between -this and +this = STABLE; in
                               between the old answer stays (hysteresis)      */
} ld_config_t;

typedef struct {
  ld_config_t cfg;
  ld_state_t state;
  double v_level;                   /* current loudness: median of windows  */
  double hist[LD_MAX_GUARD];        /* last window levels, ring buffer        */
  size_t hist_count;
  size_t hist_next;
  double lvl[LD_MAX_SUSTAIN];       /* last current levels, ring buffer      */
  size_t lvl_count;
  size_t lvl_next;
  double v_ref;                     /* baseline = highest sustained level    */
  bool have_last_valid;
  double last_valid_pct;            /* what HOLD resends                     */
  unsigned invalid_ms;              /* time without a good measurement       */
  unsigned good_streak;             /* good measurements in a row            */
  bool saturated;                   /* last window had samples at the ADC limit */
  double tr_pct[LD_MAX_TREND];      /* trend points, oldest first            */
  size_t tr_n;
  unsigned tr_ms;                   /* time since the last trend point       */
  double slope;                     /* percent per second over the points    */
  ld_trend_t trend;
} ld_t;

void ld_default_config(ld_config_t *cfg);
bool ld_config_ok(const ld_config_t *cfg);
void ld_init(ld_t *ld, const ld_config_t *cfg);

/* One window of samples, collected without storing them. */
typedef struct {
  size_t good;     /* readings the ADC could really have produced          */
  size_t edge;     /* of those, within sat_margin_v of either ADC limit    */
  double sum, sumsq; /* of (reading - mid-range), for the mean and the RMS */
  double vmin, vmax; /* smallest and largest good reading, for the log     */
} ld_win_t;

void ld_win_start(ld_win_t *w);
void ld_win_add(const ld_t *ld, ld_win_t *w, double volts);

/*
 * Process one window of audio.
 *   w        the collected samples (ld_win_add for each ADC reading)
 *   dt_ms    real time since the previous call, in milliseconds
 *   pct_out  receives the loudness percent when the function returns true
 * Returns true when a value should be sent to the decision module now.
 */
bool ld_update_window(ld_t *ld, const ld_win_t *w, unsigned dt_ms, double *pct_out);

/* The same for a short array of samples (tests, simulator). */
bool ld_update(ld_t *ld, const double *samples, size_t n, unsigned dt_ms,
               double *pct_out);

const char *ld_state_name(ld_state_t s);
const char *ld_trend_name(ld_trend_t t);

#endif /* LOUDNESS_H */
