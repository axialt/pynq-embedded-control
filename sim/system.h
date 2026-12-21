/*
 * system.h - the whole RYB in simulated time: the baby, the four boards running their real
 * logic, and the four UART lines of the backbone between them. Used by the web page
 * (sim/web, through sim/wasm.c) and by integration/tests.
 *
 *   baby (decide.c's matrix model)
 *     -> LED in the wrist -> our sensor circuit -> ADC (engine.c) -> beat.c      heartbeat board
 *     -> crying sound -> our microphone circuit -> ADC -> loudness.c            crying board
 *   heartbeat --"%.5f\n" every 100 ms, Bus 11--> decision (input parser, dm_step every 1 s)
 *   crying    --"%.5f\n" every 50 ms,  Bus 12--> decision
 *   decision  --one byte 1..5 every 100 ms, Bus 13 (F), Bus 14 (A)--> motor (drive.c)
 *   motor PWM duty -> region the cradle sees -> rocks the baby (baby_rock once a second)
 *
 * A line carries one byte per ms (9600 baud is 960 bytes/s). A line can be cut (nothing
 * arrives) and can garble a share of its bytes (a random byte instead).
 *
 * The page reads numbers with sys_get(key) and texts with sys_text(key); the key names are
 * copied into the page by sim/web/build.py, so this enum is the one list of them.
 */
#ifndef SYSTEM_H
#define SYSTEM_H

#include "engine.h"
#include "decide.h"
#include "drive.h"
#include "loudness.h"

enum { LINK_BPM, LINK_CRY, LINK_F, LINK_A, LINKS };   /* Bus 11, 12, 13, 14 */

#define LINK_FIFO 4096
#define LINK_LOG  512          /* the last bytes delivered on each line, for the page */
#define SYS_HIST  1800         /* one point per simulated second: 30 min */

struct link {
    unsigned char fifo[LINK_FIFO];
    int head, n;                       /* bytes on their way */
    unsigned char log[LINK_LOG];       /* bytes delivered, ring */
    float log_t[LINK_LOG];             /* when, ms */
    unsigned long log_n;               /* bytes delivered so far (ring index = log_n % LINK_LOG) */
    int cut;                           /* 1: nothing arrives */
    double garble;                     /* share of bytes replaced, 0..1 */
    unsigned long sent, garbled;
};

/* history, one point per second; index with sys_hist(which) */
enum { H_STRESS, H_BPM_TRUE, H_BPM_HB, H_BPM_DM, H_CRY_TRUE, H_CRY_BOARD, H_CRY_DM,
       H_REGION_F, H_REGION_A, H_DUTY_F, H_DUTY_A, H_LEVEL, HISTS };

/* the numbers the page reads: sys_get(key) */
enum sys_key {
    K_T_MS,               /* simulated time */
    K_LEVEL,              /* the baby's true K level, 1..9 */
    K_STRESS,             /* true stress, 10..100 % */
    K_BPM_TRUE,           /* heart rate the LED shows, BPM */
    K_CRY_TRUE,           /* crying volume the speaker plays, 0..100 % */
    K_REST_S,             /* when the baby reached rest (K1, decision done), s; -1 not yet */
    K_ROCK_F, K_ROCK_A,   /* the motion the cradle makes, region 1..5, 0 = none */

    K_HB_BPM,             /* heartbeat board: beat_bpm, 0 = none */
    K_HB_STATE,           /* enum beat_state */
    K_HB_TREND,           /* enum trend */
    K_HB_SENT,            /* lines sent */
    K_HB_THRESHOLD,       /* detector threshold, V */

    K_CRY_PCT,            /* crying board: the percent it sends */
    K_CRY_STATE,          /* ld_state_t */
    K_CRY_TREND,          /* ld_trend_t */
    K_CRY_VOLTS,          /* the circuit's output at A0 now, V */
    K_CRY_SENT,

    K_DM_BPM, K_DM_CRY,   /* decision board: last second's readings (NO_READING if none) */
    K_DM_STRESS,          /* its stress estimate */
    K_DM_MODE, K_DM_RESULT, K_DM_ERROR,
    K_DM_F, K_DM_A,       /* the region it sends */
    K_DM_TRYING_F, K_DM_TRYING_A,
    K_DM_MOVES, K_DM_PANICS, K_DM_PATH_LEN,
    K_DM_WAIT_S,          /* seconds left before it judges the current cell */
    K_DM_TS,              /* its Ts, s */

    K_MO_F, K_MO_A,       /* motor board: regions it applies */
    K_MO_DUTY_F, K_MO_DUTY_A,   /* % */
    K_MO_QUIET,           /* 1: link lost, holding */
    K_MO_BYTES_F, K_MO_BYTES_A, K_MO_REJECTED,

    K_LINK_SENT0, K_LINK_SENT1, K_LINK_SENT2, K_LINK_SENT3,
    K_LINK_GARBLED0, K_LINK_GARBLED1, K_LINK_GARBLED2, K_LINK_GARBLED3,
    K_KEYS
};

/* texts: sys_text(key) */
enum sys_text_key { T_HB_STATE, T_HB_TREND, T_CRY_STATE, T_CRY_TREND, T_DM_MODE, T_DM_RESULT,
                    T_DM_ERROR, T_TEXTS };

struct sys;                     /* defined in system.c */

struct sys *sys_new(void);
/* matrix 0: Figure 4 of the Main Document; 1: a random valid matrix from seed */
void sys_reset(struct sys *y, int seed, int matrix);
void sys_run(struct sys *y, double ms);
void sys_cut(struct sys *y, int link, int cut);
void sys_garble(struct sys *y, double share);                   /* every line */
void sys_led(struct sys *y, int mode, int glitches, int rate_var, int amp_var);
void sys_set_ts(struct sys *y, int seconds);                    /* decision Ts, default 30 */
void sys_set_hr_rate(struct sys *y, double rate);               /* after sys_reset: heart-rate lag of the baby */

double sys_get(const struct sys *y, int key);
const char *sys_text(const struct sys *y, int key);
const int *sys_matrix(const struct sys *y);      /* 25 ints, [A-1][F-1], true K levels */
const int *sys_failed(const struct sys *y);      /* 25 ints, the decision's failed[][] */
const int *sys_path(const struct sys *y);        /* path_F then path_A, PATH_MAX_CELLS each */
const struct link *sys_link(const struct sys *y, int link);
const float *sys_hist(const struct sys *y, int which);   /* SYS_HIST points */
int sys_hist_n(const struct sys *y);
struct sim *sys_heartbeat(struct sys *y);        /* the heartbeat board's sensor and detector */

#endif
