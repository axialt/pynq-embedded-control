#include "ui.h"

#include <stdio.h>
#include <string.h>

#include "drive.h"

#define X0     8
#define BAR_X0 8
#define BAR_X1 231
#define BAR_H  14

/* draws a text line only when it changed; padding erases the old text */
static void text(struct ui *ui, int line, FontxFile *fx, int x, int y, int width, const char *s,
                 uint16_t color) {
    char padded[32];
    snprintf(padded, sizeof padded, "%-*.*s", width, width, s);
    if (strcmp(padded, ui->shown[line]) == 0) return;
    strcpy(ui->shown[line], padded);
    displayDrawString(&ui->d, fx, (uint16_t)x, (uint16_t)y, (uint8_t *)padded, color);
}

void ui_init(struct ui *ui, const char *font16, const char *font32) {
    memset(ui->shown, 0, sizeof ui->shown);
    ui->bar[0] = ui->bar[1] = -1;
    display_init(&ui->d);
    displayFillScreen(&ui->d, RGB_BLACK);
    InitFontx(ui->fx16, font16, "");
    ui->big = font32 != NULL;
    if (ui->big) InitFontx(ui->fx32, font32, "");
    displaySetFontDirection(&ui->d, TEXT_DIRECTION0);
    displaySetFontFill(&ui->d, RGB_BLACK);
}

/* one block: name, big region, meaning, duty, bar. top = y of the block's first line */
static void block(struct ui *ui, int ch, int top, const struct ui_data *u) {
    char s[40];
    int r = u->region[ch], w;
    uint16_t col = r ? RGB_GREEN : RGB_YELLOW;
    int y1 = top + 62, x90 = BAR_X0 + (BAR_X1 - BAR_X0) * 90 / 100;

    text(ui, 1 + 4 * ch, ui->fx16, X0, top + 16, 26, ch ? "AMPLITUDE (A)" : "FREQUENCY (F)", RGB_WHITE);
    if (r) snprintf(s, sizeof s, "%c%d", ch ? 'A' : 'F', r);
    else snprintf(s, sizeof s, "--");
    text(ui, 2 + 4 * ch, ui->big ? ui->fx32 : ui->fx16, X0, top + 50, 2, s, col);
    if (!r) snprintf(s, sizeof s, "no command");
    else if (ch == 0) snprintf(s, sizeof s, "%.2f Hz", region_freq_hz(r));
    else snprintf(s, sizeof s, "%d %%", region_amp_pct(r));
    text(ui, 3 + 4 * ch, ui->fx16, X0 + 48, top + 34, 10, s, col);
    snprintf(s, sizeof s, "duty %4.1f%%", u->duty[ch]);
    text(ui, 4 + 4 * ch, ui->fx16, X0 + 48, top + 50, 11, s, RGB_CYAN);

    /* duty bar, red tick at the 90 % limit */
    w = (int)((BAR_X1 - BAR_X0) * u->duty[ch] / 100.0 + 0.5);
    if (w == ui->bar[ch]) return;
    ui->bar[ch] = w;
    displayDrawFillRect(&ui->d, BAR_X0, y1, BAR_X1, y1 + BAR_H, RGB_BLACK);
    displayDrawRect(&ui->d, BAR_X0, y1, BAR_X1, y1 + BAR_H, RGB_GRAY);
    if (w > 1) displayDrawFillRect(&ui->d, BAR_X0 + 1, y1 + 1, BAR_X0 + w - 1, y1 + BAR_H - 1, RGB_CYAN);
    displayDrawLine(&ui->d, x90, y1 - 3, x90, y1 + BAR_H + 3, RGB_RED);
}

void ui_update(struct ui *ui, const struct ui_data *u) {
    char s[40];
    text(ui, 0, ui->fx16, X0, 20, 26, u->status,
         strcmp(u->status, "LINK OK") == 0 ? RGB_GREEN : strcmp(u->status, "TEST SWEEP") == 0 ? RGB_CYAN : RGB_YELLOW);
    block(ui, 0, 28, u);
    block(ui, 1, 112, u);
    snprintf(s, sizeof s, "1kHz rx F%lu A%lu bad %lu", u->bytes[0] % 100000, u->bytes[1] % 100000,
             (u->rejected[0] + u->rejected[1]) % 10000);
    text(ui, 9, ui->fx16, X0, 222, 26, s, RGB_GRAY);
}

void ui_close(struct ui *ui) { display_destroy(&ui->d); }
