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
NAMES = ("bottom", "top", "cap", "collar", "shaft", "tip")
P = {n: o.load("place-" + n) for n in NAMES}
P["button caps"] = o.load("caps_raw")
COL = dict(bottom="#7d8ca3", top="#a9b8cc", cap="#8f7aa8", collar="#6f9a7e", shaft="#b5a15a", tip="#a5646b", **{"button caps": "#d98c5f"})
front, joint, end = Z.x_end, Z.x_end + o.JOINT, Z.x_end + o.BLADE
bay1 = end - o.END_SKIN
bay0 = bay1 - Z.il - 2 * o.SLACK
tipx = bay0 - o.SPIGOT
BANK, LINK, XMC, XIAO = (101.24, 22.3), o.ADAPTER[::2], (52.08, o.XMC_TALL, 14.11), (22.54, 14.79, 17.73)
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


def screw(x, y, d, length, head=2.5):
    """hex socket screw; (x, y) is the underside of its head (2.5 high, 1.5 for the low one)"""
    r = rot(-d[0], -d[1])
    g = f'<rect x="-1.25" y="0" width="2.5" height="{length}" fill="#5b6270" stroke="#2c313a" stroke-width=".15"/>'
    g += "".join(f'<path d="M-1.25 {t:.2f}L1.25 {t + .3:.2f}" stroke="#aab2bf" stroke-width=".16"/>' for t in np.arange(0.4, length - 0.4, 0.55))
    g += f'<rect x="-2.25" y="{-head}" width="4.5" height="{head}" rx=".4" fill="#3c424d" stroke="#1e2229" stroke-width=".15"/><rect x="-1" y="{-head}" width="2" height="{head * .5}" fill="#8b93a1"/>'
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
L8 = o.LOCK_LEN
flat = o.PIN_D / 2 - 0.8
lx, lock_floor = joint - o.PIN_LEN / 4, flat + 0.15 + 1.0
tx, tip_floor = tipx + o.SPIGOT / 2, Z.iw / 2 + o.SLACK + 1.0
hs = Z.in_h / 2
plug = hs - 0.25
cx, gx = Z.cap_in / 2, front - Z.spigot / 2


def moving(n, body):
    return f'<g class="mv" data-g="{n}">{body}</g>'


# whole wand, side view through the middle
elec = (board(xl, -o.PORT - LINK[1] / 2, LINK[0], LINK[1], "USB-C", "#555", 3.4)
        + board(xl + LINK[0], -(o.PORT + 1.6), XMC[0], XMC[1], "XMC1400") + board(xi, -(fl + XIAO[1]), XIAO[0], XIAO[1], "XIAO"))
T = 1.6                                         # protoboard thickness
strip = board(mid - Z.btn_len / 2, -Z.face_z, Z.btn_len, T, "", "#b5892e") + "".join(
    f'<rect x="{Z.x_btn + k * Z.btn_pitch - 3:.2f}" y="{-(Z.face_z + 3.5):.2f}" width="6" height="3.5" fill="#333"/>'
    f'<rect x="{Z.x_btn + k * Z.btn_pitch - 1.75:.2f}" y="{-(Z.face_z + Z.btn_h):.2f}" width="3.24" height="{Z.btn_h - 3.5:.2f}" fill="#777"/>' for k in (0, 1))
whole = (moving("bottom", piece("bottom", "y", 0) + elec) + moving("bank", board(xb, -BANK[1] / 2, BANK[0], BANK[1], "power bank", "#444", 5))
         + moving("top", piece("top", "y", 0) + "".join(tag(q, -22, "A", 2.6) for q in Z.posts) + tag(mid, -24, "D", 2.6) + strip + piece("button caps", "y", 0) + insert(mid, -Z.face_z, (0, -1)) + screw(mid, -(Z.face_z - T), (0, -1), 6))
         + moving("cap", piece("cap", "y", 0) + insert(cx, -plug, (0, 1)) + insert(cx, plug, (0, -1)))
         + moving("tip", piece("tip", "y", 0) + tag(tx, -19, "F", 2.6)) + moving("imu", board(bay0 + o.SLACK, -Z.ih / 2, Z.il, Z.ih, "IMU", "#22487a", 4))
         + moving("shaft", piece("shaft", "y", 0))
         + moving("collar", piece("collar", "y", 0) + insert(gx, -plug, (0, 1)) + insert(gx, plug, (0, -1)) + insert(lx, -(lock_floor + 4), (0, 1)))
         + moving("s-cap-t", screw(cx, -(hs + SEAT), (0, 1), 6) + tag(cx, -(hs + SEAT) - 6, "B", 2.6)) + moving("s-cap-b", screw(cx, hs + SEAT, (0, -1), 6) + tag(cx, hs + SEAT + 6, "B", 2.6))
         + moving("s-col-t", screw(gx, -(hs + SEAT), (0, 1), 6) + tag(gx, -(hs + SEAT) - 6, "C", 2.6)) + moving("s-col-b", screw(gx, hs + SEAT, (0, -1), 6) + tag(gx, hs + SEAT + 6, "C", 2.6))
         + moving("s-lock", screw(lx, -(flat + L8), (0, 1), L8) + tag(lx, -19, "E", 2.6)))

# ---- close-ups ----
D = {}
D["tip"] = svg(tipx - 22, -19, 62, 38,
    piece("shaft", "z", 0) + piece("tip", "z", 0) + board(bay0 + o.SLACK, -Z.iw / 2, Z.il, Z.iw, "IMU", "#22487a", 3)
    + insert(tx, -(tip_floor + 4), (0, 1)) + screw(tx, -(Z.iw / 2 - 1.0 + L8), (0, 1), L8) + dim(tx, -(Z.iw / 2 - 1.0 + L8), -(Z.iw / 2 - 1.0), -1, "M2.5 x 8") + tag(tipx - 19, -16, "F")
    + lead(tx + 1.5, -(tip_floor + 2), tx + 14, -16) + label(tx + 14.5, -15.4, "insert, in the tip", anchor="start")
    + lead(tx - 1.5, -(Z.iw / 2 + L8), tx - 7, -17) + label(tx - 7.5, -16.4, "hex socket head", anchor="end")
    + lead(tx, -(Z.iw / 2 - 1.2), tx - 11, -1.2) + label(tx - 11.5, -0.4, "pocket in shaft", 2.1, "end") + label(tx - 11.5, 2, "(no threads)", 1.8, "end", "#555")
    + label(tipx - 12, 17.5, "shaft", 2.4) + label(end - 14, 17.5, "tip", 2.4))
D["shaft"] = svg(joint - 33, -19, 68, 38,
    piece("collar", "y", 0) + piece("shaft", "y", 0) + insert(lx, -(lock_floor + 4), (0, 1)) + screw(lx, -(flat + L8), (0, 1), L8) + dim(lx, -(flat + L8), -flat, 1, "M2.5 x 8") + tag(joint + 32, 16, "E")
    + lead(lx - 1.5, -(lock_floor + 2), lx - 9, -16) + label(lx - 9.5, -15.4, "insert, in the collar", anchor="end")
    + lead(lx + 1.5, -(flat + L8 + 1), lx + 8, -17) + label(lx + 8.5, -16.4, "hex socket head, end on the pin's flat", anchor="start")
    + lead(joint - 6, 4.6, joint + 8, 15) + label(joint + 8.5, 15.8, "pin: part of the shaft", anchor="start")
    + label(joint - 20, 15.8, "collar", 2.4))
D["collar"] = svg(gx - 30, -24, 70, 48,
    piece("bottom", "y", 0) + piece("top", "y", 0) + piece("collar", "y", 0)
    + "".join(insert(gx, -s * plug, (0, s)) + screw(gx, -s * (hs + SEAT), (0, s), 6) + dim(gx, -s * (hs + SEAT), -s * (hs + SEAT - 6), 1, "M2.5 x 6") for s in (1, -1)) + tag(gx - 27, -21, "C")
    + lead(gx + 1.5, -(plug - 2), gx + 16, -21) + label(gx + 16.5, -20.4, "insert, in the collar's plug", anchor="start")
    + lead(gx, -(hs + SEAT + 1), gx - 6, -21) + label(gx - 6.5, -20.4, "hex socket head", anchor="end")
    + label(gx - 10, 22.5, "same again from below", 2.1) + label(gx - 18, -9, "top", 2.2) + label(gx - 18, 10, "bottom", 2.2) + label(gx + 24, 1, "collar", 2.4))
D["cap"] = svg(-12, -24, 60, 48,
    piece("bottom", "y", 0) + piece("top", "y", 0) + piece("cap", "y", 0) + board(xb, -BANK[1] / 2, 45, BANK[1], "power bank", "#444", 4)
    + "".join(insert(cx, -s * plug, (0, s)) + screw(cx, -s * (hs + SEAT), (0, s), 6) + dim(cx, -s * (hs + SEAT), -s * (hs + SEAT - 6), 1, "M2.5 x 6", 4.6) for s in (1, -1)) + tag(45, -21, "B")
    + lead(cx + 1.2, -(plug - 2.5), cx + 10, -21) + label(cx + 10.5, -20.4, "insert, in the cap", anchor="start")
    + label(-11, -21.4, "hex socket head", anchor="start") + lead(cx, -(hs + SEAT + 1), 0, -20.8)
    + label(18, 22.5, "take out both screws and the bank slides out this way &larr;", 2.1))
p = Z.posts[1]
D["lid"] = svg(-31, -21, 62, 42,
    piece("bottom", "x", p) + piece("top", "x", p)
    + "".join(insert(s * Z.post_y, 0, (0, 1)) + screw(s * Z.post_y, -7.5, (0, 1), 12) for s in (1, -1)) + dim(Z.post_y, -7.5, 4.5, -1, "M2.5 x 12", 4.4) + tag(-28, -18, "A")
    + lead(Z.post_y + 1.5, 2, 20, 8) + label(20.4, 8.8, "insert", anchor="start") + label(20.4, 11, "in bottom", 1.8, "start", "#555")
    + lead(Z.post_y, -8.6, 16, -18) + label(16.4, -17.4, "hex socket head", anchor="start") + label(16.4, -15.4, "4.5 mm wide", 1.7, "start", "#555") + label(-24, -8, "top", 2.4, "start") + label(-25.5, 9, "bottom", 2.4, "start"))
D["clamp"] = svg(Z.x_btn - 24, -23, 66, 34,
    piece("top", "y", 0) + strip + piece("button caps", "y", 0) + board(xl, -o.PORT - LINK[1] / 2, LINK[0], LINK[1], "USB", "#555", 3)
    + insert(mid, -Z.face_z, (0, -1)) + screw(mid, -(Z.face_z - T), (0, -1), 6) + dim(mid, -(Z.face_z - T), -(Z.face_z - T + 6), 1, "M2.5 x 6", 3.6) + tag(Z.x_btn - 21, -20, "D")
    + lead(mid - 1.4, -(Z.face_z + 2), mid - 5, -19.5) + label(mid - 5.4, -19.4, "insert, in the lid", anchor="end")
    + lead(mid, -(Z.face_z - T - 1), mid + 9, 4) + label(mid + 9.4, 4.6, "hex socket head", anchor="start")
    + lead(Z.x_btn + Z.btn_pitch + 1, -(Z.ceil_z + 1.4), Z.x_btn + Z.btn_pitch + 8, -20) + label(Z.x_btn + Z.btn_pitch + 8.4, -19.4, "printed cap", anchor="start")
    + lead(Z.x_btn - 2, -(Z.face_z + 2), Z.x_btn - 10, 5) + label(Z.x_btn - 10.4, 6, "6 x 6 button", anchor="end")
    + lead(Z.x_btn - 5, -(Z.face_z - .8), Z.x_btn - 12, 1) + label(Z.x_btn - 12.4, 1.6, "protoboard", anchor="end"))

# ---- button board: 4 rows x 11 columns, column 6 in the middle ----
G = 2.54
BL, BW = 26.0, 10.0
gx_, gy_ = (lambda c: (c - 6) * G), (lambda r: (r - 2.5) * G)
assert abs(Z.btn_pitch - 6 * G) < 1e-6 and BL <= Z.btn_len, "button board drawing no longer matches wand.scad"
B1, B2 = 3, 9                                    # button columns; legs one column either side, rows 1 and 4
LEGS = [(b + d, r) for b in (B1, B2) for d in (-1, 1) for r in (1, 4)]
SIG1, SIG2, COM1, COM2 = (B1 - 1, 1), (B2 + 1, 1), (B1 + 1, 4), (B2 - 1, 4)
# each button must use two legs on opposite corners: the only pair that always works
for a, b in ((SIG1, COM1), (SIG2, COM2)):
    assert a in LEGS and b in LEGS and a[0] != b[0] and a[1] != b[1]
BTN, LOW = "#2f9e44", "#74797f"


def perf(mirror):
    k = -1 if mirror else 1
    b = f'<rect x="{-BL / 2}" y="{-BW / 2}" width="{BL}" height="{BW}" rx=".4" fill="#c79a4b" stroke="#7a5a10" stroke-width=".2"/>'
    for c in range(1, 12):
        for r in range(1, 5):
            if c == 6 and r in (2, 3) or c in (1, 11):
                continue
            b += f'<circle cx="{k * gx_(c):.2f}" cy="{gy_(r):.2f}" r=".85" fill="#e7c98c" stroke="#7a5a10" stroke-width=".12"/><circle cx="{k * gx_(c):.2f}" cy="{gy_(r):.2f}" r=".45" fill="#fff"/>'
    b += '<circle cx="0" cy="0" r="1.35" fill="#fff" stroke="#b00020" stroke-width=".25"/>'
    b += "".join(f'<text x="{k * gx_(c):.2f}" y="{-BW / 2 - .7:.2f}" font-size="1.1" fill="#555" text-anchor="middle">{c}</text>' for c in range(2, 11))
    b += "".join(f'<text x="{-BL / 2 - 1:.2f}" y="{gy_(r) + .4:.2f}" font-size="1.1" fill="#888" text-anchor="middle">{r}</text>' for r in range(1, 5))
    return b


def hdim(x0, x1, y, t):
    return (f'<path d="M{x0:.2f} {y}H{x1:.2f}M{x0:.2f} {y - .8}v1.6M{x1:.2f} {y - .8}v1.6" stroke="#b00020" stroke-width=".2"/>'
            f'<text x="{(x0 + x1) / 2:.2f}" y="{y + 2:.2f}" font-size="1.5" fill="#b00020" font-weight="700" text-anchor="middle">{t}</text>')


def vdim(x, y0, y1, t, side=1):
    return (f'<path d="M{x} {y0:.2f}V{y1:.2f}M{x - .6} {y0:.2f}h1.2M{x - .6} {y1:.2f}h1.2" stroke="#b00020" stroke-width=".18"/>'
            f'<text x="{x + side * 1}" y="{(y0 + y1) / 2 + .5:.2f}" font-size="1.4" fill="#b00020" font-weight="700" text-anchor="{"start" if side > 0 else "end"}">{t}</text>')


bt = perf(False)
for c, t in ((B1, "1"), (B2, "2")):
    bt += (f'<rect x="{gx_(c) - 3:.2f}" y="-3" width="6" height="6" rx=".5" fill="#333" fill-opacity=".9"/><circle cx="{gx_(c):.2f}" cy="0" r="1.62" fill="#888"/>'
           f'<text x="{gx_(c):.2f}" y=".6" font-size="1.7" fill="#fff" text-anchor="middle" font-weight="700">{t}</text>')
bt += "".join(f'<circle cx="{gx_(c):.2f}" cy="{gy_(r):.2f}" r=".6" fill="#cfd3da" stroke="#333" stroke-width=".15"/>' for c, r in LEGS)
bt += hdim(gx_(B1), gx_(B2), 7.2, "6 holes = 15.24 mm") + hdim(-BL / 2, BL / 2, 11, "26 mm (cut through columns 1 and 11)") + vdim(BL / 2 + 1.6, -5, 5, "10 mm")
bt += '<path d="M0 -1.4V-8.2" stroke="#b00020" stroke-width=".2"/><text x="0" y="-8.8" font-size="1.5" fill="#b00020" font-weight="700" text-anchor="middle">drill 2.7 mm: column 6, between rows 2 and 3</text>'
BOARD_TOP = svg(-19, -12, 44, 27, bt)

u = perf(True)
m = lambda p: (-gx_(p[0]), gy_(p[1]))
u += '<circle cx="0" cy="0" r="2.35" fill="none" stroke="#b00020" stroke-width=".2" stroke-dasharray=".6 .4"/>'
for p_, col in ((SIG1, BTN), (SIG2, BTN)):
    x_, y_ = m(p_)
    u += f'<path d="M{x_:.2f} {y_:.2f}V-11" stroke="{col}" stroke-width=".8" fill="none"/>'
(ax, ay), (bx_, by_) = m(COM1), m(COM2)
u += f'<path d="M{ax:.2f} {ay:.2f}H{bx_:.2f}" stroke="{LOW}" stroke-width=".8"/><path d="M{ax:.2f} {ay:.2f}V9.5" stroke="{LOW}" stroke-width=".8"/>'
for p_ in LEGS:
    x_, y_ = m(p_)
    used = BTN if p_ in (SIG1, SIG2) else LOW if p_ in (COM1, COM2) else "#fff"
    u += f'<circle cx="{x_:.2f}" cy="{y_:.2f}" r=".75" fill="{used}" stroke="#333" stroke-width=".15"/>'
u += (f'<text x="{m(SIG1)[0]:.2f}" y="-11.6" font-size="1.5" fill="{BTN}" font-weight="700" text-anchor="middle">button 1: P0.15</text>'
      f'<text x="{m(SIG2)[0]:.2f}" y="-11.6" font-size="1.5" fill="{BTN}" font-weight="700" text-anchor="middle">button 2: P0.14</text>'
      f'<text x="{ax:.2f}" y="11.2" font-size="1.5" fill="{LOW}" font-weight="700" text-anchor="middle">common: P0.4</text>'
      '<text x="-3" y="4.6" font-size="0" /><text x="17" y="3" font-size="1.2" fill="#b00020" text-anchor="start">keep clear:</text><text x="17" y="4.5" font-size="1.2" fill="#b00020" text-anchor="start">screw head</text>'
      '<path d="M2.4 .4L16.6 2.6" stroke="#b00020" stroke-width=".12"/>')
BOARD_UNDER = svg(-21, -14, 48, 27, u)

q = f'<rect x="-13" y="0" width="26" height="1.6" fill="#c79a4b" stroke="#7a5a10" stroke-width=".15"/>'
for c in (B1, B2):
    X_ = gx_(c)
    q += (f'<rect x="{X_ - 3:.2f}" y="-3.6" width="6" height="3.6" fill="#333"/><rect x="{X_ - 1.62:.2f}" y="{-Z.btn_h}" width="3.24" height="{Z.btn_h - 3.6:.2f}" fill="#888"/>'
          + "".join(f'<rect x="{X_ + d * G - .25:.2f}" y="0" width=".5" height="2.6" fill="#aaa"/><ellipse cx="{X_ + d * G:.2f}" cy="2" rx=".8" ry=".6" fill="#cfd3da"/>' for d in (-1, 1)))
gap_ = Z.face_z - 1.6 - (o.PORT + o.ADAPTER[2] / 2)
q += screw(0, 1.6, (0, -1), 6) + f'<rect x="-11.6" y="{1.6 + gap_:.2f}" width="15" height="3.4" fill="#555"/><text x="-4.1" y="{1.6 + gap_ + 2.2:.2f}" font-size="1.5" fill="#fff" text-anchor="middle">USB adapter</text>'
q += vdim(14.5, 1.6, 1.6 + 1.6, "joints under 1.6") + vdim(14.5, -Z.btn_h, 0, f"{Z.btn_h:.2f}") + '<text x="2.2" y="-4.6" font-size="1.3" fill="#b00020" font-weight="700">M2.5 x 6</text>'
BOARD_SIDE = svg(-19, -8.6, 48, 19.5, q)

PORT_FIG = svg(-30, -14, 92, 28,
    f'<rect x="-11.15" y="-11.15" width="22.3" height="22.3" rx="2.6" fill="#444"/><rect x="-6.5" y="{-o.PORT - 2.485:.2f}" width="13" height="4.97" fill="#fff"/>'
    f'<text x="0" y="{-o.PORT + .7:.2f}" font-size="2" text-anchor="middle">USB-A</text><rect x="-3.6" y="-6.6" width="7.2" height="2.6" rx="1" fill="#999"/>'
    '<text x="0" y="-7.6" font-size="1.8" fill="#ddd" text-anchor="middle">IN</text><text x="0" y="-12" font-size="1.7" text-anchor="middle">buttons this side</text>'
    + vdim(13, 5.2, 11.15, "5.95") + vdim(13, -11.15, 0.23, "11.38")
    + f'<path d="M24 {-fl:.2f}H58" stroke="#7d8ca3" stroke-width=".6"/><rect x="26" y="{-(o.PORT + 1.6):.2f}" width="8" height="3.2" rx="1" fill="#999"/>'
    + f'<rect x="26" y="{-(o.PORT - 1.6):.2f}" width="28" height="1.6" fill="#2d7a4f"/>'
    + "".join(f'<rect x="{v}" y="{-(o.PORT - 3.2):.2f}" width=".7" height="{o.PORT - 3.2 - (o.PORT + 1.6 - o.XMC_TALL):.2f}" fill="#c9a227"/>' for v in range(30, 53, 3))
    + vdim(56, -(o.PORT + 1.6), -(o.PORT + 1.6 - o.XMC_TALL), f"{o.XMC_TALL:.1f}") + '<text x="40" y="-4" font-size="1.8" text-anchor="middle">XMC, pins trimmed</text>')

STEPS = [
    ("Cut", "Protoboard, 1.6 mm thick: <b>4 rows by 11 columns</b>, cutting <b>through</b> columns 1 and 11. Finished size <b>10 x 26 mm</b>, no wider: it fits between two rails."),
    ("Drill", "One <b>2.7 mm</b> hole dead centre: in <b>column 6, between rows 2 and 3</b>. Scrape the copper off round it, so the screw touches no pad."),
    ("Buttons", "Button 1 centred on <b>column 3</b>, button 2 on <b>column 9</b> (6 holes = 15.24 mm apart). Legs go in rows 1 and 4, one column either side. Press <b>fully down</b> before soldering."),
    ("Common wire", "Underside: join button 1's leg at <b>column 4, row 4</b> to button 2's leg at <b>column 8, row 4</b>. One wire from there to <b>P0.4</b>."),
    ("Signal wires", "Button 1's leg at <b>column 2, row 1</b> to <b>P0.15</b>. Button 2's leg at <b>column 10, row 1</b> to <b>P0.14</b>. Three wires in all; the other four legs stay unused."),
    ("Trim", "Joints and wires <b>under 1.6 mm</b> below the board, and outside the dashed circle where the screw head sits. The USB adapter is right underneath."),
    ("Meter", "P0.4 to P0.15 beeps <b>only</b> while button 1 is pressed; P0.4 to P0.14 only for button 2. P0.15 to P0.14 only with both pressed. The centre hole beeps to nothing."),
    ("Fit", "Printed caps into the lid, flange inside. Board up between the rails, <b>button 1 toward the butt</b>, M2.5 x 6 hex socket screw, snug. Both caps should click and spring back."),
]

CARDS = [
    ("tip", "F &middot; Tip on shaft", "LOCK", "Seen from above. The screw threads through the tip's insert and its end drops into a plain pocket in the shaft, like a door bolt. Its end reaches the pocket just as the head reaches the stone. <b>Stop there.</b> Back it out four turns and pull the tip off.", "1 insert in the tip &middot; 1 x M2.5 x 8 hex socket (brass, nylon or stainless)"),
    ("shaft", "E &middot; Shaft in collar", "LOCK", "Side view. The pin is printed on the shaft and slides into the collar. The screw's end presses on the pin's flat, so it can't pull out or turn. <b>Its head stops about 0.6 mm above the stone:</b> that gap is right, don't close it.", "1 insert in the collar &middot; 1 x M2.5 x 8 hex socket"),
    ("collar", "C &middot; Collar in handle", "CLAMP", "Side view. The collar's square plug goes between the two halves. Each screw passes loosely through a half and pulls it onto the plug.", "2 inserts in the collar &middot; 2 x M2.5 x 6 hex socket"),
    ("cap", "B &middot; Cap on handle", "CLAMP", "Side view. Same as the collar, at the other end. This is the one you open to charge.", "2 inserts in the cap &middot; 2 x M2.5 x 6 hex socket"),
    ("lid", "A &middot; Top on bottom", "CLAMP", "End view, cut through one pair of posts. There are two pairs, either side of the XIAO. Along the bank a tongue keeps the halves lined up.", "4 inserts in bottom &middot; 4 x M2.5 x 12 hex socket"),
    ("clamp", "D &middot; Buttons in lid", "CLAMP", "Side view. One screw holds the protoboard up against a post in the lid. Printed caps ride on the buttons; their flanges keep them in. Other button height: reprint only the caps.", "1 insert in top &middot; 1 x M2.5 x 6 hex socket &middot; 2 printed caps"),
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
 .steps {{ padding-left: 22px; }} .steps li {{ margin: 7px 0; }} .steps input {{ width: 17px; height: 17px; vertical-align: -3px; margin-right: 6px; }} .steps label:has(input:checked) {{ color: #8a8f98; }}
 .st {{ display: inline-block; min-width: 104px; color: #2b4a78; }} .tip {{ background: #e7f1ff; border-left: 4px solid #1c7ed6; padding: 8px 12px; border-radius: 4px; }}
 .two {{ display: grid; grid-template-columns: 1fr 1fr; gap: 14px; }}
</style></head><body><main>
<h1>BNS wand: how it fits together</h1>
<p>Cut open down the middle. Every outline is a slice through the real printed parts.</p>
<div class="card"><div class="key">{KEY}</div>
<p><label><b>Pull apart</b> <input id="pull" type="range" min="0" max="100" value="0"></label></p>
{svg(-14, -42, end + 28, 84, whole, 'id="whole"')}
<p>Butt on the left, tip on the right. Red letters match the close-ups and the screw table. A and F are beside this cut.</p></div>

<h2>The two kinds of joint</h2>
<div class="two"><div class="card"><h3><em class="clamp">CLAMP</em> the head pulls</h3>
{svg(-22, -11, 44, 18, '<rect x="-16" y="-8" width="32" height="5" fill="#a9b8cc" stroke="#222" stroke-width=".15"/><rect x="-1.45" y="-8" width="2.9" height="5" fill="#fff"/><rect x="-16" y="-2.6" width="32" height="9" fill="#7d8ca3" stroke="#222" stroke-width=".15"/>' + insert(0, -2.6, (0, 1)) + screw(0, -8, (0, 1), 8.5) + label(-15.3, -4.8, "loose hole", 2, "start") + label(2.6, 0, "insert (threads)", 2, "start"))}
<p>The screw drops <b>loosely through</b> one part and threads into the insert in the other. The head pulls them together.</p></div>
<div class="card"><h3><em class="lock">LOCK</em> the end pushes</h3>
{svg(-22, -11.6, 44, 18, '<rect x="-16" y="-8" width="32" height="7" fill="#a5646b" stroke="#222" stroke-width=".15"/><path d="M-16 -.6H-1.5V.6H1.5V-.6H16V8H-16Z" fill="#b5a15a" stroke="#222" stroke-width=".15"/>' + insert(0, -7, (0, 1)) + screw(0, -8.6, (0, 1), 8) + label(2.6, -4, "insert, outer part", 2, "start") + label(2.6, 3, "pocket, inner part", 2, "start"))}
<p>The screw threads through an insert in the <b>outer</b> part and its end pushes on the <b>inner</b> part. Same hex socket screw; the head is only there to turn it. Snug, no more.</p></div></div>

<h2>Each joint</h2>
<div class="grid">{cards}</div>

<h2>Making the button board</h2>
<div class="card"><p>One per wand. Tick them off as you go.</p>
<div class="grid"><div><h3>Top: the buttons' side</h3>{BOARD_TOP}</div><div><h3>Underside: the wires (board turned over, left and right swap)</h3>{BOARD_UNDER}</div></div>
<h3 style="margin-top:14px">From the side</h3><div style="max-width:640px">{BOARD_SIDE}</div>
<ol class="steps">{"".join(f'<li><label><input type="checkbox"> <b class="st">{a}</b> {b}</label></li>' for a, b in STEPS)}</ol>
<p class="tip"><b>Why opposite corners?</b> A button's four legs are two pairs, each joined inside all the time. Two legs on opposite corners are always from different pairs, whichever way round the button is. If one beeps without being pressed, the wires aren't on opposite corners.</p></div>

<h2>Lining up the USB</h2>
<div class="card"><p>The bank's USB-A port is {-o.PORT:.1f} mm off its middle. Do these three things:</p>
<div style="max-width:560px">{PORT_FIG}</div>
<ol class="steps">
<li><b>Bank in with the USB-A port DOWN</b> (button side up, so "IN" is nearest the buttons). The other way up, nothing fits.</li>
<li><b>Trim the XMC's pins 3 mm</b>, after soldering its wires close to the plastic. From the pin ends (or the lowest solder) to the top of its USB socket must be <b>10.5 mm or less</b>; it is 13.04 untrimmed. The board and its plastic are 6.65 of that, so about 3.4 mm of pin is left. Wear eye protection.</li>
<li><b>Foam under the XMC</b>, about {o.PORT - (o.XMC_TALL - 1.6) - fl:.1f} mm, until the adapter goes in straight. Under the pin rows, or as a thicker strip <b>under 7.9 mm wide</b> between them. Then foam above it and at its sides. The XIAO's pins stay full length. Trim more and it just needs more foam.</li></ol></div>

<h2>Screws, one wand</h2>
<div class="card" style="overflow-x:auto"><table><tr><th></th><th>Screw</th><th>Qty</th><th>Head</th><th>Goes through</th><th>Threads into</th><th>Plastic under head</th><th>Thread in insert</th></tr>
<tr><td><b class="tg">A</b></td><td><b>M2.5 x 12</b></td><td>4</td><td>hex socket</td><td>top, recess 7.7 mm deep</td><td>bottom</td><td>7.5 mm</td><td>4.0 mm</td></tr>
<tr><td><b class="tg">B</b></td><td><b>M2.5 x 6</b></td><td>2</td><td>hex socket</td><td>top / bottom, recess 1.6 mm deep</td><td>cap</td><td>2.45 mm</td><td>3.55 mm</td></tr>
<tr><td><b class="tg">C</b></td><td><b>M2.5 x 6</b></td><td>2</td><td>hex socket</td><td>top / bottom, recess 1.6 mm deep</td><td>collar</td><td>2.45 mm</td><td>3.55 mm</td></tr>
<tr><td><b class="tg">D</b></td><td><b>M2.5 x 6</b></td><td>1</td><td>hex socket</td><td>protoboard, 2.7 mm hole</td><td>top</td><td>1.6 mm (board)</td><td>4.0 mm</td></tr>
<tr><td><b class="tg">E</b></td><td><b>M2.5 x 8</b></td><td>1</td><td>hex socket</td><td>&ndash;</td><td>collar, presses on the pin</td><td>&ndash;</td><td>4.0 mm</td></tr>
<tr><td><b class="tg">F</b></td><td><b>M2.5 x 8</b></td><td>1</td><td>hex socket; brass, nylon or stainless</td><td>&ndash;</td><td>tip, into the shaft's pocket</td><td>&ndash;</td><td>4.0 mm</td></tr>
</table>
<p>All M2.5, 0.45 mm pitch. Length is measured from under the head. All take a hex (Allen) key. <b>Buy: 4 x M2.5 x 12, 5 x M2.5 x 6, 2 x M2.5 x 8 hex socket cap, 11 inserts M2.5 x 4</b> (3.4 mm hole).</p>
<p>Socket cap heads are 4.5 mm wide and 2.5 mm high; the recesses are 5.0. They stand about 0.9 mm proud at B and C, and fully outside at E and F. A hex <i>bolt</i> head (outside hexagon, 5.8 mm across its corners) does not fit the recesses. Don't go longer at D.</p>
<table><tr><th>Part</th><th>Inserts melted into it</th></tr><tr><td>bottom</td><td>4</td></tr><tr><td>collar</td><td>3</td></tr><tr><td>cap</td><td>2</td></tr><tr><td>top</td><td>1</td></tr><tr><td>tip</td><td>1</td></tr><tr><td>shaft, button caps</td><td>none</td></tr></table></div>

<h2>Order of assembly</h2>
<div class="card"><ol><li>Melt in all 11 inserts, flush. Cool. Test every screw.</li>
<li>Clean the supports off the shaft. Try its pin in the collar and its plug in the tip, dry. <b>Nothing is glued.</b></li>
<li>IMU into the tip, X arrow toward the end. Wires out of the back, through the shaft and collar.</li>
<li>Tip onto the shaft, screw F until it stops. Shaft into the collar, pin's flat facing screw E, snug.</li>
<li>Button caps into the lid, then the protoboard, one screw. XMC (pins trimmed, on foam) and XIAO into bottom. Plug in the IMU's wires.</li>
<li>Collar into bottom, then top on: four lid screws, then the collar's two.</li>
<li>Bank in from the butt, <b>USB-A port down</b>, onto the USB adapter. Cap on, two screws.</li></ol>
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
