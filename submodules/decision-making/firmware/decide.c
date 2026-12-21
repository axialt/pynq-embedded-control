#include "decide.h"
#include <stdlib.h>

int ts_steps = 30;

float stress_from_heartrate(float bpm) {
    if (bpm < BPM_MIN || bpm > BPM_MAX) {
        return STRESS_INVALID;
    }
    return bpm / 2.0 - 20.0;
}

float stress_from_crying(float volume) {
    if (volume < CRY_MIN || volume > CRY_MAX) {
        return STRESS_INVALID;
    }
    return STRESS_MIN + (STRESS_CRY_MAX - STRESS_MIN) * (volume - CRY_MIN) / (CRY_MAX - CRY_MIN);
}

int crying_is_saturated(float volume) {
    if (volume >= CRY_SATURATED) {
        return 1;
    }
    return 0;
}

float estimate_stress(struct decision_state *s, float bpm, float cry) {
    float s_hr = stress_from_heartrate(bpm);
    float s_cry = stress_from_crying(cry);
    int hr_ok = 0;
    int cry_ok = 0;
    int cry_use = 0;

    if (s_hr >= 0.0) {
        hr_ok = 1;
    }
    if (s_cry >= 0.0) {
        cry_ok = 1;
    }
    if (cry_ok == 1 && crying_is_saturated(cry) == 0) {
        cry_use = 1;
    }

    if (hr_ok == 1) {
        s->hr_invalid_count = 0;
    } else if (s->hr_invalid_count < MAX_INVALID) {
        s->hr_invalid_count = s->hr_invalid_count + 1;
    }
    if (cry_ok == 1) {
        s->cry_invalid_count = 0;
    } else if (s->cry_invalid_count < MAX_INVALID) {
        s->cry_invalid_count = s->cry_invalid_count + 1;
    }

    /* The stress comes from the heart rate. The crying is too coarse to steer by: above S = 50
     * it is saturated, and the crying board answers in steps (system test), so it is only the
     * fallback when the heart rate is missing for a second. */
    if (hr_ok == 1) {
        return s_hr;
    }
    if (cry_use == 1) {
        return s_cry;
    }
    return STRESS_INVALID;
}


/* ============================ THE ALGORITHM ================================
 * Every cell on the path has K one lower than the cell before it, and F + A drops by 1 each
 * step, so from a cell only F-1 and A-1 can lead down. The wrong one has the same K (Main
 * Document p. 6): no change at all. So a trial ends in one of two ways:
 *   stress falls    -> right cell, keep it     (decided as soon as the fall is clear)
 *   nothing happens -> wrong cell, go back     (after the baby had time to react)
 * A stress that rises (never on a correct matrix, but a sensor can glitch) also goes back.
 * Ts is only the longest we wait for a reaction; the real waiting time is learned from the
 * moves that worked. Before every trial the readings must be steady, so each trial starts
 * from a steady baseline and the baby is never moved while it is still converging (moving to
 * a cell far below its stress panics it, p. 5 Figure 3).
 *
 *   SETTLING  wait for steady readings in the cell we are in, then try the next cell
 *   JUST_MOVED / JUDGING  a trial: falling stress -> keep (SETTLING), nothing -> GOING_BACK
 *   GOING_BACK  back in the last good cell, wait for steady readings, try the other cell
 *   RECOVERY / REPLAYING  panic: straight to the second path cell (K8), then the known path
 *   DONE  steady at F1 A1 */

static float mean_of(const struct decision_state *s, int skip, int k) {
    float sum = 0.0;
    int i;
    for (i = 0; i < k; i++) {
        sum = sum + s->hist[(s->hist_n - 1 - skip - i + 8 * HIST) % HIST];
    }
    return sum / k;
}

/* the stress of the last WIN seconds, averaged against noise */
static float now_stress(const struct decision_state *s) {
    return mean_of(s, 0, WIN);
}

/* the lowest and the highest of the last k readings */
static float lowest(const struct decision_state *s, int k) {
    float low = s->hist[(s->hist_n - 1 + 8 * HIST) % HIST];
    int i;
    for (i = 1; i < k; i++) {
        float v = s->hist[(s->hist_n - 1 - i + 8 * HIST) % HIST];
        if (v < low) {
            low = v;
        }
    }
    return low;
}

static float highest(const struct decision_state *s, int k) {
    float high = s->hist[(s->hist_n - 1 + 8 * HIST) % HIST];
    int i;
    for (i = 1; i < k; i++) {
        float v = s->hist[(s->hist_n - 1 - i + 8 * HIST) % HIST];
        if (v > high) {
            high = v;
        }
    }
    return high;
}

/* steady: the last WIN readings are as high as the WIN before them (and there are 2 WIN), and
 * none of the last 6 jumps away (the heartbeat sensor glitches for a few seconds sometimes) */
static int settled(const struct decision_state *s) {
    float d = mean_of(s, 0, WIN) - mean_of(s, WIN, WIN);
    if (s->hist_n < 2 * WIN) {
        return 0;
    }
    if (d < 0.0) {
        d = -d;
    }
    return d < SETTLE_FLAT && highest(s, 6) - lowest(s, 6) < SETTLE_RANGE;
}

void command(struct decision_state *s, int F, int A) {
    if (F != s->region_F || A != s->region_A) {
        s->moves = s->moves + 1;
    }
    s->region_F = F;
    s->region_A = A;
    s->wait_count = 0;
    s->confirm = 0;
    s->steady = 0;
}

void go_error(struct decision_state *s, int cause) {
    s->mode = MODE_ERROR;
    s->error = cause;
}

/* how long a trial may run before "no reaction" is decided: a little longer than the slowest
 * reaction seen on a move that worked, never more than Ts (times 2 on the second round) */
static int dwell(const struct decision_state *s) {
    int d = ts_steps * s->attempt;
    if (s->resp_max > 0 && s->resp_max + s->resp_max / 2 + DWELL_EXTRA < d) {
        d = s->resp_max + s->resp_max / 2 + DWELL_EXTRA;
    }
    return d;
}

void start_settling(struct decision_state *s, int mode) {
    s->mode = mode;
    s->wait_count = 0;
    s->wait_target = ts_steps * s->attempt;
}

void choose_next(struct decision_state *s) {
    int F = s->path_F[s->path_len - 1];
    int A = s->path_A[s->path_len - 1];
    int found = 0;

    if (F > 1 && s->failed[A - 1][F - 2] == 0) {
        s->trying_F = F - 1;
        s->trying_A = A;
        found = 1;
    } else if (A > 1 && s->failed[A - 2][F - 1] == 0) {
        s->trying_F = F;
        s->trying_A = A - 1;
        found = 1;
    } else if (s->attempt == 1) {
        /* both failed: maybe a reaction was slower than we waited. Once more, longer. */
        s->attempt = 2;
        if (F > 1) {
            s->failed[A - 1][F - 2] = 0;
        }
        if (A > 1) {
            s->failed[A - 2][F - 1] = 0;
        }
        if (F > 1) {
            s->trying_F = F - 1;
            s->trying_A = A;
            found = 1;
        } else if (A > 1) {
            s->trying_F = F;
            s->trying_A = A - 1;
            found = 1;
        }
    }

    if (found == 0) {
        go_error(s, ERR_NO_MOVE);
        return;
    }
    command(s, s->trying_F, s->trying_A);
    s->mode = MODE_JUST_MOVED;
    s->wait_target = dwell(s);
}

/* back to the last good cell, wait there until the readings are steady */
void go_back(struct decision_state *s) {
    command(s, s->path_F[s->path_len - 1], s->path_A[s->path_len - 1]);
    start_settling(s, MODE_GOING_BACK);
}

/* Panic (p. 5): the stress went far up and stays there. Only the second cell of the path
 * (K8) takes a baby out of it, then the known path is walked again, no trials. */
void start_recovery(struct decision_state *s) {
    s->last_result = RESULT_PANIC;
    s->panics = s->panics + 1;
    if (s->panics > MAX_PANICS) {
        go_error(s, ERR_TOO_MANY_PANICS);
        return;
    }
    s->settling = 0;
    if (s->path_len < 2) {
        start_settling(s, MODE_SETTLING);
        return;
    }
    s->replay_index = 1;
    command(s, s->path_F[1], s->path_A[1]);
    start_settling(s, MODE_RECOVERY);
}

void accept(struct decision_state *s, int F, int A) {
    s->last_result = RESULT_BETTER;
    if (s->resp_max < s->wait_count) {
        s->resp_max = s->wait_count;
    }
    if (s->path_len < PATH_MAX_CELLS) {
        s->path_F[s->path_len] = F;
        s->path_A[s->path_len] = A;
        s->path_stress[s->path_len] = s->base - LEVEL_GAP;
        s->path_len = s->path_len + 1;
    }
    s->prev_base = s->base;
    s->attempt = 1;
    s->settling = 1;
    start_settling(s, MODE_SETTLING);
}

/* the readings are steady in the cell we are in: this is the new baseline */
void after_settling(struct decision_state *s) {
    int F = s->path_F[s->path_len - 1];
    int A = s->path_A[s->path_len - 1];

    s->base = now_stress(s);
    if (s->started == 0) {
        s->started = 1;
        choose_next(s);
        return;
    }
    if (s->settling == 1) {
        s->settling = 0;
        if (s->prev_base - s->base < VERIFY_MIN && s->path_len > 1) {
            /* the fall that made us accept was noise: undo it */
            s->failed[A - 1][F - 1] = 1;
            s->path_len = s->path_len - 1;
            s->last_result = RESULT_SAME;
            go_back(s);
            return;
        }
        s->path_stress[s->path_len - 1] = s->base;
    }
    if (F == 1 && A == 1) {
        s->mode = MODE_DONE;
        return;
    }
    choose_next(s);
}

void dm_init(struct decision_state *s) {
    int i;
    int j;

    s->region_F = 5;
    s->region_A = 5;
    s->mode_before_error = 0;
    s->last_result = RESULT_NONE;
    s->error = ERR_NONE;
    s->started = 0;
    for (i = 0; i < PATH_MAX_CELLS; i++) {
        s->path_F[i] = 0;
        s->path_A[i] = 0;
        s->path_stress[i] = 0.0;
    }
    s->path_F[0] = 5;
    s->path_A[0] = 5;
    s->path_len = 1;
    for (i = 0; i < 5; i++) {
        for (j = 0; j < 5; j++) {
            s->failed[i][j] = 0;
        }
    }
    for (i = 0; i < HIST; i++) {
        s->hist[i] = 0.0;
    }
    s->hist_n = 0;
    s->trying_F = 5;
    s->trying_A = 5;
    s->base = 0.0;
    s->prev_base = 0.0;
    s->attempt = 1;
    s->replay_index = 0;
    s->settling = 0;
    s->confirm = 0;
    s->steady = 0;
    s->resp_max = 0;
    s->moves = 0;
    s->panics = 0;
    s->steps = 0;
    s->stress = STRESS_INVALID;
    s->hr_invalid_count = 0;
    s->cry_invalid_count = 0;
    start_settling(s, MODE_SETTLING);
}

/* one trial: look at what the stress did since the move */
static void judge_trial(struct decision_state *s) {
    float change = now_stress(s) - s->base;   /* negative: better */

    if (change <= -DROP_MIN) {
        s->confirm = s->confirm + 1;
    } else {
        s->confirm = 0;
    }
    if (s->wait_count >= 2) {
        s->mode = MODE_JUDGING;
    }

    if (s->confirm >= 2) {
        accept(s, s->trying_F, s->trying_A);
    } else if (change >= T_PANIC) {
        s->failed[s->trying_A - 1][s->trying_F - 1] = 1;
        start_recovery(s);
    } else if (s->wait_count >= s->wait_target) {
        if (change >= DROP_MIN) {
            s->last_result = RESULT_RISE;
        } else {
            s->last_result = RESULT_SAME;
        }
        s->failed[s->trying_A - 1][s->trying_F - 1] = 1;
        go_back(s);
    }
}

/* walking the known path again after a panic: no trials, each cell is left when the stress
 * has come down to what it was there the first time */
static void replay_step(struct decision_state *s) {
    float target = s->path_stress[s->replay_index];
    int ready = 0;

    if (s->wait_count >= 3 && now_stress(s) <= target + REPLAY_TOL) {
        ready = 1;
    }
    if (s->wait_count >= s->wait_target) {
        if (now_stress(s) > target + T_PANIC) {
            start_recovery(s);
            return;
        }
        ready = 1;
    }
    if (ready == 0) {
        return;
    }
    s->replay_index = s->replay_index + 1;
    if (s->replay_index >= s->path_len) {
        start_settling(s, MODE_SETTLING);
        return;
    }
    command(s, s->path_F[s->replay_index], s->path_A[s->replay_index]);
    start_settling(s, MODE_REPLAYING);
}

void dm_step(struct decision_state *s, float bpm, float cry) {
    float S;

    s->steps = s->steps + 1;
    S = estimate_stress(s, bpm, cry);
    s->stress = S;

    if (s->hr_invalid_count >= MAX_INVALID) {
        if (s->mode != MODE_ERROR) {
            s->mode_before_error = s->mode;
            go_error(s, ERR_HR_FAULT);
        }
        return;
    }
    if (s->mode == MODE_ERROR && s->error == ERR_HR_FAULT) {
        s->mode = s->mode_before_error;
        s->error = ERR_NONE;
    }
    if (s->mode == MODE_DONE || s->mode == MODE_ERROR) {
        return;
    }
    if (S < 0.0) {
        return;
    }

    s->hist[s->hist_n % HIST] = S;
    s->hist_n = s->hist_n + 1;
    s->wait_count = s->wait_count + 1;

    if (s->mode == MODE_JUST_MOVED || s->mode == MODE_JUDGING) {
        judge_trial(s);
    } else if (s->mode == MODE_RECOVERY || s->mode == MODE_REPLAYING) {
        replay_step(s);
    } else {
        /* SETTLING or GOING_BACK: wait for steady readings, SETTLE_SECONDS in a row */
        if (settled(s) == 1) {
            s->steady = s->steady + 1;
        } else {
            s->steady = 0;
        }
        if (s->started == 1 && lowest(s, 6) - s->base >= T_PANIC) {
            start_recovery(s);
        } else if (s->steady >= SETTLE_SECONDS || s->wait_count >= s->wait_target) {
            after_settling(s);
        }
    }
}

/* ============================ SIMULATED BABY =============================== */

int figure_4[5][5] = {
    { 1, 2, 3, 7, 9 },
    { 5, 4, 4, 6, 9 },
    { 6, 5, 5, 6, 9 },
    { 9, 8, 7, 7, 9 },
    { 9, 9, 8, 8, 9 }
};

float level_to_stress(int level) {
    return STRESS_MIN + (level - 1) * LEVEL_GAP;
}

float noise(float size) {
    return ((float)rand() / RAND_MAX * 2.0 - 1.0) * size;
}

void make_random_matrix(int m[5][5]) {
    int f;
    int a;
    int k;
    int go_f;

    for (a = 0; a < 5; a++) {
        for (f = 0; f < 5; f++) {
            m[a][f] = 9;
        }
    }
    f = 5;
    a = 5;
    k = 9;
    while (k > 1) {
        if (f == 1) {
            go_f = 0;
        } else if (a == 1) {
            go_f = 1;
        } else {
            go_f = rand() % 2;
        }
        if (go_f == 1 && a > 1) {
            m[a - 2][f - 1] = k;
        }
        if (go_f == 0 && f > 1) {
            m[a - 1][f - 2] = k;
        }
        if (go_f == 1) {
            f = f - 1;
        } else {
            a = a - 1;
        }
        k = k - 1;
        m[a - 1][f - 1] = k;
    }
}

void baby_start(struct baby *b, int m[5][5]) {
    int a;
    int f;

    for (a = 0; a < 5; a++) {
        for (f = 0; f < 5; f++) {
            b->matrix[a][f] = m[a][f];
        }
    }
    b->level = 9;
    b->stress = level_to_stress(9);
    b->conv_rate = CONV_RATE;
    b->hr_rate = HR_RATE;
    b->bpm_shown = 2.0 * b->stress + 40.0;
    b->noise_bpm = 2.0;
    b->noise_cry = 1.0;
}

/* One second of rocking (Main Document p. 5 and Figure 3). The cell has a suitable stress
 * S_opt (its K). Stress above S_opt but less than 1.5 levels above: decreasing, it converges
 * to S_opt over several seconds. Stress below S_opt: increasing, likewise. 1.5 levels or
 * more above (motion far too soft): panic block, it converges to S_panic = 100 and stays.
 * 1.5 levels or more below (motion far too wild): panic jump, immediately to 100.
 * The heart rate follows the stress with a delay (p. 2). */
void baby_rock(struct baby *b, int F, int A) {
    float opt = level_to_stress(b->matrix[A - 1][F - 1]);
    float gap = (b->stress - opt) / LEVEL_GAP;
    float target = opt;

    if (gap <= -1.5) {
        b->stress = STRESS_PANIC;
        target = STRESS_PANIC;
    } else if (gap >= 1.5) {
        target = STRESS_PANIC;
    }
    b->stress = b->stress + (target - b->stress) * b->conv_rate;
    if (b->stress - target < 0.3 && target - b->stress < 0.3) {
        b->stress = target;
    }
    b->level = stress_to_level(b->stress);
    b->bpm_shown = b->bpm_shown + (2.0 * b->stress + 40.0 - b->bpm_shown) * b->hr_rate;
}

void baby_measure(struct baby *b, float *bpm, float *cry) {
    float c;

    if (b->stress >= STRESS_CRY_MAX) {
        c = CRY_MAX;
    } else {
        c = CRY_MIN + (CRY_MAX - CRY_MIN) * (b->stress - STRESS_MIN) / (STRESS_CRY_MAX - STRESS_MIN);
    }
    *bpm = b->bpm_shown + noise(b->noise_bpm);
    *cry = c + noise(b->noise_cry);
    if (*bpm < BPM_MIN) {
        *bpm = BPM_MIN;
    }
    if (*bpm > BPM_MAX) {
        *bpm = BPM_MAX;
    }
    if (*cry < CRY_MIN) {
        *cry = CRY_MIN;
    }
    if (*cry > CRY_MAX) {
        *cry = CRY_MAX;
    }
}

/* ============================== UART INPUT ================================= */

void input_init(struct input *in, float min, float max) {
    in->len = 0;
    in->count = 0;
    in->last_valid = 0.0;
    in->has_valid = 0;
    in->min = min;
    in->max = max;
}

void input_byte(struct input *in, unsigned char c) {
    float v;

    if ((c >= '0' && c <= '9') || c == '.' || c == '-') {
        if (in->len < 15) {
            in->text[in->len] = c;
            in->len = in->len + 1;
        } else {
            in->len = 0;
        }
        return;
    }
    if (in->len == 0) {
        return;
    }
    in->text[in->len] = '\0';
    in->len = 0;
    v = atof(in->text);
    /* a sensor at the edge of its range reads a little past it (a baby at rest can measure
     * 59.8 BPM): up to 10 % outside counts as the edge, further is dropped as nonsense */
    if (v < in->min - 0.1f * (in->max - in->min) || v > in->max + 0.1f * (in->max - in->min)) {
        return;
    }
    if (v < in->min) {
        v = in->min;
    }
    if (v > in->max) {
        v = in->max;
    }
    if (in->count < INPUT_MAX) {
        in->values[in->count] = v;
        in->count = in->count + 1;
    }
    in->last_valid = v;
    in->has_valid = 1;
}

/* The median of the second's readings, not the mean: a byte garbled on the line can still
 * parse as a number in range, and one such value moved the mean far enough to look like a
 * panic (integration/tests/test_system.c, 1 % of bytes corrupted). */
float input_average(struct input *in) {
    float avg = NO_READING;
    int i, j, n = in->count;

    for (i = 1; i < n; i++) {
        float x = in->values[i];
        for (j = i; j > 0 && in->values[j - 1] > x; j--) {
            in->values[j] = in->values[j - 1];
        }
        in->values[j] = x;
    }
    if (n > 0) {
        avg = (n % 2) ? in->values[n / 2] : (in->values[n / 2 - 1] + in->values[n / 2]) / 2.0f;
    }
    in->count = 0;
    return avg;
}


const char *mode_name(int mode) {
    if (mode == MODE_JUST_MOVED) {
        return "JUST MOVED";
    } else if (mode == MODE_JUDGING) {
        return "JUDGING";
    } else if (mode == MODE_GOING_BACK) {
        return "GOING BACK";
    } else if (mode == MODE_RECOVERY) {
        return "RECOVERY";
    } else if (mode == MODE_REPLAYING) {
        return "REPLAYING";
    } else if (mode == MODE_SETTLING) {
        return "SETTLING";
    } else if (mode == MODE_DONE) {
        return "DONE";
    }
    return "ERROR";
}

const char *result_name(int result) {
    if (result == RESULT_BETTER) {
        return "BETTER";
    } else if (result == RESULT_SAME) {
        return "SAME";
    } else if (result == RESULT_RISE) {
        return "RISE";
    } else if (result == RESULT_PANIC) {
        return "PANIC";
    }
    return "-";
}

const char *error_name(int error) {
    if (error == ERR_HR_FAULT) {
        return "HEART RATE FAULT";
    } else if (error == ERR_NO_MOVE) {
        return "NO NEXT MOVE";
    } else if (error == ERR_TOO_MANY_PANICS) {
        return "TOO MANY PANICS";
    }
    return "-";
}

int stress_to_level(float stress) {
    int k;

    if (stress < 0.0) {
        return 0;
    }
    k = (int)((stress - STRESS_MIN) / LEVEL_GAP + 0.5) + 1;
    if (k < 1) {
        k = 1;
    }
    if (k > 9) {
        k = 9;
    }
    return k;
}
