/* Stand-in for firmware/beat.h, so sim/engine.c can drive the detector of simple/main.c.
 * Only what the engine and test_beat.c read. test_simple.c fills it in. */
#ifndef BEAT_H
#define BEAT_H
#define BEAT_SETUP_FIX 1.01   /* the engine uses it for the setup's BPM */
enum trend { TREND_UNKNOWN, TREND_STABLE, TREND_RISING, TREND_FALLING };
enum beat_state { BEAT_STARTING, BEAT_NO_SIGNAL, BEAT_SEARCHING, BEAT_OK };
struct beat { double avg, threshold, last_beat; int beats; enum trend trend; };
void beat_init(struct beat *b);
int beat_sample(struct beat *b, double t, double v);
double beat_bpm(const struct beat *b, double now);
enum beat_state beat_state(const struct beat *b, double now);
const char *beat_state_name(enum beat_state s);
const char *trend_name(enum trend t);
#endif
