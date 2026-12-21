// Faithful copies of the three boards' 240x240 LCD screens (libpynq ILGH16XB 8x16 / ILGH32XB 16x32 fonts).
// g: 2D context with 1 unit = 1 LCD pixel. y of displayDrawString is the BOTTOM of the text (textBaseline "bottom"),
// same approach as drawLcd() in heartbeat.src.html. RGB565 constants from libpynq display.h.
const LCD = { RED: "#ff0000", GREEN: "#00ff00", GRAY: "#8c8a8c", YELLOW: "#ffff00", CYAN: "#00ffff", PURPLE: "#ff00ff", WHITE: "#ffffff" };

function lcdClear(g) { g.fillStyle = "#000"; g.fillRect(0, 0, 240, 240); g.textBaseline = "bottom"; }
function lcdText(g, x, y, s, col, big) {
  g.font = big ? "bold 32px monospace" : "bold 16px monospace"; g.fillStyle = col; g.fillText(s, x, y);
}
function lcdNum(v, fallback) { return typeof v === "number" && isFinite(v) ? v : fallback; }
function lcdFix(v, n) { return typeof v === "number" && isFinite(v) ? v.toFixed(n) : "-"; }

// crying/firmware/ui.c (ui_update). d fields: pct, state, trend, level (V now; falls back to volts), baseline (V),
// sent, saturated, dropped, overruns. state/trend are strings (OK, HOLD, FAULT, STARTING / RISING, STABLE, FALLING, --).
function drawCryingLcd(g, d) {
  lcdClear(g);
  const st = d.state || "STARTING", live = st === "OK" || st === "HOLD";
  let col = st === "OK" ? LCD.GREEN : st === "HOLD" ? LCD.YELLOW : st === "FAULT" ? LCD.RED : LCD.GRAY;
  if (d.saturated) col = LCD.PURPLE;
  const line = (y, s, c) => lcdText(g, 8, y, s.slice(0, 26), c);   // 26 chars max, x = MARGIN
  line(26, "CRYING VOLUME", LCD.WHITE);
  const trend = !d.trend || d.trend === "--" || d.trend === "UNKNOWN" ? "" : d.trend;
  line(56, live ? lcdFix(d.pct, 1) + " %  " + trend : "-- %", col);
  let fill = 0;
  if (live) fill = Math.floor(Math.max(0, Math.min(1, lcdNum(d.pct, 0) / 100)) * 224 + 0.5);   // BAR_W = 224
  g.fillStyle = LCD.GRAY; g.fillRect(8, 84, 224, 29);                  // bar x 8..231, y 84..112
  if (fill > 0) { g.fillStyle = col; g.fillRect(8, 84, fill, 29); }
  line(136, "STATE " + st + (d.saturated ? " ADC FULL" : ""), col);
  const lv = d.level !== undefined ? d.level : d.volts;
  line(166, "base " + lcdFix(d.baseline, 3) + "V now " + lcdFix(lv, 3) + "V", LCD.WHITE);
  line(196, "tx " + (lcdNum(d.sent, 0) % 100000) + " drop " + (lcdNum(d.dropped, 0) % 1000) + " slow " + (lcdNum(d.overruns, 0) % 1000), LCD.CYAN);
}

// decision-making/firmware/decision_making.c draw_screen(). d fields: mode, result, error, F, A, stress (<0 invalid),
// level (stress_to_level, 0 = none), bpm, cry (-100 = no reading), moves, panics, seconds, demo, cryWarning (bool:
// cry_invalid_count >= MAX_INVALID). Unused: tryingF, tryingA, pathLen.
// BPM range per level is computed here like the C code: stress_to_level^-1 = 10 + (K-1)*90/8, T_BETTER = 90/16.
function drawDecisionLcd(g, d) {
  lcdClear(g);
  const line = (n, s, c) => lcdText(g, 2, n * 16 + 15, s, c);   // draw_line: row n, x = 2, y = n*16+15
  const W = LCD.WHITE, GAP = 90 / 8, TB = GAP / 2;
  const level = lcdNum(d.level, 0), stress = lcdNum(d.stress, -1);
  const mode = d.mode || "", haveBpm = lcdNum(d.bpm, -100) > -99, haveCry = lcdNum(d.cry, -100) > -99;
  line(0, d.demo ? "DECISION MAKING  DEMO" : "DECISION MAKING", W);
  line(2, "STATUS  " + mode, mode === "DONE" ? LCD.GREEN : mode === "ERROR" ? LCD.RED : LCD.YELLOW);
  line(3, "LAST    " + (d.result || ""), W);
  line(5, "CELL    F" + (d.F | 0) + " A" + (d.A | 0) + "   K" + (level > 0 ? level : "-"), W);
  line(6, stress >= 0 ? "STRESS  " + stress.toFixed(1) + " %" : "STRESS  no reading", W);
  line(7, haveBpm ? "HEART   " + Math.round(d.bpm) + " BPM" : "HEART   no reading", W);
  if (level > 0) {
    const ls = 10 + (level - 1) * GAP;
    const low = Math.max(60, Math.floor(2 * (ls - TB) + 40.5)), high = Math.min(240, Math.floor(2 * (ls + TB) + 40.5));
    line(8, "  K" + level + " range " + low + "-" + high + " BPM", W);
  }
  if (haveCry) line(9, "CRYING  " + Math.round(d.cry) + " %" + (d.cry >= 95 ? "  saturated" : ""), W);
  else line(9, "CRYING  no reading", W);
  line(11, "MOVES " + (d.moves | 0) + "  PANICS " + (d.panics | 0), W);
  const sec = Math.max(0, Math.floor(lcdNum(d.seconds, 0)));
  line(12, "TIME    " + String(Math.floor(sec / 60)).padStart(2, "0") + ":" + String(sec % 60).padStart(2, "0"), W);
  if (mode === "ERROR") line(13, "ERROR " + (d.error || ""), LCD.RED);
  else if (d.cryWarning) line(13, "WARNING crying fault", LCD.RED);
}

// motor-driver/firmware/ui.c (ui_update + block). d fields: status, region [F, A], duty [F%, A%], bytes [F, A], rejected [F, A].
// Region -> Hz / % tables copied from drive.c (FREQ, 20 * region).
function drawMotorLcd(g, d) {
  lcdClear(g);
  const FREQ = [0, 0.20, 0.35, 0.50, 0.65, 0.70], X0 = 8, X1 = 231;
  const status = d.status || "";
  lcdText(g, X0, 20, status, status === "LINK OK" ? LCD.GREEN : status === "TEST SWEEP" ? LCD.CYAN : LCD.YELLOW);
  for (let ch = 0; ch < 2; ch++) {
    const top = ch ? 112 : 28, r = (d.region && d.region[ch]) | 0, duty = lcdNum(d.duty && d.duty[ch], 0);
    const col = r ? LCD.GREEN : LCD.YELLOW, y1 = top + 62, x90 = X0 + Math.floor((X1 - X0) * 90 / 100);
    lcdText(g, X0, top + 16, ch ? "AMPLITUDE (A)" : "FREQUENCY (F)", LCD.WHITE);
    lcdText(g, X0, top + 50, r ? (ch ? "A" : "F") + r : "--", col, true);
    const meaning = !r ? "no command" : ch === 0 ? (r >= 1 && r <= 5 ? FREQ[r] : 0).toFixed(2) + " Hz" : (r >= 1 && r <= 5 ? 20 * r : 0) + " %";
    lcdText(g, X0 + 48, top + 34, meaning, col);
    lcdText(g, X0 + 48, top + 50, "duty " + duty.toFixed(1).padStart(4) + "%", LCD.CYAN);
    const w = Math.floor((X1 - X0) * duty / 100 + 0.5);
    g.fillStyle = "#000"; g.fillRect(X0, y1, X1 - X0 + 1, 15);
    g.strokeStyle = LCD.GRAY; g.lineWidth = 1; g.strokeRect(X0 + 0.5, y1 + 0.5, X1 - X0, 14);
    if (w > 1) { g.fillStyle = LCD.CYAN; g.fillRect(X0 + 1, y1 + 1, w - 1, 13); }
    g.strokeStyle = LCD.RED; g.beginPath(); g.moveTo(x90 + 0.5, y1 - 3); g.lineTo(x90 + 0.5, y1 + 18); g.stroke();
  }
  const b = d.bytes || [0, 0], rj = d.rejected || [0, 0];
  lcdText(g, X0, 222, ("1kHz rx F" + (lcdNum(b[0], 0) % 100000) + " A" + (lcdNum(b[1], 0) % 100000) + " bad " + ((lcdNum(rj[0], 0) + lcdNum(rj[1], 0)) % 10000)).slice(0, 26), LCD.GRAY);
}
