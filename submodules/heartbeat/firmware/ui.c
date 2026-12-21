#include "ui.h"

#include <stdio.h>
#include <string.h>

#define X0      8
#define X1      231
#define WAVE_Y0 86             /* strip top and bottom */
#define WAVE_Y1 186

static uint16_t px(int v, int max) {
    if (v < 0) v = 0;
    if (v > max) v = max;
    return (uint16_t)v;
}

/* draws a text line only when it changed; padding erases the old text */
static void text(struct ui *ui, int line, FontxFile *fx, int x, int y, int width,
                 const char *s, uint16_t color) {
    char padded[32];
    snprintf(padded, sizeof padded, "%-*.*s", width, width, s);
    if (strcmp(padded, ui->shown[line]) == 0) return;
    strcpy(ui->shown[line], padded);
    displayDrawString(&ui->d, fx, px(x, 239), px(y, 239), (uint8_t *)padded, color);
}

void ui_init(struct ui *ui, const char *font16, const char *font32) {
    memset(ui->shown, 0, sizeof ui->shown);
    display_init(&ui->d);
    displayFillScreen(&ui->d, RGB_BLACK);
    InitFontx(ui->fx16, font16, "");
    ui->big = font32 != NULL;
    if (ui->big) InitFontx(ui->fx32, font32, "");
    displaySetFontDirection(&ui->d, TEXT_DIRECTION0);
    displaySetFontFill(&ui->d, RGB_BLACK);
}

void ui_update(struct ui *ui, const struct ui_data *u) {
    char s[48];
    uint16_t color = u->ok ? RGB_GREEN : RGB_YELLOW;
    int i, lastx = -1, lasty = -1;
    float lo = u->vmin, hi = u->vmax;

    snprintf(s, sizeof s, "HEARTBEAT  %s", u->state);
    text(ui, 0, ui->fx16, X0, 22, 26, s, RGB_WHITE);

    if (u->ok) snprintf(s, sizeof s, "%3.0f", u->bpm);
    else snprintf(s, sizeof s, " --");
    if (ui->big) text(ui, 1, ui->fx32, X0, 72, 3, s, color);
    else text(ui, 1, ui->fx16, X0, 72, 3, s, color);
    snprintf(s, sizeof s, "BPM %s", u->trend);
    text(ui, 2, ui->fx16, X0 + 56, 66, 12, s, color);

    /* the strip: signal in cyan, threshold in grey, a red tick per beat */
    displayDrawFillRect(&ui->d, X0, WAVE_Y0, X1, WAVE_Y1, RGB_BLACK);
    displayDrawRect(&ui->d, X0, WAVE_Y0, X1, WAVE_Y1, RGB_GRAY);
    if (hi - lo < 0.05f) hi = lo + 0.05f;
    lo -= (hi - lo) * 0.05f;
    hi += (hi - lo) * 0.05f;
    {
        int ty = WAVE_Y1 - (int)((u->threshold - lo) / (hi - lo) * (WAVE_Y1 - WAVE_Y0));
        if (ty > WAVE_Y0 && ty < WAVE_Y1)
            displayDrawLine(&ui->d, X0 + 1, px(ty, 239), X1 - 1, px(ty, 239), RGB_GRAY);
    }
    for (i = 0; i < UI_WAVE; i++) {
        int x = X0 + 1 + i * (X1 - X0 - 2) / UI_WAVE;
        int y = WAVE_Y1 - (int)((u->wave[i] - lo) / (hi - lo) * (WAVE_Y1 - WAVE_Y0));
        if (y < WAVE_Y0 + 1) y = WAVE_Y0 + 1;
        if (y > WAVE_Y1 - 1) y = WAVE_Y1 - 1;
        if (lastx >= 0 && x != lastx)
            displayDrawLine(&ui->d, px(lastx, 239), px(lasty, 239), px(x, 239), px(y, 239), RGB_CYAN);
        if (u->beat[i])
            displayDrawLine(&ui->d, px(x, 239), WAVE_Y1 - 10, px(x, 239), WAVE_Y1 - 1, RGB_RED);
        lastx = x;
        lasty = y;
    }

    snprintf(s, sizeof s, "%.2f-%.2fV  1.5s  tx %lu", u->vmin, u->vmax, u->sent % 100000);
    text(ui, 3, ui->fx16, X0, 206, 26, s, RGB_CYAN);
}

void ui_clear(struct ui *ui) {
    memset(ui->shown, 0, sizeof ui->shown);
    displayFillScreen(&ui->d, RGB_BLACK);
}

/* R-R plot: axes with their scale, one vertical line per pixel column from the shortest to
 * the longest interval that falls in it, so drawing costs the same however long the run. */
#define RR_X0 44
#define RR_X1 231
#define RR_Y0 40
#define RR_Y1 196

static int round_up(float v, int step) { return ((int)(v / step) + 1) * step; }

void ui_rr(struct ui *ui, const float *t, const float *rr, int n) {
    char s[32];
    float tmax = 60, lo = 1e9f, hi = 0;
    int i, x, lo_ms, hi_ms, t_end, w = RR_X1 - RR_X0;
    short cmin[RR_X1 - RR_X0 + 1], cmax[RR_X1 - RR_X0 + 1];

    for (i = 0; i < n; i++) {
        if (rr[i] < lo) lo = rr[i];
        if (rr[i] > hi) hi = rr[i];
        if (t[i] > tmax) tmax = t[i];
    }
    if (n == 0) lo = 200, hi = 1000;
    lo_ms = (int)(lo / 100) * 100;
    hi_ms = round_up(hi, 100);
    t_end = round_up(tmax, 60);

    snprintf(s, sizeof s, "R-R INTERVAL  %d beats", n);
    text(ui, 0, ui->fx16, X0, 20, 26, s, RGB_WHITE);
    displayDrawFillRect(&ui->d, 0, RR_Y0 - 18, 239, 239, RGB_BLACK);
    memset(ui->shown + 1, 0, sizeof ui->shown - sizeof ui->shown[0]);
    text(ui, 1, ui->fx16, 4, RR_Y0 - 2, 5, "ms", RGB_GRAY);
    snprintf(s, sizeof s, "%4d", hi_ms);
    displayDrawString(&ui->d, ui->fx16, 4, RR_Y0 + 14, (uint8_t *)s, RGB_GRAY);
    snprintf(s, sizeof s, "%4d", lo_ms);
    displayDrawString(&ui->d, ui->fx16, 4, RR_Y1, (uint8_t *)s, RGB_GRAY);
    displayDrawString(&ui->d, ui->fx16, RR_X0 - 4, RR_Y1 + 18, (uint8_t *)"0", RGB_GRAY);
    snprintf(s, sizeof s, "%ds", t_end);
    displayDrawString(&ui->d, ui->fx16, (uint16_t)(RR_X1 - 8 * (int)strlen(s)), RR_Y1 + 18, (uint8_t *)s, RGB_GRAY);
    displayDrawString(&ui->d, ui->fx16, 92, RR_Y1 + 18, (uint8_t *)"time", RGB_GRAY);
    displayDrawLine(&ui->d, RR_X0, RR_Y0, RR_X0, RR_Y1, RGB_GRAY);
    displayDrawLine(&ui->d, RR_X0, RR_Y1, RR_X1, RR_Y1, RGB_GRAY);
    for (i = 1; i < 4; i++) {          /* light grid: quarters of both axes */
        int gx = RR_X0 + w * i / 4, gy = RR_Y1 - (RR_Y1 - RR_Y0) * i / 4;
        displayDrawLine(&ui->d, (uint16_t)gx, RR_Y1 - 3, (uint16_t)gx, RR_Y1, RGB_GRAY);
        displayDrawLine(&ui->d, RR_X0, (uint16_t)gy, RR_X0 + 3, (uint16_t)gy, RGB_GRAY);
    }

    for (x = 0; x <= w; x++) cmin[x] = 9999, cmax[x] = -1;
    for (i = 0; i < n; i++) {
        int y = RR_Y1 - (int)((rr[i] - lo_ms) / (float)(hi_ms - lo_ms) * (RR_Y1 - RR_Y0));
        x = (int)(t[i] / t_end * w);
        if (x < 0 || x > w) continue;
        if (y < RR_Y0) y = RR_Y0;
        if (y > RR_Y1 - 1) y = RR_Y1 - 1;
        if (y < cmin[x]) cmin[x] = (short)y;
        if (y > cmax[x]) cmax[x] = (short)y;
    }
    for (x = 1; x <= w; x++)
        if (cmax[x] >= 0)
            displayDrawLine(&ui->d, (uint16_t)(RR_X0 + x), (uint16_t)cmin[x], (uint16_t)(RR_X0 + x),
                            (uint16_t)cmax[x], RGB_GREEN);
}

void ui_close(struct ui *ui) { display_destroy(&ui->d); }
