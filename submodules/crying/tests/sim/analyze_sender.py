#!/usr/bin/env python3
"""Checks the bytes the sender wrote in the 14 s 'baby' scenario against the
design document: format, 10..100 range, a fresh value at least every 100 ms
(except the deliberate silence after the microphone was unplugged), and that
the values follow the scripted baby.

usage: analyze_sender.py UART_LOG [UI_LOG]
"""
import re
import sys

fails = 0


def check(ok, text):
    global fails
    print(("PASS  " if ok else "FAIL  ") + text)
    if not ok:
        fails += 1


rows = [tuple(map(float, l.split())) for l in open(sys.argv[1]) if l.strip()]
msgs, cur, bad = [], "", 0
for t, b in rows:
    c = chr(int(b))
    if c == "\n":
        if re.fullmatch(r"(\d{2}\.\d{5}|100\.00000)", cur):
            msgs.append((t, float(cur)))
        else:
            bad += 1
        cur = ""
    else:
        cur += c

times = [m[0] for m in msgs]
vals = [m[1] for m in msgs]
check(len(msgs) > 150 and bad == 0, f"{len(msgs)} messages, all in the form 87.50000 ({bad} malformed)")
check(all(10.0 <= v <= 100.0 for v in vals), f"every value is inside 10..100 (min {min(vals):.2f}, max {max(vals):.2f})")
check(all(len(l) in (8, 9) for l in [f"{v:.5f}" for v in vals]), "values have exactly 5 decimals")
check(not [t for t in times if t < 1.0], "nothing sent before the baby starts (1.0 s)")
# The baseline must be confirmed over 500 ms (spike protection), plus about 100 ms
# of median lag, so a baby that starts after the program needs about 0.6 s.
check(times and 1.4 <= times[0] <= 1.8, f"first message {times[0]-1.0:.2f} s after the baby starts (about 0.6 s: 500 ms confirmation + median lag)")

gaps = [(times[i], (times[i + 1] - times[i]) * 1000) for i in range(len(times) - 1)]
long_gaps = [(t, g) for t, g in gaps if g > 100]
normal = [g for _, g in gaps if g <= 100]
check(len(long_gaps) == 1 and 9.0 <= long_gaps[0][0] <= 11.2 and 800 <= long_gaps[0][1] <= 1700,
      f"exactly one silence over 100 ms, caused by the unplugged microphone: {[(round(a, 2), round(b)) for a, b in long_gaps]}")
check(max(normal) <= 100 and sum(normal) / len(normal) < 55,
      f"otherwise a fresh value every {sum(normal)/len(normal):.1f} ms on average, worst {max(normal):.1f} ms (limit 100)")
check(not [t for t in times if 9.8 < t < 10.55], "no values while the microphone is unplugged and the module is in FAULT")

plateau = [v for t, v in msgs if 1.4 <= t <= 3.9]
check(plateau and min(plateau) >= 99.0, f"baby at maximum: values {min(plateau):.1f}..{max(plateau):.1f} (expected 100)")


def ramp(t):
    return 100 * (0.55 - (t - 4.0) / 4.0 * 0.495) / 0.55


track = [(t, v) for t, v in msgs if 5.6 <= t <= 8.0]
worst = max(abs(v - ramp(t)) for t, v in track)
check(worst <= 6.0, f"calming baby is followed within {worst:.1f} points (the median adds about 100 ms of lag)")

blips = [t for t, v in msgs if 5.0 <= t <= 5.4 and abs(v - ramp(t)) > 6.0]
check(len(blips) <= 3, f"the 100 ms spike disturbed at most 3 values ({len(blips)}), none later")
check(not [t for t, v in msgs if 5.5 <= t <= 8.0 and abs(v - ramp(t)) > 6.0], "after the spike the values are back on the ramp")

after = [(t, v) for t, v in msgs if t > 10.5]
check(after and 10.65 <= after[0][0] <= 11.3 and 53.0 <= after[0][1] <= 56.0,
      f"first value after reconnecting: {after[0][1]:.1f} % at {after[0][0]:.2f} s (expected about 54.5)")
check(all(53.5 <= v <= 55.5 for t, v in after if t > 11.3),
      "values after recovery use the OLD baseline: 0.30 V / 0.55 V = 54.5 %")

if len(sys.argv) > 2:
    ui = [l.rstrip("\n") for l in open(sys.argv[2])]
    texts = [l for l in ui if " text " in l]
    check(any("CRYING VOLUME" in l for l in texts), "display shows the title")
    last_value = [l for l in texts if re.search(r"\|\d+\.\d %", l)]
    check(last_value and "54." in last_value[-1], f"display's last volume: {last_value[-1].split('|')[1].strip() if last_value else 'none'}")
    check(any("STATE FAULT" in l for l in texts) and any("STATE OK" in l for l in texts),
          "display showed OK and FAULT states")
    check(len(ui) < 14 * 5 * 6, f"display redraws only what changed ({len(ui)} draw calls in 14 s)")

print("\n%s (%d failed)" % ("ALL CHECKS PASSED" if not fails else "SOME CHECKS FAILED", fails))
sys.exit(1 if fails else 0)
