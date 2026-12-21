/*
 * ui.h - shows the crying volume on the PYNQ display (Section 1 requirement:
 * "display the currently measured crying volume as a percentage").
 *
 * The libpynq display functions END THE PROGRAM if anything is drawn outside
 * the 240 x 240 screen, so every coordinate here is clamped, and the module
 * is only used when the font file was found (see main.c).
 */
#ifndef UI_H
#define UI_H

#include <stdbool.h>
#include <libpynq.h>
#include "loudness.h"

typedef struct {
  double pct;          /* volume shown, percent                         */
  ld_state_t state;
  double baseline_v;   /* learned 100 % level, volts                    */
  double level_v;      /* current level, volts                          */
  ld_trend_t trend;
  double slope;        /* percent per second                            */
  bool saturated;
  unsigned long sent, dropped, overruns;
} ui_data_t;

#define UI_LINES 5

typedef struct {
  display_t d;
  FontxFile fx[2];
  char shown[UI_LINES][32]; /* what each text line currently shows        */
  int bar_px;               /* bar fill drawn last time (-1 = nothing)    */
  uint16_t bar_color;
} ui_t;

/* font_path must be readable (checked by the caller). */
void ui_init(ui_t *ui, const char *font_path);
void ui_update(ui_t *ui, const ui_data_t *data);
void ui_close(ui_t *ui);

#endif /* UI_H */
