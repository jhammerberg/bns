#!/usr/bin/env python3
"""Write docs/wand-assembly.html from the built pieces (just diagram, after just enclosure).

Every outline is a slice through the real meshes; only screws, inserts and
boards are drawn on top, from the same numbers the pieces were cut with.
"""

import os
import numpy as np
import obsidian as o

OUT = os.path.join(o.BUILD, "..", "..", "docs", "wand-assembly.html")
Z = o.Sizes(open(os.path.join(o.BUILD, "scad.log")).read())
NAMES = ("bottom", "top", "cap", "collar", "shaft", "tip", "pin")
P = {n: o.load("place-" + n) for n in NAMES}
P["button caps"] = o.load("caps_raw")
COL = dict(bottom="#7d8ca3", top="#a9b8cc", cap="#8f7aa8", collar="#6f9a7e", shaft="#b5a15a", tip="#a5646b", pin="#4f7ea8", **{"button caps": "#d98c5f"})
front, joint, end = Z.x_end, Z.x_end + o.JOINT, Z.x_end + o.BLADE
bay1 = end - o.END_SKIN
bay0 = bay1 - Z.il - 2 * o.SLACK
tipx = bay0 - o.SPIGOT
BANK, LINK, XMC, XIAO = (101.24, 22.3), (Z.link_l - 1.5, Z.link_h), (52.08, 13.04, 14.11), (22.54, 14.79, 17.73)
xb = Z.cap_in
xl = xb + BANK[0] + 0.5
xx, xi = Z.x_xmc, Z.x_xiao
fl = -Z.in_h / 2
SEAT = 2.2
mid = Z.x_btn + Z.btn_pitch / 2


def path(polys, f):
    d = ""
    for q in polys:
        q = [f(p) for p in np.asarray(q)]
        d += "M" + "L".join(f"{a:.2f} {b:.2f}" for a, b in q) + "Z"
    return d


def cut(s, axis, at):
    """slice -> svg path. 'y': side view (x, up); 'z': from above; 'x': end view (y, up)"""
    if axis == "y":
        c, f = s.rotate([90, 0, 0]).slice(at), lambda p: (p[0], p[1])
        c = s.rotate([90, 0, 0]).slice(at)
    elif axis == "z":
        c, f = s.slice(at), lambda p: (p[0], -p[1])
    else:
        c, f = s.rotate([0, -90, 0]).slice(at), lambda p: (p[1], p[0])
    return path(c.simplify(0.04).to_polygons(), f)


def piece(n, axis, at, attrs=""):
    return f'<path class="pc" data-n="{n}" d="{cut(P[n], axis, at)}" fill="{COL[n]}" fill-rule="evenodd" {attrs}/>'


def rot(dx, dy):
    return {(0, -1): 0, (1, 0): 90, (0, 1): 180, (-1, 0): 270}[(dx, dy)]


def insert(x, y, d, length=4.0):
    """brass insert; (x, y) is the middle of its outer face, d points the way the screw goes in"""
    r = rot(-d[0], -d[1])
    w = Z.ins_d / 2
    ticks = "".join(f'<path d="M{-w:.2f} {t:.2f}H{-1.25}M1.25 {t:.2f}H{w:.2f}" stroke="#7a5a10" stroke-width=".22"/>' for t in np.arange(0.5, length, 0.7))
    return (f'<g transform="translate({x:.2f} {y:.2f}) rotate({r})"><rect x="{-w}" y="0" width="{2 * w}" height="{length}" fill="#e0b040" stroke="#7a5a10" stroke-width=".2"/>'
            f'<rect x="-1.25" y="0" width="2.5" height="{length}" fill="#fff6dc"/>{ticks}</g>')


def screw(x, y, d, length, headed=True):
    """(x, y): underside of the head (or outer end of a set screw)"""
    r = rot(-d[0], -d[1])
    g = f'<rect x="-1.25" y="0" width="2.5" height="{length}" fill="#5b6270" stroke="#2c313a" stroke-width=".15"/>'
    g += "".join(f'<path d="M-1.25 {t:.2f}L1.25 {t + .3:.2f}" stroke="#aab2bf" stroke-width=".16"/>' for t in np.arange(0.4, length - 0.4, 0.55))
    if headed:
        g += '<rect x="-2.25" y="-1.9" width="4.5" height="1.9" rx=".5" fill="#3c424d" stroke="#1e2229" stroke-width=".15"/><rect x="-.6" y="-1.9" width="1.2" height="1" fill="#8b93a1"/>'
    else:
        g += '<rect x="-.65" y="0" width="1.3" height="1.2" fill="#c7cdd6"/>'
    return f'<g class="hw" transform="translate({x:.2f} {y:.2f}) rotate({r})">{g}</g>'


def board(x, y, w, h, label, col="#2d7a4f", size=4):
    return (f'<g class="el"><rect x="{x:.2f}" y="{y:.2f}" width="{w:.2f}" height="{h:.2f}" rx=".8" fill="{col}" fill-opacity=".85"/>'
            f'<text x="{x + w / 2:.2f}" y="{y + h / 2 + size / 3:.2f}" font-size="{size}" fill="#fff" text-anchor="middle">{label}</text></g>')


def label(x, y, t, size=2.2, anchor="middle", fill="#222"):
    return f'<text x="{x:.2f}" y="{y:.2f}" font-size="{size * 0.72:.2f}" text-anchor="{anchor}" fill="{fill}" font-weight="600">{t}</text>'


def lead(x0, y0, x1, y1):
    return f'<path d="M{x0:.2f} {y0:.2f}L{x1:.2f} {y1:.2f}" stroke="#222" stroke-width=".25"/><circle cx="{x0:.2f}" cy="{y0:.2f}" r=".45" fill="#222"/>'


def tag(x, y, t, r=1.5):
    return (f'<circle cx="{x:.2f}" cy="{y:.2f}" r="{r}" fill="#b00020"/><text x="{x:.2f}" y="{y + r * .42:.2f}" font-size="{r * 1.25:.2f}" fill="#fff" '
            f'text-anchor="middle" font-weight="700">{t}</text>')


def dim(x, y0, y1, side, text, off=3.6, above=None):
    """dimension line beside a screw running from y0 (under the head) to y1 (its end)"""
    X = x + side * off
    a = f'<path d="M{x + side * 1.4:.2f} {y0:.2f}H{X + side * .7:.2f}M{x + side * 1.4:.2f} {y1:.2f}H{X + side * .7:.2f}M{X:.2f} {y0:.2f}V{y1:.2f}" stroke="#b00020" stroke-width=".22" fill="none"/>'
    lo, hi = sorted((y0, y1))
    a += f'<path d="M{X:.2f} {lo:.2f}l-.45 1h.9ZM{X:.2f} {hi:.2f}l-.45 -1h.9Z" fill="#b00020"/>'
    tx0, w = X + side * 0.9, len(text) * 0.86 + .8
    bx = tx0 if side > 0 else tx0 - w
    return a + f'<rect x="{bx:.2f}" y="{(lo + hi) / 2 - 1.05:.2f}" width="{w:.2f}" height="2.1" rx=".5" fill="#fff" fill-opacity=".88"/>' + (
        f'<text x="{bx + w / 2:.2f}" y="{(lo + hi) / 2 + .55:.2f}" font-size="1.5" fill="#b00020" text-anchor="middle" font-weight="700">{text}</text>')


def svg(x0, y0, w, h, body, extra=""):
    return f'<svg viewBox="{x0:.2f} {y0:.2f} {w:.2f} {h:.2f}" {extra}>{body}</svg>'


# ---- lock geometry, as in obsidian.py ----
flat = o.PIN_D / 2 - 0.8
lx, lock_floor = joint - o.PIN_LEN / 4, flat + 0.15 + 1.0
tx, tip_floor = tipx + o.SPIGOT / 2, Z.iw / 2 + o.SLACK + 1.0
hs = Z.in_h / 2
plug = hs - 0.25
cx, gx = Z.cap_in / 2, front - Z.spigot / 2


def moving(n, body):
    return f'<g class="mv" data-g="{n}">{body}</g>'


# whole wand, side view through the middle
elec = (board(xl, -LINK[1] / 2, LINK[0], LINK[1], "USB-C", "#555", 3.4)
        + board(xx, -(fl + XMC[1]), XMC[0], XMC[1], "XMC1400") + board(xi, -(fl + XIAO[1]), XIAO[0], XIAO[1], "XIAO"))
T = 1.6                                         # protoboard thickness
strip = board(mid - Z.btn_len / 2, -Z.face_z, Z.btn_len, T, "", "#b5892e") + "".join(
    f'<rect x="{Z.x_btn + k * Z.btn_pitch - 3:.2f}" y="{-(Z.face_z + 3.5):.2f}" width="6" height="3.5" fill="#333"/>'
    f'<rect x="{Z.x_btn + k * Z.btn_pitch - 1.75:.2f}" y="{-(Z.face_z + Z.btn_h):.2f}" width="3.24" height="{Z.btn_h - 3.5:.2f}" fill="#777"/>' for k in (0, 1))
whole = (moving("bottom", piece("bottom", "y", 0) + elec) + moving("bank", board(xb, -BANK[1] / 2, BANK[0], BANK[1], "power bank", "#444", 5))
         + moving("top", piece("top", "y", 0) + "".join(tag(q, -22, "A", 2.6) for q in Z.posts) + tag(mid, -24, "D", 2.6) + strip + piece("button caps", "y", 0) + insert(mid, -Z.face_z, (0, -1)) + screw(mid, -(Z.face_z - T), (0, -1), 6))
         + moving("cap", piece("cap", "y", 0) + insert(cx, -plug, (0, 1)) + insert(cx, plug, (0, -1)))
         + moving("tip", piece("tip", "y", 0) + tag(tx, -19, "F", 2.6)) + moving("imu", board(bay0 + o.SLACK, -Z.ih / 2, Z.il, Z.ih, "IMU", "#22487a", 4))
         + moving("shaft", piece("shaft", "y", 0) + piece("pin", "y", 0))
         + moving("collar", piece("collar", "y", 0) + insert(gx, -plug, (0, 1)) + insert(gx, plug, (0, -1)) + insert(lx, -(lock_floor + 4), (0, 1)))
         + moving("s-cap-t", screw(cx, -(hs + SEAT), (0, 1), 6) + tag(cx, -(hs + SEAT) - 6, "B", 2.6)) + moving("s-cap-b", screw(cx, hs + SEAT, (0, -1), 6) + tag(cx, hs + SEAT + 6, "B", 2.6))
         + moving("s-col-t", screw(gx, -(hs + SEAT), (0, 1), 6) + tag(gx, -(hs + SEAT) - 6, "C", 2.6)) + moving("s-col-b", screw(gx, hs + SEAT, (0, -1), 6) + tag(gx, hs + SEAT + 6, "C", 2.6))
         + moving("s-lock", screw(lx, -(flat + 6), (0, 1), 6, False) + tag(lx, -19, "E", 2.6)))

# ---- close-ups ----
D = {}
D["tip"] = svg(tipx - 22, -19, 62, 38,
    piece("shaft", "z", 0) + piece("tip", "z", 0) + board(bay0 + o.SLACK, -Z.iw / 2, Z.il, Z.iw, "IMU", "#22487a", 3)
    + insert(tx, -(tip_floor + 4), (0, 1)) + screw(tx, -(Z.iw / 2 - 1.0 + 6), (0, 1), 6, False) + dim(tx, -(Z.iw / 2 - 1.0 + 6), -(Z.iw / 2 - 1.0), -1, "M2.5 x 6") + tag(tipx - 19, -16, "F")
    + lead(tx + 1.5, -(tip_floor + 2), tx + 14, -16) + label(tx + 14.5, -15.4, "insert, in the tip", anchor="start")
    + lead(tx, -(Z.iw / 2 + 4.6), tx - 9, -16) + label(tx - 9.5, -15.4, "set screw", anchor="end")
    + lead(tx, -(Z.iw / 2 - 1.2), tx - 11, -1.2) + label(tx - 11.5, -0.4, "pocket in shaft", 2.1, "end") + label(tx - 11.5, 2, "(no threads)", 1.8, "end", "#555")
    + label(tipx - 12, 17.5, "shaft", 2.4) + label(end - 14, 17.5, "tip", 2.4))
D["shaft"] = svg(joint - 33, -19, 68, 38,
    piece("collar", "y", 0) + piece("shaft", "y", 0) + piece("pin", "y", 0) + insert(lx, -(lock_floor + 4), (0, 1)) + screw(lx, -(flat + 6), (0, 1), 6, False) + dim(lx, -(flat + 6), -flat, 1, "M2.5 x 6") + tag(joint + 32, -16, "E")
    + lead(lx - 1.5, -(lock_floor + 2), lx - 9, -16) + label(lx - 9.5, -15.4, "insert, in the collar", anchor="end")
    + lead(lx, -(flat + 5), lx + 8, -16) + label(lx + 8.5, -15.4, "set screw, on the pin's flat side", anchor="start")
    + lead(joint + 8, 4.6, joint + 14, 15) + label(joint + 14.5, 15.8, "pin: glued into the shaft", anchor="start")
    + label(joint - 20, 15.8, "collar", 2.4))
D["collar"] = svg(gx - 30, -24, 70, 48,
    piece("bottom", "y", 0) + piece("top", "y", 0) + piece("collar", "y", 0)
    + "".join(insert(gx, -s * plug, (0, s)) + screw(gx, -s * (hs + SEAT), (0, s), 6) + dim(gx, -s * (hs + SEAT), -s * (hs + SEAT - 6), 1, "M2.5 x 6") for s in (1, -1)) + tag(gx - 27, -21, "C")
    + lead(gx + 1.5, -(plug - 2), gx + 16, -21) + label(gx + 16.5, -20.4, "insert, in the collar's plug", anchor="start")
    + lead(gx, -(hs + SEAT + 1), gx - 6, -21) + label(gx - 6.5, -20.4, "button head", anchor="end")
    + label(gx - 10, 22.5, "same again from below", 2.1) + label(gx - 18, -9, "top", 2.2) + label(gx - 18, 10, "bottom", 2.2) + label(gx + 24, 1, "collar", 2.4))
D["cap"] = svg(-12, -24, 60, 48,
    piece("bottom", "y", 0) + piece("top", "y", 0) + piece("cap", "y", 0) + board(xb, -BANK[1] / 2, 45, BANK[1], "power bank", "#444", 4)
    + "".join(insert(cx, -s * plug, (0, s)) + screw(cx, -s * (hs + SEAT), (0, s), 6) + dim(cx, -s * (hs + SEAT), -s * (hs + SEAT - 6), 1, "M2.5 x 6", 4.6) for s in (1, -1)) + tag(45, -21, "B")
    + lead(cx + 1.2, -(plug - 2.5), cx + 10, -21) + label(cx + 10.5, -20.4, "insert, in the cap", anchor="start")
    + label(-11, -20.4, "button head", anchor="start") + lead(cx, -(hs + SEAT + 1), 0, -20.2)
    + label(18, 22.5, "take out both screws and the bank slides out this way &larr;", 2.1))
p = Z.posts[1]
D["lid"] = svg(-31, -21, 62, 42,
    piece("bottom", "x", p) + piece("top", "x", p)
    + "".join(insert(s * Z.post_y, 0, (0, 1)) + screw(s * Z.post_y, -7.5, (0, 1), 12) for s in (1, -1)) + dim(Z.post_y, -7.5, 4.5, -1, "M2.5 x 12", 4.4) + tag(-28, -18, "A")
    + lead(Z.post_y + 1.5, 2, 20, 8) + label(20.4, 8.8, "insert", anchor="start") + label(20.4, 11, "in bottom", 1.8, "start", "#555")
    + lead(Z.post_y, -8.6, 18, -18) + label(18.4, -17.4, "any head", anchor="start") + label(18.4, -15.4, "up to 5.0 mm wide", 1.7, "start", "#555") + label(-24, -8, "top", 2.4, "start") + label(-25.5, 9, "bottom", 2.4, "start"))
D["clamp"] = svg(Z.x_btn - 24, -23, 66, 34,
    piece("top", "y", 0) + strip + piece("button caps", "y", 0) + board(xl, -LINK[1] / 2, LINK[0], LINK[1], "USB", "#555", 3)
    + insert(mid, -Z.face_z, (0, -1)) + screw(mid, -(Z.face_z - T), (0, -1), 6) + dim(mid, -(Z.face_z - T), -(Z.face_z - T + 6), 1, "M2.5 x 6", 3.6) + tag(Z.x_btn - 21, -20, "D")
    + lead(mid - 1.4, -(Z.face_z + 2), mid - 5, -19.5) + label(mid - 5.4, -19.4, "insert, in the lid", anchor="end")
    + lead(mid, -(Z.face_z - T - 1), mid + 9, 4) + label(mid + 9.4, 4.6, "button head", anchor="start")
    + lead(Z.x_btn + Z.btn_pitch + 1, -(Z.ceil_z + 1.4), Z.x_btn + Z.btn_pitch + 8, -20) + label(Z.x_btn + Z.btn_pitch + 8.4, -19.4, "printed cap", anchor="start")
    + lead(Z.x_btn - 2, -(Z.face_z + 2), Z.x_btn - 10, 5) + label(Z.x_btn - 10.4, 6, "6 x 6 button", anchor="end")
    + lead(Z.x_btn - 5, -(Z.face_z - .8), Z.x_btn - 12, 1) + label(Z.x_btn - 12.4, 1.6, "protoboard", anchor="end"))

CARDS = [
    ("tip", "F &middot; Tip on shaft", "LOCK", "Seen from above. The screw threads through the tip's insert and its end drops into a plain pocket in the shaft, like a door bolt. It sits about 2 mm below the surface. Back it out two turns and pull the tip off.", "1 insert in the tip &middot; 1 set screw M2.5 x 6 (brass, nylon or stainless)"),
    ("shaft", "E &middot; Shaft in collar", "LOCK", "Side view. The pin is glued into the shaft and slides into the collar. The set screw presses on the pin's flat, so it can't pull out or turn.", "1 insert in the collar &middot; 1 set screw M2.5 x 6"),
    ("collar", "C &middot; Collar in handle", "CLAMP", "Side view. The collar's square plug goes between the two halves. Each screw passes loosely through a half and pulls it onto the plug.", "2 inserts in the collar &middot; 2 x M2.5 x 6 button head"),
    ("cap", "B &middot; Cap on handle", "CLAMP", "Side view. Same as the collar, at the other end. This is the one you open to charge.", "2 inserts in the cap &middot; 2 x M2.5 x 6 button head"),
    ("lid", "A &middot; Top on bottom", "CLAMP", "End view, cut through one pair of posts. There are two pairs, either side of the XIAO. Along the bank a tongue keeps the halves lined up.", "4 inserts in bottom &middot; 4 x M2.5 x 12"),
    ("clamp", "D &middot; Buttons in lid", "CLAMP", "Side view. One screw holds the protoboard up against a post in the lid. Printed caps ride on the buttons; their flanges keep them in. Other button height: reprint only the caps.", "1 insert in top &middot; 1 x M2.5 x 6 button head &middot; 2 printed caps"),
]
KEY = "".join(f'<span><i style="background:{COL[n]}"></i>{n}</span>' for n in NAMES) + '<span><i style="background:#e0b040"></i>brass insert</span><span><i style="background:#5b6270"></i>screw</span>'
cards = "".join(f'<div class="card"><h3>{t} <em class="{k.lower()}">{k}</em></h3>{D[n]}<p>{txt}</p><p class="hw">{hw}</p></div>' for n, t, k, txt, hw in CARDS)
html = f"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><title>BNS wand assembly</title>
<!-- Generated by enclosure/diagram.py (just diagram). Do not edit. -->
<style>
 body {{ font: 15px/1.5 -apple-system, system-ui, sans-serif; margin: 0; background: #f6f5f2; color: #1d1d1f; }}
 main {{ max-width: 1260px; margin: auto; padding: 24px; }}
 h1 {{ font-size: 26px; margin: 0 0 4px; }} h2 {{ font-size: 20px; margin: 34px 0 6px; }} h3 {{ margin: 0 0 6px; font-size: 16px; }}
 .card {{ background: #fff; border: 1px solid #ddd; border-radius: 12px; padding: 14px; margin: 12px 0; }}
 svg {{ width: 100%; height: auto; display: block; }} svg text {{ font-family: -apple-system, system-ui, sans-serif; text-rendering: geometricPrecision; letter-spacing: 0; }}
 .pc {{ stroke: #222; stroke-width: .15; }}
 .grid {{ display: grid; grid-template-columns: 1fr 1fr; gap: 14px; }} .grid .card {{ margin: 0; }}
 @media (max-width: 860px) {{ .grid {{ grid-template-columns: 1fr; }} }}
 em {{ font-style: normal; font-size: 11px; padding: 2px 8px; border-radius: 9px; vertical-align: 2px; color: #fff; }}
 .lock {{ background: #a5646b; }} .clamp {{ background: #4f7ea8; }}
 p {{ margin: 6px 0; }} p.hw {{ color: #7a5a10; font-weight: 600; font-size: 13px; }}
 .key {{ display: flex; flex-wrap: wrap; gap: 4px 18px; font-size: 14px; }} .key i {{ display: inline-block; width: 14px; height: 14px; border-radius: 3px; margin-right: 6px; vertical-align: -2px; }}
 input[type=range] {{ width: 100%; }} table {{ border-collapse: collapse; }} td, th {{ padding: 5px 12px; border-bottom: 1px solid #eee; text-align: left; }} th {{ background: #fafafa; }}
 .tg {{ background: #b00020; color: #fff; border-radius: 50%; padding: 1px 7px; }}
 .two {{ display: grid; grid-template-columns: 1fr 1fr; gap: 14px; }}
</style></head><body><main>
<h1>BNS wand: how it fits together</h1>
<p>Cut open down the middle. Every outline is a slice through the real printed parts.</p>
<div class="card"><div class="key">{KEY}</div>
<p><label><b>Pull apart</b> <input id="pull" type="range" min="0" max="100" value="0"></label></p>
{svg(-14, -42, end + 28, 84, whole, 'id="whole"')}
<p>Butt on the left, tip on the right. Red letters match the close-ups and the screw table. A and F are beside this cut.</p></div>

<h2>The two kinds of joint</h2>
<div class="two"><div class="card"><h3><em class="clamp">CLAMP</em> ordinary screw with a head</h3>
{svg(-22, -11, 44, 18, '<rect x="-16" y="-8" width="32" height="5" fill="#a9b8cc" stroke="#222" stroke-width=".15"/><rect x="-1.45" y="-8" width="2.9" height="5" fill="#fff"/><rect x="-16" y="-2.6" width="32" height="9" fill="#7d8ca3" stroke="#222" stroke-width=".15"/>' + insert(0, -2.6, (0, 1)) + screw(0, -8, (0, 1), 8.5) + label(-15.3, -4.8, "loose hole", 2, "start") + label(2.6, 0, "insert (threads)", 2, "start"))}
<p>The screw drops <b>loosely through</b> one part and threads into the insert in the other. The head pulls them together.</p></div>
<div class="card"><h3><em class="lock">LOCK</em> set screw, no head</h3>
{svg(-22, -11, 44, 18, '<rect x="-16" y="-8" width="32" height="7" fill="#a5646b" stroke="#222" stroke-width=".15"/><path d="M-16 -.6H-1.5V.6H1.5V-.6H16V8H-16Z" fill="#b5a15a" stroke="#222" stroke-width=".15"/>' + insert(0, -7, (0, 1)) + screw(0, -5.6, (0, 1), 6, False) + label(2.6, -4, "insert, outer part", 2, "start") + label(2.6, 3, "pocket, inner part", 2, "start"))}
<p>The screw threads through an insert in the <b>outer</b> part and its end pushes on the <b>inner</b> part. Snug, then an eighth of a turn.</p></div></div>

<h2>Each joint</h2>
<div class="grid">{cards}</div>

<h2>Screws, one wand</h2>
<div class="card" style="overflow-x:auto"><table><tr><th></th><th>Screw</th><th>Qty</th><th>Head</th><th>Goes through</th><th>Threads into</th><th>Plastic under head</th><th>Thread in insert</th></tr>
<tr><td><b class="tg">A</b></td><td><b>M2.5 x 12</b></td><td>4</td><td>any, under 5.0 mm wide</td><td>top, recess 7.7 mm deep</td><td>bottom</td><td>7.5 mm</td><td>4.0 mm</td></tr>
<tr><td><b class="tg">B</b></td><td><b>M2.5 x 6</b></td><td>2</td><td><b>button</b> (1.5 mm high)</td><td>top / bottom, recess 1.6 mm deep</td><td>cap</td><td>2.45 mm</td><td>3.55 mm</td></tr>
<tr><td><b class="tg">C</b></td><td><b>M2.5 x 6</b></td><td>2</td><td><b>button</b> (1.5 mm high)</td><td>top / bottom, recess 1.6 mm deep</td><td>collar</td><td>2.45 mm</td><td>3.55 mm</td></tr>
<tr><td><b class="tg">D</b></td><td><b>M2.5 x 6</b></td><td>1</td><td><b>button</b> (1.5 mm high)</td><td>protoboard, 2.7 mm hole</td><td>top</td><td>1.6 mm (board)</td><td>4.0 mm</td></tr>
<tr><td><b class="tg">E</b></td><td><b>M2.5 x 6 set screw</b></td><td>1</td><td>none</td><td>&ndash;</td><td>collar, presses on the pin</td><td>&ndash;</td><td>4.0 mm</td></tr>
<tr><td><b class="tg">F</b></td><td><b>M2.5 x 6 set screw</b></td><td>1</td><td>none; brass, nylon or stainless</td><td>&ndash;</td><td>tip, into the shaft's pocket</td><td>&ndash;</td><td>3.6 mm</td></tr>
</table>
<p>All M2.5, 0.45 mm pitch. Length is measured from under the head; for a set screw, the whole screw. <b>Buy: 4 x M2.5 x 12, 5 x M2.5 x 6 button head, 2 x M2.5 x 6 set screw, 11 inserts M2.5 x 4</b> (3.4 mm hole).</p>
<p>A pan head is 5.0 mm wide, the same as the recess: use button or socket heads. Socket heads (2.5 mm high) stick out about 0.9 mm at B and C. At D a taller head would touch the USB adapter. Don't go longer at D.</p>
<table><tr><th>Part</th><th>Inserts melted into it</th></tr><tr><td>bottom</td><td>4</td></tr><tr><td>collar</td><td>3</td></tr><tr><td>cap</td><td>2</td></tr><tr><td>top</td><td>1</td></tr><tr><td>tip</td><td>1</td></tr><tr><td>shaft, pin, button caps</td><td>none</td></tr></table></div>

<h2>Order of assembly</h2>
<div class="card"><ol><li>Melt in all 11 inserts, flush. Cool. Test every screw.</li>
<li>Glue the pin into the shaft only, wire bore lined up. <b>Nothing else is glued.</b></li>
<li>IMU into the tip, X arrow toward the end. Wires out of the back, through the shaft and collar.</li>
<li>Tip onto the shaft, tighten its set screw. Shaft into the collar, pin's flat facing the set screw, tighten.</li>
<li>Button caps into the lid, then the protoboard, one screw. XMC and XIAO into bottom. Plug in the IMU's wires.</li>
<li>Collar into bottom, then top on: four lid screws, then the collar's two.</li>
<li>Bank in from the butt, onto the USB link. Cap on, two screws.</li></ol>
<p><b>To open:</b> bank = cap only. IMU = tip only. Boards = four lid screws, plus the top one at the cap and at the collar.</p></div>
</main>
<script>
const MOVE = {{ cap: [-26, 0], "s-cap-t": [-26, -9], "s-cap-b": [-26, 9], bank: [-13, 0], top: [0, -16], bottom: [0, 9], collar: [18, 0], "s-col-t": [18, -10],
  "s-col-b": [18, 10], "s-lock": [18, -8], shaft: [50, 0], imu: [74, 0], tip: [104, 0] }};
const svg = document.getElementById("whole"), pull = document.getElementById("pull"), box = svg.getAttribute("viewBox").split(" ").map(Number);
function draw() {{
  const t = pull.value / 100;
  for (const g of svg.querySelectorAll(".mv")) {{ const [x, y] = MOVE[g.dataset.g]; g.setAttribute("transform", `translate(${{x * t}} ${{y * t}})`); }}
  svg.setAttribute("viewBox", [box[0] - 30 * t, box[1], box[2] + 138 * t, box[3]].join(" "));
}}
pull.oninput = draw; draw();
</script></body></html>
"""
open(OUT, "w").write(html)
print(os.path.normpath(OUT), len(html) // 1024, "KB")
