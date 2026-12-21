#include "volume_link.h"
#include <math.h>
#include <stdio.h>

int vl_format(char *buf, size_t size, double pct) {
  if (!isfinite(pct) || size < VL_MAX_MSG + 1) return -1;
  if (pct < VL_MIN_PCT) pct = VL_MIN_PCT;
  if (pct > VL_MAX_PCT) pct = VL_MAX_PCT;
  /* percent in hundred-thousandths: 100.0 -> 10 000 000 (fits in 32 bits) */
  uint32_t scaled = (uint32_t)(pct * 100000.0 + 0.5);
  unsigned whole = (unsigned)(scaled / 100000u);
  unsigned frac = (unsigned)(scaled % 100000u);
  int n = snprintf(buf, size, "%u.%05u\n", whole, frac);
  if (n < 0 || (size_t)n >= size) return -1;
  return n;
}

bool vl_parse(const char *s, size_t len, double *pct_out) {
  /* "dd.ddddd" or "ddd.ddddd": 8 or 9 characters */
  if (len != 8 && len != 9) return false;
  size_t dot = len - 6; /* position of '.', 5 digits follow */
  if (s[dot] != '.') return false;
  if (s[0] == '0') return false; /* the sender never writes leading zeros */

  uint32_t whole = 0, frac = 0;
  for (size_t i = 0; i < len; i++) {
    if (i == dot) continue;
    if (s[i] < '0' || s[i] > '9') return false;
    uint32_t d = (uint32_t)(s[i] - '0');
    if (i < dot) whole = whole * 10u + d;
    else frac = frac * 10u + d;
  }
  uint32_t scaled = whole * 100000u + frac;
  if (scaled < 1000000u || scaled > 10000000u) return false; /* 10 .. 100 % */
  *pct_out = (double)scaled / 100000.0;
  return true;
}

void vl_rx_init(vl_rx_t *rx) {
  rx->len = 0;
  rx->overflow = false;
  rx->bad_lines = 0;
}

bool vl_rx_byte(vl_rx_t *rx, uint8_t byte, double *pct_out) {
  if (byte == '\r') return false; /* ignore, some terminals add it */
  if (byte != '\n') {
    if (rx->len < sizeof(rx->line)) {
      rx->line[rx->len++] = (char)byte;
    } else {
      rx->overflow = true; /* too long to be valid: wait for the newline */
    }
    return false;
  }
  /* end of line: decide, then start a fresh line */
  bool ok = !rx->overflow && rx->len > 0 &&
            vl_parse(rx->line, rx->len, pct_out);
  if (!ok) rx->bad_lines++;
  rx->len = 0;
  rx->overflow = false;
  return ok;
}
