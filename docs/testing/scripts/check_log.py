#!/usr/bin/env python3
"""Read a log saved from one of our boards and print the numbers for the result sheet.

    python3 docs/testing/scripts/check_log.py heartbeat LOG --set-bpm 120 [--skip 10]
    python3 docs/testing/scripts/check_log.py crying    LOG --set-pct 50  [--skip 5]
    python3 docs/testing/scripts/check_log.py crying    LOG --quiet       [--skip 5]
    python3 docs/testing/scripts/check_log.py motor     LOG [--sweep]
    python3 docs/testing/scripts/check_log.py decision  LOG [--csv run1.csv] [--plot run1.png] [--hr-delay]
    python3 docs/testing/scripts/check_log.py crying    LOG --list      (every second, to pick --skip/--to)

Every board prints one status line per second, so "second N" below is the N-th status line
(counted from 0). --skip S ignores the first S seconds (the program starting up, or the
setup still changing); --to T ignores everything after second T. Use them to cut one
setting out of a longer log.

The last line is PASS or FAIL against the pass criterion of the procedure in docs/testing/.
The script only reads: you copy its numbers into the result sheet yourself.
Only the Python standard library is needed (matplotlib only for --plot).
"""
import argparse
import re
import statistics
import sys

# ---------------------------------------------------------------- the log lines

HEARTBEAT = re.compile(
    r"^(STARTING|NO SIGNAL|SEARCHING|OK|\?)\s+bpm\s+(-?[\d.]+)\s+(\S+)\s+\|\s+signal\s+"
    r"(-?[\d.]+)\.\.(-?[\d.]+) V threshold (-?[\d.]+) \| sent (\d+) dropped (\d+) late (\d+)")
CRYING = re.compile(
    r"^state=(\S+)\s+pct=\s*(-?[\d.]+) \| rms=(-?[\d.]+)V baseline=(-?[\d.]+)V \| "
    r"raw (-?[\d.]+)\.\.(-?[\d.]+)V( SATURATED: lower the gain)? \| "
    r"sent=(\d+) dropped=(\d+) slow=(\d+)(?: \| trend=(\S+) ([-+]?[\d.]+)%/s)?")
MOTOR = re.compile(
    r"^(TEST SWEEP|NO LINK YET|LINK LOST, HOLDING|LINK OK)\s+F(\d)\s+([\d.]+)%\s+A(\d)\s+([\d.]+)%"
    r"\s+\|\s+bytes F (\d+) A (\d+) rejected (\d+)")
DECISION = re.compile(
    r"^\[(\d+):(\d\d)\]\s+F(\d) A(\d)\s+K(\d|-)\s+stress\s+([\d.]+|---)\s*%?\s+"
    r"heart\s+(\d+ BPM|---)\s+crying\s+(\d+ %|---)\s+(.+?)\s+last\s+(\S+)\s+moves\s+(\d+)\s+panics\s+(\d+)"
    r"(?:\s+(ERROR: .*|WARNING: .*))?\s*$")
DONE = re.compile(r"^DONE: K1 reached at F1 A1 after (\d+) moves and (\d+) panics, time (\d+):(\d\d)")
DECISION_MODE = re.compile(r"^Decision Making: (.*)$")

MOTOR_DUTY = {0: 0.0, 1: 5.0, 2: 20.0, 3: 40.0, 4: 60.0, 5: 80.0}   # drive.c
MOTOR_LIMIT = 85.0                                                   # drive.h, software cap
SWEEP = [1, 2, 3, 4, 5, 4, 3, 2]                                     # drive.c sweep_region


def read_lines(path, pattern):
    """The status lines that match, in order, and how many lines did not."""
    rows, other = [], 0
    with open(path, errors="replace") as f:
        for line in f:
            line = line.rstrip("\r\n")
            m = pattern.match(line.strip())
            if m:
                rows.append(m)
            elif line.strip():
                other += 1
    return rows, other


def list_seconds(rows, show):
    """--list: one line per second, to find where a setting starts and ends in a long log."""
    for i, m in enumerate(rows):
        print(f"second {i:4d}: {show(m)}")
    print("use --skip FIRST --to LAST to check one part")
    return 0


def window(rows, args):
    end = args.to + 1 if args.to is not None else len(rows)
    return rows[args.skip:end]


def verdict(ok, why):
    print()
    print(("PASS" if ok else "FAIL") + ": " + why)
    return 0 if ok else 1


def no_lines(path, what):
    print(f"{path}: no {what} status lines found. Is it the right module, or did the program stop at once?")
    return 2


# ---------------------------------------------------------------- heartbeat

def check_heartbeat(args):
    rows, _ = read_lines(args.log, HEARTBEAT)
    if not rows:
        return no_lines(args.log, "heartbeat")
    if args.list:
        return list_seconds(rows, lambda m: f"{m.group(1):9s} bpm {m.group(2):>6s} {m.group(3):7s} signal {m.group(4)}..{m.group(5)} V")
    w = window(rows, args)
    if not w:
        print(f"only {len(rows)} seconds in the log: lower --skip")
        return 2
    states = [m.group(1) for m in w]
    bpms = [float(m.group(2)) for m in w if m.group(1) == "OK"]
    lows = [float(m.group(4)) for m in w if float(m.group(4)) < 8]
    highs = [float(m.group(5)) for m in w if float(m.group(5)) > -8]
    last = rows[-1]
    print(f"log: {args.log}, {len(rows)} seconds, used seconds {args.skip} to {args.skip + len(w) - 1}")
    print(f"states seen: {dict((s, states.count(s)) for s in sorted(set(states)))}")
    print(f"trend seen: {sorted(set(m.group(3) for m in w))}")
    if lows and highs:
        print(f"signal at A1: lowest {min(lows):.3f} V, highest {max(highs):.3f} V, "
              f"pulse about {statistics.median(highs) - statistics.median(lows):.3f} V (median high - median low)")
    print(f"final counters: sent {last.group(7)}, dropped {last.group(8)}, late {last.group(9)}")
    if not bpms:
        return verdict(False, "no BPM in the window (state never OK)")
    mean = statistics.mean(bpms)
    print(f"BPM: mean {mean:.1f}, min {min(bpms):.1f}, max {max(bpms):.1f}, over {len(bpms)} seconds")
    if args.set_bpm is None:
        print("(give --set-bpm N, the setup's BPM, for the error and PASS/FAIL)")
        return 0
    err = mean - args.set_bpm
    inside = sum(1 for b in bpms if abs(b - args.set_bpm) <= args.tol)
    print(f"set {args.set_bpm:g} BPM: error of the mean {err:+.1f} BPM, "
          f"{inside} of {len(w)} seconds within ±{args.tol:g} BPM ({100 * inside / len(w):.0f} %)")
    settle = None
    for i in range(len(rows)):
        if all(m.group(1) == "OK" and abs(float(m.group(2)) - args.set_bpm) <= args.tol for m in rows[i:]):
            settle = i
            break
    print("settle: " + (f"every reading from second {settle} on is within ±{args.tol:g} BPM"
                        if settle is not None else "the last reading is not within tolerance"))
    bad = [s for s in states if s != "OK"]
    if bad:
        return verdict(False, f"{len(bad)} seconds without a BPM ({', '.join(sorted(set(bad)))}) after the skip")
    return verdict(abs(err) <= args.tol, f"mean {mean:.1f} BPM against {args.set_bpm:g}, "
                   f"limit ±{args.tol:g} (docs/section-5-draft.md step 6)")


# ---------------------------------------------------------------- crying

def check_crying(args):
    rows, _ = read_lines(args.log, CRYING)
    if not rows:
        return no_lines(args.log, "crying")
    if args.list:
        return list_seconds(rows, lambda m: f"{m.group(1):8s} pct {m.group(2):>6s}  rms {m.group(3)} V  trend {m.group(11) or ''}"
                            + ("  SATURATED" if m.group(7) else ""))
    w = window(rows, args)
    if not w:
        print(f"only {len(rows)} seconds in the log: lower --skip")
        return 2
    states = [m.group(1) for m in w]
    pct = [float(m.group(2)) for m in w]
    rms = [float(m.group(3)) for m in w]
    lows = [float(m.group(5)) for m in w if float(m.group(5)) < 100]
    highs = [float(m.group(6)) for m in w if float(m.group(6)) > -100]
    sat = sum(1 for m in w if m.group(7))
    last = rows[-1]
    print(f"log: {args.log}, {len(rows)} seconds, used seconds {args.skip} to {args.skip + len(w) - 1}")
    print(f"states seen: {dict((s, states.count(s)) for s in sorted(set(states)))}")
    print(f"trend seen: {sorted(set(m.group(11) for m in w if m.group(11)))}")
    print(f"loudness: mean {statistics.mean(pct):.1f} %, min {min(pct):.1f}, max {max(pct):.1f}")
    print(f"rms: mean {statistics.mean(rms):.4f} V, min {min(rms):.4f}, max {max(rms):.4f}; "
          f"baseline (100 %) at the end {float(w[-1].group(4)):.4f} V")
    if lows and highs:
        print(f"raw ADC range: {min(lows):.3f} to {max(highs):.3f} V")
    print(f"SATURATED in {sat} of {len(w)} seconds")
    print(f"final counters: sent {last.group(8)}, dropped {last.group(9)}, slow {last.group(10)}")
    if args.quiet:
        loud = [p for p in pct if p > 10.0]
        return verdict(not loud, f"baby quiet: highest reading {max(pct):.1f} %, limit 10 % "
                       "(submodules/crying/hardware/README.md, noise check)")
    if args.set_pct is None:
        print("(give --set-pct P, the baby screen's %, or --quiet, for PASS/FAIL)")
        return 0
    err = statistics.mean(pct) - args.set_pct
    print(f"set {args.set_pct:g} %: error of the mean {err:+.1f} %")
    if sat:
        return verdict(False, "SATURATED seen: lower the gain (RV1)")
    if "FAULT" in states:
        return verdict(False, "FAULT seen: no signal from the microphone for more than 0.5 s")
    return verdict(abs(err) <= args.tol, f"mean {statistics.mean(pct):.1f} % against {args.set_pct:g} %, "
                   f"limit ±{args.tol:g} % (docs/section-5-draft.md step 6)")


# ---------------------------------------------------------------- motor

def check_motor(args):
    rows, _ = read_lines(args.log, MOTOR)
    if not rows:
        return no_lines(args.log, "motor")
    if args.list:
        return list_seconds(rows, lambda m: f"{m.group(1):18s} F{m.group(2)} {m.group(3)} %  A{m.group(4)} {m.group(5)} %  rejected {m.group(8)}")
    w = window(rows, args)
    if not w:
        print(f"only {len(rows)} seconds in the log: lower --skip")
        return 2
    status = [m.group(1) for m in w]
    print(f"log: {args.log}, {len(rows)} seconds, used seconds {args.skip} to {args.skip + len(w) - 1}")
    print(f"status seen: {dict((s, status.count(s)) for s in sorted(set(status)))}")
    problems = []
    pairs = {}
    highest = 0.0
    for m in w:
        for ch, (r, d) in (("F", (m.group(2), m.group(3))), ("A", (m.group(4), m.group(5)))):
            r, d = int(r), float(d)
            pairs.setdefault((ch, r), set()).add(d)
            highest = max(highest, d)
    print("region -> duty seen (expected 1: 5 %, 2: 20 %, 3: 40 %, 4: 60 %, 5: 80 %, 0 = no command yet: 0 %):")
    for (ch, r) in sorted(pairs):
        seen = ", ".join(f"{d:.1f}" for d in sorted(pairs[(ch, r)]))
        exp = MOTOR_DUTY.get(r)
        ok = exp is not None and all(abs(d - exp) < 0.05 for d in pairs[(ch, r)])
        print(f"  {ch}{r}: {seen} %   " + ("ok" if ok else f"WRONG, expected {exp}"))
        if not ok:
            problems.append(f"{ch}{r} duty {seen}")
    print(f"highest duty: {highest:.1f} % (software limit {MOTOR_LIMIT:g} %, course limit 90 %)")
    if highest > MOTOR_LIMIT:
        problems.append(f"duty {highest:.1f} % above {MOTOR_LIMIT:g} %")
    last, first = w[-1], w[0]
    print(f"bytes received: F {last.group(6)}, A {last.group(7)}; rejected {last.group(8)} "
          f"(+{int(last.group(8)) - int(first.group(8))} in the window)")
    lost = status.count("LINK LOST, HOLDING")
    if lost:
        print(f"LINK LOST, HOLDING for {lost} seconds; regions kept while lost: "
              + ", ".join(sorted(set(f"F{m.group(2)} A{m.group(4)}" for m in w if m.group(1).startswith("LINK LOST")))))
    if args.sweep:
        problems += check_sweep(w)
    if problems:
        return verdict(False, "; ".join(problems))
    return verdict(True, "every duty matches its region and none is above 85 %"
                   + (", sweep order and timing right" if args.sweep else ""))


def check_sweep(w):
    """Test sweep (SW0 up): F steps 1 2 3 4 5 4 3 2, 3 s each; A is 4 steps (half a cycle) ahead."""
    problems = []
    sw = [m for m in w if m.group(1) == "TEST SWEEP"]
    if len(sw) < 25:
        return [f"only {len(sw)} seconds of TEST SWEEP: run it at least 30 s (was SW0 up at start?)"]
    runs = []                                   # [region, seconds] for F
    for m in sw:
        r = int(m.group(2))
        if runs and runs[-1][0] == r:
            runs[-1][1] += 1
        else:
            runs.append([r, 1])
    seq = [r for r, _ in runs]
    print("F regions in order: " + " ".join(str(r) for r in seq))
    print("seconds per step (first and last cut off): " + " ".join(str(n) for _, n in runs[1:-1]))
    for a, b in zip(seq, seq[1:]):
        i = [k for k in range(8) if SWEEP[k] == a]
        if not any(SWEEP[(k + 1) % 8] == b for k in i):
            problems.append(f"F went {a} -> {b}, not in the order 1 2 3 4 5 4 3 2")
            break
    if any(n < 2 or n > 4 for _, n in runs[1:-1]):
        problems.append("a step did not last about 3 s")
    # A: at any moment the region half a cycle away from F's position
    bad = 0
    for m in sw:
        f, a = int(m.group(2)), int(m.group(4))
        if not any(SWEEP[k] == f and SWEEP[(k + 4) % 8] == a for k in range(8)):
            bad += 1
    if bad > len(sw) // 10:
        problems.append(f"A is not half a cycle from F in {bad} of {len(sw)} seconds")
    return problems


# ---------------------------------------------------------------- decision

def parse_decision(path):
    rows, mode, done, errors = [], None, None, []
    with open(path, errors="replace") as f:
        for line in f:
            line = line.strip()
            m = DECISION.match(line)
            if m:
                g = m.groups()
                rows.append({
                    "t": int(g[0]) * 60 + int(g[1]), "time": f"{g[0]}:{g[1]}",
                    "F": int(g[2]), "A": int(g[3]), "K": g[4],
                    "stress": None if g[5] == "---" else float(g[5]),
                    "bpm": None if g[6] == "---" else int(g[6].split()[0]),
                    "cry": None if g[7] == "---" else int(g[7].split()[0]),
                    "state": g[8].strip(), "last": g[9], "moves": int(g[10]), "panics": int(g[11]),
                    "note": g[12] or "",
                })
                if g[12]:
                    errors.append(f"[{g[0]}:{g[1]}] {g[12]}")
                continue
            m = DONE.match(line)
            if m:
                done = (int(m.group(1)), int(m.group(2)), int(m.group(3)) * 60 + int(m.group(4)))
                continue
            m = DECISION_MODE.match(line)
            if m:
                mode = m.group(1)
    return rows, mode, done, errors


def fmt(v, unit=""):
    return "" if v is None else f"{v:g}{unit}"


def check_decision(args):
    rows, mode, done, errors = parse_decision(args.log)
    if not rows:
        return no_lines(args.log, "decision")
    print(f"log: {args.log}, {len(rows)} status lines")
    print(f"mode: {mode or 'not in the log (started before the log?)'}")
    first = rows[0]
    print(f"start cell: F{first['F']} A{first['A']}" + ("" if (first["F"], first["A"]) == (5, 5) else "  (not F5 A5!)"))

    # every change of cell, as a Markdown table to paste into the result sheet
    print()
    print("| Time | F | A | K | Stress % | BPM | Crying % | State | Last | Moves | Panics |")
    print("|---|---|---|---|---|---|---|---|---|---|---|")
    odd = []
    prev = None
    for r in rows:
        if prev is None or (r["F"], r["A"]) != (prev["F"], prev["A"]):
            print(f"| {r['time']} | {r['F']} | {r['A']} | {r['K']} | {fmt(r['stress'])} | {fmt(r['bpm'])} | "
                  f"{fmt(r['cry'])} | {r['state']} | {r['last']} | {r['moves']} | {r['panics']} |")
            if prev is not None and abs(r["F"] - prev["F"]) + abs(r["A"] - prev["A"]) != 1:
                odd.append((r, prev))
        prev = r
    print()

    last = rows[-1]
    print(f"moves {last['moves']}, panics {last['panics']}, last state {last['state']}")
    for r, p in odd:
        why = "after a panic (jump back to the path)" if (r["panics"] > p["panics"] or r["state"] in ("RECOVERY", "REPLAYING")) else "NOT explained by a panic"
        print(f"non-adjacent move at {r['time']}: F{p['F']} A{p['A']} -> F{r['F']} A{r['A']}, {why}")
    for e in errors[:20]:
        print(e)
    if len(errors) > 20:
        print(f"... {len(errors) - 20} more ERROR/WARNING lines")

    if args.hr_delay:
        hr_delay(rows)

    if args.csv:
        with open(args.csv, "w") as f:
            f.write("t_s,F,A,K,stress_pct,bpm,crying_pct,state,last,moves,panics\n")
            for r in rows:
                f.write(f"{r['t']},{r['F']},{r['A']},{r['K']},{fmt(r['stress'])},{fmt(r['bpm'])},"
                        f"{fmt(r['cry'])},{r['state']},{r['last']},{r['moves']},{r['panics']}\n")
        print(f"wrote {args.csv}")
    if args.plot:
        plot_decision(rows, args.plot)

    unexplained = [1 for r, p in odd if not (r["panics"] > p["panics"] or r["state"] in ("RECOVERY", "REPLAYING"))]
    if done is None:
        return verdict(False, f"no DONE line: K1 not reached in {last['time']}"
                       + (f" ({last['note']})" if last["note"] else ""))
    moves, panics, t = done
    print(f"DONE line: K1 at {t // 60:02d}:{t % 60:02d}, {moves} moves, {panics} panics")
    if any(e.split("] ")[1].startswith("ERROR") for e in errors):
        return verdict(False, "an ERROR line before DONE")
    if unexplained:
        return verdict(False, "a move to a non-adjacent cell without a panic")
    return verdict(t < 600, f"K1 reached in {t // 60:02d}:{t % 60:02d}, limit 10:00 (rubric, docs/section-5-draft.md 5.4)")


def hr_delay(rows):
    """GAPS item 5: after each move, how long until the heart rate stops changing.

    For every stretch between two moves: the BPM it ends at is the median of the last 5 seconds;
    "settled" is the first second from which every reading stays within 2 BPM of that.
    Only stretches of at least 10 s with readings are used."""
    print()
    print("heart rate after each move (settled = within ±2 BPM of the stretch's last 5 s):")
    starts = [i for i in range(1, len(rows)) if (rows[i]["F"], rows[i]["A"]) != (rows[i - 1]["F"], rows[i - 1]["A"])]
    found = []
    for n, i in enumerate(starts):
        end = starts[n + 1] if n + 1 < len(starts) else len(rows)
        seg = [r for r in rows[i:end] if r["bpm"] is not None]
        if len(seg) < 10:
            continue
        final = statistics.median(r["bpm"] for r in seg[-5:])
        before = rows[i - 1]["bpm"]
        settle = next(k for k in range(len(seg)) if all(abs(r["bpm"] - final) <= 2 for r in seg[k:]))
        secs = seg[settle]["t"] - rows[i]["t"]
        tail = " (still moving at the end: stretch too short)" if settle >= len(seg) - 5 else ""
        print(f"  {rows[i]['time']} to F{rows[i]['F']} A{rows[i]['A']}: BPM {fmt(before)} -> {final:g}, "
              f"settled after {secs} s, stretch {rows[end - 1]['t'] - rows[i]['t'] + 1} s{tail}")
        if abs(final - (before or final)) > 4 and not tail:
            found.append(secs)
    if found:
        print(f"moves where the BPM changed by more than 4: {len(found)}, settle time median "
              f"{statistics.median(found):g} s, longest {max(found)} s (the decision board waits at most TS_REAL = 30 s)")
    else:
        print("  no move changed the BPM by more than 4 and settled inside its stretch")


def plot_decision(rows, path):
    try:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
    except ImportError:
        print("no matplotlib: plot the --csv file in a spreadsheet instead (pip install matplotlib)")
        return
    t = [r["t"] for r in rows]
    fig, (a1, a2) = plt.subplots(2, 1, sharex=True, figsize=(9, 6))
    a1.plot(t, [r["stress"] if r["stress"] is not None else float("nan") for r in rows], label="stress estimate (%)")
    a1.plot(t, [r["bpm"] if r["bpm"] is not None else float("nan") for r in rows], label="heart rate (BPM)", alpha=0.6)
    a1.plot(t, [r["cry"] if r["cry"] is not None else float("nan") for r in rows], label="crying (%)", alpha=0.6)
    a1.set_ylabel("stress %, BPM, crying %")
    a1.legend(loc="upper right")
    a1.grid(True, alpha=0.3)
    a2.step(t, [r["F"] for r in rows], where="post", label="F region")
    a2.step(t, [r["A"] for r in rows], where="post", label="A region")
    a2.set_ylabel("region")
    a2.set_yticks([1, 2, 3, 4, 5])
    a2.set_xlabel("time since start (s)")
    a2.legend(loc="upper right")
    a2.grid(True, alpha=0.3)
    fig.tight_layout()
    fig.savefig(path, dpi=120)
    print(f"wrote {path}")


# ---------------------------------------------------------------- main

def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("module", choices=["heartbeat", "crying", "motor", "motor-driver", "decision", "decision-making"])
    p.add_argument("log", help="the saved log (docs/testing/results/logs/...)")
    p.add_argument("--skip", type=int, default=None, help="ignore the first S seconds (heartbeat 10, crying 5, others 0)")
    p.add_argument("--to", type=int, default=None, help="ignore everything after second T")
    p.add_argument("--list", action="store_true", help="heartbeat, crying, motor: print every second and stop")
    p.add_argument("--set-bpm", type=float, help="heartbeat: the BPM set on the baby setup")
    p.add_argument("--set-pct", type=float, help="crying: the loudness on the baby screen, in %%")
    p.add_argument("--quiet", action="store_true", help="crying: the baby is quiet, pass if 10 %% or less")
    p.add_argument("--tol", type=float, default=None, help="allowed error (heartbeat 2 BPM, crying 5 %%)")
    p.add_argument("--sweep", action="store_true", help="motor: check the test sweep (SW0 up)")
    p.add_argument("--hr-delay", action="store_true", help="decision: how long the BPM takes to settle after each move (GAPS item 5)")
    p.add_argument("--csv", help="decision: write one row per second to this file")
    p.add_argument("--plot", help="decision: draw stress and regions against time to this .png")
    args = p.parse_args()
    module = {"motor-driver": "motor", "decision-making": "decision"}.get(args.module, args.module)
    if args.skip is None:
        args.skip = {"heartbeat": 10, "crying": 5}.get(module, 0)
    if args.tol is None:
        args.tol = {"heartbeat": 2.0, "crying": 5.0}.get(module, 0)
    try:
        return {"heartbeat": check_heartbeat, "crying": check_crying,
                "motor": check_motor, "decision": check_decision}[module](args)
    except FileNotFoundError:
        print(f"no such file: {args.log}")
        return 2


if __name__ == "__main__":
    sys.exit(main())
