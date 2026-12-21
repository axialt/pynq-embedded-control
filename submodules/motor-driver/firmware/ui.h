/* ui.h - the motor screen: for F and A, the command (region), what it means for the
 * cradle, and the duty cycle applied, as a number and a bar with the 90 % limit marked. */
#ifndef UI_H
#define UI_H

#include <libpynq.h>

struct ui_data {
    const char *status;            /* LINK OK, NO LINK YET, LINK LOST, TEST SWEEP */
    int region[2];                 /* F, A: 0 = none yet */
    double duty[2];                /* applied, percent */
    unsigned long bytes[2], rejected[2];
};

struct ui {
    display_t d;
    FontxFile fx16[2], fx32[2];
    int big;
    char shown[10][32];
    int bar[2];                    /* bar width drawn last, to redraw only on change */
};

void ui_init(struct ui *ui, const char *font16, const char *font32);
void ui_update(struct ui *ui, const struct ui_data *u);
void ui_close(struct ui *ui);

#endif
