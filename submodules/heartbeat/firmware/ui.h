/*
 * ui.h - the heartbeat screen: BPM, trend, the last 1.5 s of the sensor
 * signal with the threshold and the detected beats, and a status line.
 *
 * libpynq ends the program when something is drawn outside 240 x 240, and it
 * takes y as the bottom of a text line but checks it as if it were the top.
 * So text y stays between the font height and 240 - font height.
 */
#ifndef UI_H
#define UI_H

#include <libpynq.h>

#define UI_WAVE 300            /* points in the strip: 1.5 s, one per 5 ms */
#define UI_RR_MAX 4000         /* beats kept for the R-R plot: a 10 min run at 240 BPM is 2400 */

struct ui_data {
    double bpm;                /* 0: none */
    const char *trend;
    const char *state;
    int ok;                    /* BPM valid */
    float wave[UI_WAVE];       /* oldest first, volts */
    unsigned char beat[UI_WAVE];
    float threshold;
    float vmin, vmax;          /* of the strip */
    unsigned long sent;
};

struct ui {
    display_t d;
    FontxFile fx16[2], fx32[2];
    int big;                   /* the 32 px font was found */
    char shown[4][32];
};

void ui_init(struct ui *ui, const char *font16, const char *font32);
void ui_clear(struct ui *ui);   /* before switching between the two views */
void ui_update(struct ui *ui, const struct ui_data *u);
/* the R-R interval of every beat since the run started, against time: t in s, rr in ms */
void ui_rr(struct ui *ui, const float *t, const float *rr, int n);
void ui_close(struct ui *ui);

#endif
