#include "ui.h"
#include <stdio.h>
#include <string.h>

/* Layout for the 240 x 240 screen and the 8 x 16 pixel font (ILGH16XB).
 * Text y is kept between 26 and 206, so it is on screen whether libpynq
 * treats y as the top or as the bottom of a text row. */
#define MARGIN   8
#define BAR_X1   MARGIN
#define BAR_X2   (DISPLAY_WIDTH - 1 - MARGIN) /* 231 */
#define BAR_Y1   84
#define BAR_Y2   112
#define BAR_W    (BAR_X2 - BAR_X1 + 1)
#define CHARS    26 /* 26 * 8 px = 208 px, fits between the margins */

static const int line_y[UI_LINES] = {26, 56, 136, 166, 196};

static uint16_t clamp_px(int v, int max) {
  if (v < 0) v = 0;
  if (v > max) v = max;
  return (uint16_t)v;
}

/* Draws one text line only when its text changed. The text is padded with
 * spaces, so it also erases whatever was there before. */
static void draw_line(ui_t *ui, int idx, const char *text, uint16_t color) {
  char padded[32];
  snprintf(padded, sizeof padded, "%-*.*s", CHARS, CHARS, text);
  if (strcmp(padded, ui->shown[idx]) == 0) return;
  strcpy(ui->shown[idx], padded);
  displayDrawString(&ui->d, ui->fx, clamp_px(MARGIN, DISPLAY_WIDTH - 1),
                    clamp_px(line_y[idx], DISPLAY_HEIGHT - 1),
                    (uint8_t *)padded, color);
}

static void draw_bar(ui_t *ui, int fill_px, uint16_t color) {
  if (fill_px == ui->bar_px && color == ui->bar_color) return;
  ui->bar_px = fill_px;
  ui->bar_color = color;
  displayDrawFillRect(&ui->d, clamp_px(BAR_X1, DISPLAY_WIDTH - 1),
                      clamp_px(BAR_Y1, DISPLAY_HEIGHT - 1),
                      clamp_px(BAR_X2, DISPLAY_WIDTH - 1),
                      clamp_px(BAR_Y2, DISPLAY_HEIGHT - 1), RGB_GRAY);
  if (fill_px > 0) {
    displayDrawFillRect(&ui->d, clamp_px(BAR_X1, DISPLAY_WIDTH - 1),
                        clamp_px(BAR_Y1, DISPLAY_HEIGHT - 1),
                        clamp_px(BAR_X1 + fill_px - 1, DISPLAY_WIDTH - 1),
                        clamp_px(BAR_Y2, DISPLAY_HEIGHT - 1), color);
  }
}

void ui_init(ui_t *ui, const char *font_path) {
  memset(ui->shown, 0, sizeof ui->shown);
  ui->bar_px = -1;
  ui->bar_color = RGB_BLACK;
  display_init(&ui->d);
  displayFillScreen(&ui->d, RGB_BLACK);
  InitFontx(ui->fx, font_path, "");
  displaySetFontDirection(&ui->d, TEXT_DIRECTION0);
  displaySetFontFill(&ui->d, RGB_BLACK); /* text carries its own background */
}

void ui_update(ui_t *ui, const ui_data_t *u) {
  uint16_t color = RGB_GRAY;
  switch (u->state) {
    case LD_OK:       color = RGB_GREEN;  break;
    case LD_HOLD:     color = RGB_YELLOW; break;
    case LD_FAULT:    color = RGB_RED;    break;
    case LD_STARTING: color = RGB_GRAY;   break;
  }
  if (u->saturated) color = RGB_PURPLE;

  char text[48];
  draw_line(ui, 0, "CRYING VOLUME", RGB_WHITE);

  if (u->state == LD_OK || u->state == LD_HOLD) {
    snprintf(text, sizeof text, "%.1f %%  %s", u->pct,
             u->trend == LD_TREND_UNKNOWN ? "" : ld_trend_name(u->trend));
  } else {
    snprintf(text, sizeof text, "-- %%");
  }
  draw_line(ui, 1, text, color);

  int fill = 0;
  if (u->state == LD_OK || u->state == LD_HOLD) {
    double f = u->pct / 100.0;
    if (f < 0.0) f = 0.0;
    if (f > 1.0) f = 1.0;
    fill = (int)(f * BAR_W + 0.5);
  }
  draw_bar(ui, fill, color);

  snprintf(text, sizeof text, "STATE %s%s", ld_state_name(u->state),
           u->saturated ? " ADC FULL" : "");
  draw_line(ui, 2, text, color);

  snprintf(text, sizeof text, "base %.3fV now %.3fV", u->baseline_v, u->level_v);
  draw_line(ui, 3, text, RGB_WHITE);

  snprintf(text, sizeof text, "tx %lu drop %lu slow %lu", u->sent % 100000,
           u->dropped % 1000, u->overruns % 1000);
  draw_line(ui, 4, text, RGB_CYAN);
}

void ui_close(ui_t *ui) { display_destroy(&ui->d); }
