"""Puts the WebAssembly module, the recordings, the board screens (lcd.js), the key names of
system.h and the circuit drawings into one HTML file, heartbeat.html, which opens straight
from disk (no server needed). Run by sim/Makefile."""
import base64
import glob
import json
import os
import re

here = os.path.dirname(os.path.abspath(__file__))
sim = os.path.dirname(here)
repo = os.path.dirname(sim)


def read(*p):
    with open(os.path.join(*p)) as f:
        return f.read()


page = read(here, "heartbeat.src.html")
js = read(sim, "build", "heartsim.js")
lcd = read(here, "lcd.js")

# --- recordings
recs = {}
for path in sorted(glob.glob(os.path.join(sim, "data", "*.duty"))):
    with open(path, "rb") as f:
        recs[os.path.basename(path)[:-5]] = base64.b64encode(f.read()).decode()
truth = json.loads(read(sim, "data", "truth.json"))

# --- the enums of system.h (LINK_*, H_*, K_*, T_*): name -> index, so the page never drifts
header = re.sub(r"/\*.*?\*/", "", read(sim, "system.h"), flags=re.S)
header = re.sub(r"//[^\n]*", "", header)
SYS = {}
for body in re.findall(r"enum\s*\w*\s*\{(.*?)\}\s*;", header, flags=re.S):
    n = 0
    for item in body.split(","):
        item = item.strip()
        if not item:
            continue
        m = re.match(r"(\w+)\s*(?:=\s*(-?\w+))?$", item)
        if not m:
            raise SystemExit("build.py: cannot parse enum item %r in system.h" % item)
        if m.group(2) is not None:
            n = int(m.group(2), 0)
        SYS[m.group(1)] = n
        n += 1

# --- circuits: per module, proposals/*/{breadboard.svg,caption.txt}, else hardware/breadboard.svg
MODULES = [
    ("heartbeat", "Heartbeat sensor",
     "BPW34 photodiode on 3.3 V into a 1 MΩ trimmer with 10 nF across it: the RC (about 1.5 ms) "
     "takes out the LED's 4.4 kHz PWM. An LM324 follower drives A1, never above 3.3 V."),
    ("crying", "Crying microphone", ""),
    ("motor-driver", "Motor stage",
     "Per channel an LM324 section on 12 V compares the PWM pin with 1.57 V and drives an IRF540 "
     "that switches Motor − to ground; 1N4007 flyback. AR10 is F, AR11 is A."),
]


def parse_caption(text, default_title):
    """title/parts/recommended header lines, a blank line, sentences, then '+ pro' and '- con' lines."""
    out = {"title": default_title, "parts": None, "recommended": False, "text": "", "pros": [], "cons": []}
    lines = text.replace("\r", "").split("\n")
    i = 0
    head = {}
    while i < len(lines):
        m = re.match(r"(title|parts|recommended)\s*:\s*(.*)$", lines[i], flags=re.I)
        if not m:
            break
        head[m.group(1).lower()] = m.group(2).strip()
        i += 1
    if head:
        out["title"] = head.get("title") or default_title
        pm = re.search(r"\d+", head.get("parts", ""))
        out["parts"] = int(pm.group()) if pm else None
        out["recommended"] = head.get("recommended", "").lower().startswith(("y", "t", "1"))
    body = []
    for ln in lines[i:]:
        s = ln.strip()
        if s.startswith("+ ") or s == "+":
            out["pros"].append(s[1:].strip())
        elif s.startswith("- ") or s == "-":
            out["cons"].append(s[1:].strip())
        elif s:
            body.append(s)
    out["text"] = " ".join(body)
    return out


def load_svg(path):
    with open(path, "rb") as f:
        return "data:image/svg+xml;base64," + base64.b64encode(f.read()).decode()


CIRCUITS = []
for mod, label, fallback in MODULES:
    hw = os.path.join(repo, "submodules", mod, "hardware")
    props = []
    for d in sorted(glob.glob(os.path.join(hw, "proposals", "*"))):
        svg = os.path.join(d, "breadboard.svg")
        if not os.path.isfile(svg):
            continue
        cap = os.path.join(d, "caption.txt")
        p = parse_caption(read(cap) if os.path.isfile(cap) else "", os.path.basename(d))
        p["id"] = os.path.basename(d)
        p["svg"] = load_svg(svg)
        props.append(p)
    if not props and os.path.isfile(os.path.join(hw, "breadboard.svg")):
        cap = os.path.join(hw, "caption.txt")
        p = parse_caption(read(cap) if os.path.isfile(cap) else fallback, label)
        if not p["text"] and fallback:
            p["text"] = fallback
        p["id"] = "main"
        p["svg"] = load_svg(os.path.join(hw, "breadboard.svg"))
        props.append(p)
    CIRCUITS.append({"module": mod, "label": label, "proposals": props})

data = ("const RECS = " + json.dumps(recs) + ";\nconst TRUTH = " + json.dumps(truth, separators=(",", ":"))
        + ";\nconst SYS = " + json.dumps(SYS, separators=(",", ":"))
        + ";\nconst CIRCUITS = " + json.dumps(CIRCUITS, separators=(",", ":")) + ";")
data = data.replace("</", "<\\/")
page = page.replace("/*@DATA@*/", data)
page = page.replace("<!--@LCD@-->", "<script>\n" + lcd + "\n</script>")
page = page.replace("<!--@SIM@-->", "<script>\n" + js.replace("</script", "<\\/script") + "\n</script>")
with open(os.path.join(here, "heartbeat.html"), "w") as f:
    f.write(page)
print("web/heartbeat.html: %d KB, %d keys, %d circuit drawings" % (
    len(page) // 1024, len(SYS), sum(len(c["proposals"]) for c in CIRCUITS)))
