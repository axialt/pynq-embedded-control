/* Decision logic of team 33: stress estimate, search through the 5 x 5 matrix, simulated baby,
 * UART text input parser. Pure C, no libpynq: tested on the laptop (tests/test_decide.c). */
#ifndef DECIDE_H
#define DECIDE_H




#define MAX_PANICS   3
#define MAX_INVALID  3

#define BPM_MIN      60.0
#define BPM_MAX      240.0
#define CRY_MIN      10.0
#define CRY_MAX      100.0
#define CRY_SATURATED 95.0

#define STRESS_MIN      10.0
#define STRESS_CRY_MAX  50.0
#define LEVEL_GAP       (90.0 / 8.0)
#define T_BETTER        (LEVEL_GAP / 2.0)   /* half a level: the BPM band shown on the LCD */
#define T_PANIC         (1.5 * LEVEL_GAP)   /* a rise this big from the baseline is a panic */
#define VERIFY_MIN      (0.6 * LEVEL_GAP)   /* a cell is kept only if it lowered the settled stress this much */
#define DROP_MIN        (0.65 * LEVEL_GAP)  /* a fall or rise this big is a reaction, not noise */
#define SETTLE_FLAT     1.0                 /* steady: last 4 s (WIN) within this of the 4 s before */
#define SETTLE_SECONDS  3                   /* steady for this many seconds in a row */
#define SETTLE_RANGE    6.0                 /* ... and no reading of the last 6 s further apart than this */
#define REPLAY_TOL      3.0                 /* replay: leave a cell this close to its old stress */
#define DWELL_EXTRA     4                   /* s added to 1.5 x the slowest reaction seen */
#define STRESS_PANIC    100.0
#define WIN             4                   /* seconds averaged against noise */
#define HIST            (2 * WIN)                  /* readings remembered, one per second */
#define CONV_RATE       0.33                /* baby: share of the gap to S_opt closed per second */
#define HR_RATE         0.25                /* baby: share of the gap the heart rate closes per second */

#define NO_READING      (-100.0)
#define STRESS_INVALID  (-1.0)

#define MODE_JUST_MOVED 0
#define MODE_JUDGING    1
#define MODE_GOING_BACK 2
#define MODE_RECOVERY   3
#define MODE_REPLAYING  4
#define MODE_DONE       5
#define MODE_ERROR      6
#define MODE_SETTLING   7

#define RESULT_NONE     0
#define RESULT_BETTER   1
#define RESULT_SAME     2
#define RESULT_RISE     3
#define RESULT_PANIC    4

#define ERR_NONE            0
#define ERR_HR_FAULT        1
#define ERR_NO_MOVE         2
#define ERR_TOO_MANY_PANICS 3

#define PATH_MAX_CELLS 9


extern int ts_steps;   /* dm_step() calls per Ts: one call per second, so Ts in seconds */

struct decision_state {
    int region_F;
    int region_A;
    int mode;
    int mode_before_error;
    int last_result;
    int error;
    int started;
    int path_F[PATH_MAX_CELLS];
    int path_A[PATH_MAX_CELLS];
    int path_len;
    int failed[5][5];
    int trying_F;
    int trying_A;
    float base;
    int wait_count;
    int wait_target;
    int attempt;
    int replay_index;
    int settling;
    int moves;
    int panics;
    int steps;
    float stress;
    int hr_invalid_count;
    int cry_invalid_count;
    /* the readings and what was learned (algorithm in decide.c) */
    float hist[HIST];      /* the last stress estimates, ring */
    int hist_n;            /* how many were taken, ever */
    float prev_base;       /* baseline before the cell just accepted */
    float path_stress[PATH_MAX_CELLS];   /* the settled stress in each cell of the path */
    int confirm;           /* seconds in a row the stress was clearly lower than the baseline */
    int steady;            /* seconds in a row the readings were steady */
    int resp_max;          /* slowest reaction (s) seen on a move that worked */
};

struct baby {
    int matrix[5][5];
    int level;         /* K nearest to the true stress */
    float stress;      /* true stress, 10..100 */
    float conv_rate;   /* share of the gap to S_opt closed per second (p. 5: "in one or more steps") */
    float hr_rate;     /* share of the gap the heart rate closes per second (p. 2: "within a delay") */
    float bpm_shown;
    float noise_bpm;   /* +- uniform noise on the BPM, default 2 */
    float noise_cry;   /* +- uniform noise on the loudness, default 1 */
};

#define INPUT_MAX 64       /* readings kept per second: crying sends 20, heartbeat 10 */

struct input {
    char text[16];
    int len;
    float values[INPUT_MAX];   /* the valid readings since the last input_average() */
    int count;
    float last_valid;
    int has_valid;
    float min;
    float max;
};

extern int figure_4[5][5];

float stress_from_heartrate(float bpm);
float stress_from_crying(float volume);
int crying_is_saturated(float volume);
float estimate_stress(struct decision_state *s, float bpm, float cry);
void dm_init(struct decision_state *s);
void dm_step(struct decision_state *s, float bpm, float cry);

float level_to_stress(int level);
int stress_to_level(float stress);
const char *mode_name(int mode);
const char *result_name(int result);
const char *error_name(int error);

void make_random_matrix(int m[5][5]);
void baby_start(struct baby *b, int m[5][5]);
void baby_rock(struct baby *b, int F, int A);
void baby_measure(struct baby *b, float *bpm, float *cry);

void input_init(struct input *in, float min, float max);
void input_byte(struct input *in, unsigned char c);
float input_average(struct input *in);

#endif
