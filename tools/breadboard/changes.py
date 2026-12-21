"""Mark the parts and wires that changed in a breadboard drawing.

The drawing library puts every build step in its own group, <g class="it" data-k="KEY">, where
KEY is a part's reference (R1, CF) or w<step> / t<step> for a wire or a terminal lead. Here each
changed group gets a pink outline (an SVG filter, so it shows in any viewer, GitHub included),
and a note under the drawing says what changed and why.
"""
import re

PINK = "#e0157f"

FILTER = (f'<defs><filter id="chg" x="-40%" y="-40%" width="180%" height="180%">'
          f'<feMorphology in="SourceAlpha" operator="dilate" radius="3.5" result="grow"/>'
          f'<feFlood flood-color="{PINK}" flood-opacity="0.9"/>'
          f'<feComposite in2="grow" operator="in" result="ring"/>'
          f'<feMerge><feMergeNode in="ring"/><feMergeNode in="SourceGraphic"/></feMerge>'
          f'</filter></defs>')


def esc(s):
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def mark(svg, keys, title, lines):
    """Outline the groups named in keys; add title and lines as a note under the drawing."""
    for k in keys:
        old = f'<g class="it" data-k="{k}">'
        if svg.count(old) != 1:
            raise SystemExit(f"changes.py: no single group {old} in the drawing")
        svg = svg.replace(old, f'<g class="it chg" data-k="{k}" filter="url(#chg)">')
    m = re.search(r'viewBox="0 0 ([\d.]+) ([\d.]+)"', svg)
    w, h = float(m.group(1)), float(m.group(2))
    step = 22
    extra = 30 + step * (len(lines) + 1)
    svg = svg.replace(m.group(0), f'viewBox="0 0 {w:.0f} {h + extra:.0f}"', 1)
    note = [f'<rect x="12" y="{h + 6:.0f}" width="{w - 24:.0f}" height="{extra - 12:.0f}" rx="6" '
            f'fill="#fff4fa" stroke="{PINK}" stroke-width="1.5"/>',
            f'<text x="26" y="{h + 30:.0f}" font-size="15" font-weight="700" fill="{PINK}">{esc(title)}</text>']
    for i, line in enumerate(lines):
        note.append(f'<text x="26" y="{h + 30 + step * (i + 1):.0f}" font-size="13.5" fill="#3a2230">'
                    f'{esc(line)}</text>')
    svg = re.sub(r"(<svg [^>]*>)", lambda mm: mm.group(1) + FILTER, svg, count=1)
    return svg.replace("</svg>", "".join(note) + "</svg>")


def zone_keys(board, zone_index):
    """Keys of every item the layout put in one zone."""
    return [it["key"] for it in board.items if it["zone"] == zone_index]
