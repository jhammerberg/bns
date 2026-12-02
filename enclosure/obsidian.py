#!/usr/bin/env python3
"""Carve the wand in knapped obsidian (just enclosure).

The outside of the whole wand is one surface, r(x, angle): a block struck by
overlapping flakes, each leaving a broad, smooth, slightly hollow facet, so sharp
ridges form where they meet. A few keep faint ripples near the strike. Only the outside is carved: the handle's
inside comes from wand.scad. Units mm, x as in wand.scad. Reads its ECHO on stdin.
"""

import os, re, sys
import numpy as np
import manifold3d as m3
import trimesh

BUILD = os.path.join(os.path.dirname(os.path.abspath(__file__)), "build")
BLADE = 205.0               # handle front -> blunt end
JOINT = 70.0                # collar / shaft split
END_SKIN = 6.0              # solid stone in front of the IMU
THUMB = (17.5, 8.5)    # thumb rest: half-length, half-width
SEED = 373
DX, NT = 0.4, 480          # surface resolution
# distance from the handle -> half-width of the blade
PROFILE = [(0, 16.2), (8, 15.2), (15, 14.0), (22, 14.4), (30, 14.2), (36, 14.6), (44, 12.8), (60, 12.0),
           (100, 10.6), (135, 10.4), (155, 11.2), (168, 12.1), (215, 11.9)]
FACES = 7                   # long faces of the blade
MIN_HANDLE_WALL, MIN_TIP_WALL = 1.7, 1.8
PIN_D, PIN_LEN, WIRE_D, SLACK = 12.0, 26.0, 6.4, 0.4
LOCK_LEN, HEAD_D = 8.0, 4.5  # the two lock screws: M2.5 x 8 hex socket
# MEASURED: the bank's USB-A port sits this far off its middle (5.95 under it, 11.38 over it); it goes DOWN
PORT = 5.95 + (22.3 - 5.95 - 11.38) / 2 - 22.3 / 2
XMC_TALL = 10.04            # XMC with its pins trimmed 3 mm (13.04 before), pin ends -> top of its USB
ADAPTER = (15.0, 14.6, 8.0) # estimated
SPIGOT = 8.0                # shaft reaches this far into the tip and holds the IMU in


def octagon(a, hw, hh, ch):
    c, s = np.abs(np.cos(a)), np.abs(np.sin(a))
    return np.minimum(np.minimum(hw / np.maximum(c, 1e-9), hh / np.maximum(s, 1e-9)), (hw + hh - ch) / (c + s))


def step(x, a, b):
    u = np.clip((x - a) / (b - a), 0, 1)
    return u * u * (3 - 2 * u)


class Sizes:
    def __init__(self, text):
        m, p = re.search(r"sizes = \[([^\]]+)\]", text), re.search(r"posts = \[([^\]]+)\], post_y = ([\d.]+)", text)
        if not m or not p:
            sys.exit("no sizes on stdin (pipe OpenSCAD's ECHO output in)")
        (self.out_w, self.out_h, self.in_w, self.in_h, self.x_end, self.spigot, self.il, self.iw, self.ih, self.screw,
         self.wall, self.cap_in, self.x_btn, self.btn_pitch, self.btn_hole, self.btn_recess, self.btn_board,
         self.ins_d, self.ins_len, self.ins_wall, self.head) = map(float, m.group(1).split(","))
        more = re.search(r"more = \[([^\]]+)\]", text)
        (self.x_link, self.link_l, self.link_w, self.link_h, self.x_xmc, self.x_xiao, self.face_z, self.ceil_z, self.flange,
         self.cap_d, self.cap_t, self.btn_h, self.dish, self.btn_len, self.boss) = map(float, more.group(1).split(","))
        self.posts, self.post_y = [float(v) for v in p.group(1).split(",")], float(p.group(2))
        self.imu_r = np.hypot(self.iw / 2 + SLACK, self.ih / 2 + SLACK)


def sculpt(z):
    """-> xs, angles, radius grid"""
    rng = np.random.default_rng(SEED)
    # the grid and the flakes are laid out from the collar joint, so a longer handle
    # leaves collar, shaft and tip exactly as they were (parts already printed still match)
    x0, x1 = -z.wall, z.x_end + BLADE + 8           # cut to the blunt end later
    tip = BLADE - END_SKIN - z.il - 2 * SLACK - SPIGOT
    xs = z.x_end + DX * np.arange(np.floor((x0 - z.x_end) / DX), np.ceil((x1 - z.x_end) / DX) + 1)
    xs[0] = x0
    X, A = np.meshgrid(xs, np.linspace(0, 2 * np.pi, NT, endpoint=False), indexing="ij")
    b = X - z.x_end
    handle = octagon(A, z.out_w / 2, z.out_h / 2, 4) - 0.02
    # blade: uneven long faces that twist slowly
    h = np.interp(b, *np.array(PROFILE).T)
    h = np.repeat(np.convolve(np.pad(h[:, 0], 12, mode="edge"), np.ones(25) / 25, "valid")[:, None], NT, 1)
    blade = np.full_like(X, 1e9)
    for i in range(FACES):
        phi = 2 * np.pi * (i + rng.uniform(-0.17, 0.17)) / FACES + 0.0032 * np.clip(b, 0, None)
        c = np.cos(A - phi)
        blade = np.where(c > 0.2, np.minimum(blade, h * rng.uniform(0.97, 1.06) / np.maximum(c, 0.2)), blade)
    k = step(b, 1.0, 12.0)
    base = np.where(b <= 0, handle, (1 - k) * handle + k * blade)

    # how deep each spot may be carved
    inner = octagon(A, z.in_w / 2, z.in_h / 2, 0.8)
    depth = np.where(b <= 0, base - inner - MIN_HANDLE_WALL, 0.34 * base)
    depth = np.where(b > tip - 6, np.minimum(depth, base - z.imu_r - MIN_TIP_WALL), depth)
    joint = np.abs(b - JOINT) < PIN_LEN + 3
    depth = np.where(joint, np.minimum(depth, base - PIN_D / 2 - 2.2), depth)
    Yb, Zb = base * np.cos(A), base * np.sin(A)
    def calm(d, r0, r1, keep):              # shallow near features
        nonlocal depth
        depth = depth * (keep + (1 - keep) * step(d, r0, r1))
    for p in z.posts:
        for s in (-1, 1):
            calm(np.where(np.abs(Zb) > 8, np.hypot(X - p, Yb - s * z.post_y), 99), 2.6, 8, 0.3)
    for sx in (z.cap_in / 2, z.x_end - z.spigot / 2):
        calm(np.where(np.abs(Zb) > 8, np.hypot(X - sx, Yb), 99), 3.0, 7, 0.2)
    calm(np.where(Zb > 6, np.hypot(X - z.x_end - JOINT + PIN_LEN / 4, Yb), 99), 4, 9, 0.1)          # shaft lock
    calm(np.where(Yb > 6, np.hypot(X - z.x_end - tip - SPIGOT / 2, Zb), 99), 4, 9, 0.1)             # tip lock
    depth = np.clip(depth, 0, None)

    # strike flakes: broad on the grip, long and narrow on the blade
    carve = np.full_like(X, -9.0)
    def strike(x, rng):
        """one ring of flakes; returns their length"""
        u = float(np.clip((x - z.x_end + 12) / 60, 0, 1))       # 0 grip .. 1 blade
        taper = float(np.clip((x - z.x_end) / BLADE, 0, 1))
        half = float(np.interp(x - z.x_end, [p[0] for p in PROFILE], [p[1] for p in PROFILE]))
        wide = (1 - u) * 11.5 + u * max(2.2, 0.62 * half)        # half-width of a flake
        long = (1 - u) * 13.0 + u * max(7.0, 17.0 * (1 - 0.6 * taper))
        n = max(5, int(round(2 * np.pi * half / (wide * 0.92))))
        turn = rng.uniform(0, 2 * np.pi)
        for j in range(n):
            xc, ac = x + rng.uniform(-0.5, 0.5) * long, (turn + 2 * np.pi * (j + rng.uniform(-0.35, 0.35)) / n) % (2 * np.pi)
            i0 = int(np.clip(np.searchsorted(xs, xc), 0, len(xs) - 1))
            rc = base[i0, int(ac / (2 * np.pi) * NT) % NT]
            a, c = long * rng.uniform(0.8, 1.35), wide * rng.uniform(0.75, 1.3)
            lo, hi = np.searchsorted(xs, [xc - 2 * a, xc + 2 * a])
            if hi <= lo:
                continue
            w = slice(lo, hi)
            v = -np.sin(ac) * (Yb[w] - rc * np.cos(ac)) + np.cos(ac) * (Zb[w] - rc * np.sin(ac))
            du = X[w] - xc
            t = rng.uniform(-0.8, 0.8) * (1 - 0.75 * u)
            p, q = du * np.cos(t) + v * np.sin(t), -du * np.sin(t) + v * np.cos(t)
            d = rng.uniform(0.25, 1.25) * (1 - 0.35 * taper)
            # a tilted, gently hollow facet
            tilt = rng.uniform(-0.7, 0.7) * (0.4 + d)
            lean = rng.uniform(-0.7, 0.7) * (0.4 + d)
            dish = d * (1 - 0.75 * (p / a) ** 2 - 0.75 * (q / c) ** 2) + tilt * p / a + lean * q / c
            if rng.random() < 0.3:          # faint ripples, fading away from the strike
                rho = np.hypot(p + 1.0 * a, q)
                dish = dish + 0.022 * np.cos(2 * np.pi * rho / 3.1) * np.exp(-rho / (0.8 * a))
            facing = np.cos(A[w] - ac) > 0.15
            carve[w] = np.where(facing, np.maximum(carve[w], dish), carve[w])
        return long

    x, ahead, behind = z.x_end - 12.0, np.random.default_rng(SEED + 1), np.random.default_rng(SEED + 2)
    while x < x1 + 4:
        x += 0.62 * strike(x, ahead)
    x = z.x_end - 20.0
    while x > x0 - 8:
        x -= 0.62 * strike(x, behind)
    carve = np.clip(carve, 0, None)
    # ease into the depth limit instead of a hard flat
    soft = np.maximum(depth, 1e-6)
    carve = np.where(carve < 0.75 * soft, carve, soft * (0.75 + 0.25 * np.tanh((carve / soft - 0.75) / 0.25)))
    # thumb rest over the buttons: one smooth shallow dish instead of facets
    mid = z.x_btn + z.btn_pitch / 2
    e = np.where(Zb > 8, ((X - mid) / THUMB[0]) ** 4 + (Yb / THUMB[1]) ** 4, 99)
    k = 1 - step(e, 0.55, 1.35)
    carve = (1 - k) * carve + k * z.dish
    r = np.maximum(base - np.minimum(carve, depth), 0.3)
    return xs, A[0], r


def solid(v, f):
    s = m3.Manifold(m3.Mesh(np.asarray(v, np.float32), np.asarray(f, np.uint32)))
    if s.status() != m3.Error.NoError or s.volume() <= 0:
        sys.exit(f"broken or inside-out mesh ({s.status()}, {s.volume():.0f} mm3)")
    return s


def surface(xs, an, r):
    n, t = len(xs), len(an)
    v = np.stack([np.repeat(xs[:, None], t, 1), r * np.cos(an), r * np.sin(an)], -1).reshape(-1, 3)
    i, j = np.meshgrid(np.arange(n - 1), np.arange(t), indexing="ij")
    a, b = i * t + j, i * t + (j + 1) % t
    f = [np.stack([a, b, a + t], -1).reshape(-1, 3), np.stack([b, b + t, a + t], -1).reshape(-1, 3)]
    v = np.vstack([v, [[xs[0], 0, 0], [xs[-1], 0, 0]]])
    k, last = np.arange(t), (n - 1) * t
    f += [np.stack([np.full(t, n * t), (k + 1) % t, k], -1), np.stack([np.full(t, n * t + 1), last + k, last + (k + 1) % t], -1)]
    return solid(v, np.vstack(f))


def load(name):
    t = trimesh.load(os.path.join(BUILD, name + ".stl"))
    return solid(t.vertices, t.faces)


def box(x0, x1, w, h):
    return m3.Manifold.cube([x1 - x0, w, h]).translate([x0, -w / 2, -h / 2])


def rod_x(d, x0, x1):
    return m3.Manifold.cylinder(x1 - x0, d / 2, d / 2, 64).rotate([0, 90, 0]).translate([x0, 0, 0])


def rod_y(x, d, y0, y1):
    return m3.Manifold.cylinder(y1 - y0, d / 2, d / 2, 48).rotate([-90, 0, 0]).translate([x, y0, 0])


def rod_z(x, d, z0, z1):
    return m3.Manifold.cylinder(z1 - z0, d / 2, d / 2, 48).translate([x, 0, z0])


def keyed(d, x0, x1, flat):
    return rod_x(d, x0, x1) - box(x0 - 1, x1 + 1, d + 2, d).translate([0, 0, d / 2 + flat])


def main():
    z = Sizes(sys.stdin.read())
    outer = surface(*sculpt_grid(z))
    front, joint, end = z.x_end, z.x_end + JOINT, z.x_end + BLADE
    bay1 = end - END_SKIN
    bay0 = bay1 - z.il - 2 * SLACK                          # IMU sits in bay0..bay1
    tip = bay0 - SPIGOT                                     # shaft / tip split
    # blunt, broken end: a few flat breaks instead of a point
    for tilt, turn, off in ((7, 0.5, 0.0), (33, 2.1, 8.6), (38, 3.6, 9.4), (31, 5.2, 8.4), (44, 1.1, 11.2), (41, 4.4, 10.6)):
        t = np.radians(tilt)
        n = (np.cos(t), np.sin(t) * np.cos(turn), np.sin(t) * np.sin(turn))
        keep = n[0] * (end - 1.2) + (0 if off == 0 else off * np.sin(t))
        outer = outer.trim_by_plane((-n[0], -n[1], -n[2]), -keep)
    raw = {n: load(n + "_raw") for n in ("bottom", "top", "cap")}
    pieces = {n: s ^ outer for n, s in raw.items()}

    # collar: plugs into the handle, hollow for the wires
    plug = box(front - z.spigot + 0.3, front + 1, z.in_w - 0.5, z.in_h - 0.5)
    corner = (z.in_w + z.in_h - 1.6 - 1.2) / np.sqrt(2)
    plug ^= box(front - z.spigot, front + 2, corner, corner).rotate([45, 0, 0])
    collar = (outer ^ box(front, joint, 80, 80)) + plug
    hollow = z.in_h - 0.5 - 2 * (z.ins_len + 1.2)
    collar -= box(front - z.spigot - 1, front + 12, 14, hollow)
    collar -= rod_z(front - z.spigot / 2, z.ins_d, -z.in_h / 2 - 1, z.in_h / 2 + 1)       # inserts, set from outside
    flat = PIN_D / 2 - 0.8
    socket = keyed(PIN_D + 0.3, joint - PIN_LEN / 2 - 0.5, joint + PIN_LEN / 2 + 0.5, flat + 0.15)
    wire = rod_x(WIRE_D, front + 11, bay0 + 1)
    # shaft: hollow, its front plug slides into the tip behind the IMU
    shaft = (outer ^ box(joint, tip, 80, 80)) + box(tip - 1, bay0 - SLACK, z.iw + 2 * SLACK - 0.3, z.ih + 2 * SLACK - 0.3)
    # tip: closed block, IMU slides in from behind
    bay = box(tip - 1, bay1, z.iw + 2 * SLACK, z.ih + 2 * SLACK)
    tip_block = (outer ^ box(tip, end + 20, 80, 80)) - bay
    # locks: insert in the outer part, the screw's end bears on the part inside it
    tip_floor, tx = z.iw / 2 + SLACK + 1.0, tip + SPIGOT / 2
    tip_lock = rod_y(tx, z.screw, z.iw / 2 - 1.2, 25) + rod_y(tx, z.ins_d, tip_floor, 25)
    dimple = rod_y(tx, z.screw, z.iw / 2 - 1.0, 25)
    imu = box(bay0 + SLACK, bay1 - SLACK, z.iw, z.ih)
    slide = box(tip, bay1 - SLACK, z.iw, z.ih)
    # the pin is printed on the shaft; a screw in the collar presses on its flat
    lx, lock_floor = joint - PIN_LEN / 4, flat + 0.15 + 1.0
    lock = rod_z(lx, z.screw, flat - 0.5, 30) + rod_z(lx, z.ins_d, lock_floor, 30)
    pin_body = keyed(PIN_D, joint - PIN_LEN / 2, joint + 1, flat)
    # every insert needs its full length of plastic round it
    ring = z.ins_d / 2 + z.ins_wall
    def grip(name, host, cyl, want=z.ins_len):
        full = cyl(2 * ring, want)
        lost = (full - host).volume() / full.volume()
        if lost > 0.02:
            sys.exit(f"{name}: {100 * lost:.0f}% of the plastic round the insert is missing")
    grip("shaft lock insert", collar - socket, lambda d, n: rod_z(lx, d, lock_floor, lock_floor + n))
    grip("tip lock insert", tip_block, lambda d, n: rod_y(tx, d, tip_floor, tip_floor + n))
    h = z.in_h / 2 - 0.25
    solid_collar = (outer ^ box(front, joint, 80, 80)) + plug - box(front - z.spigot - 1, front + 12, 14, hollow)
    for sgn in (-1, 1):
        zz = sorted((sgn * h, sgn * (h - z.ins_len)))
        grip("collar plug insert", solid_collar, lambda d, n: rod_z(front - z.spigot / 2, d, *zz))
    for p in z.posts:
        for sgn in (-1, 1):
            c = lambda d: m3.Manifold.cylinder(z.ins_len, d / 2, d / 2, 48).translate([p, sgn * z.post_y, -z.ins_len - 0.2])
            need = c(2 * ring - 0.1) - c(z.ins_d + 0.02)
            if (need - pieces["bottom"]).volume() > 0.03 * need.volume():
                sys.exit(f"post at x = {p:.0f}: not enough plastic round its insert")
    pieces["collar"], pieces["shaft"], pieces["tip"] = collar - socket - wire - lock, (shaft + pin_body) - wire - dimple, tip_block - tip_lock
    # booleans can leave specks along the carved skin: drop dust, refuse real chunks
    for n, s in pieces.items():
        parts = sorted(s.decompose(), key=lambda q: -q.volume())
        lost = sum(q.volume() for q in parts[1:])
        if lost > 1.0:
            sys.exit(f"{n} comes apart: {len(parts)} pieces, {lost:.1f} mm3 loose")
        pieces[n] = parts[0]

    # ---- checks on the finished meshes ----
    bad, names = [], list(pieces)
    for i, a in enumerate(names):
        for b in names[i + 1:]:
            v = (pieces[a] ^ pieces[b]).volume()
            if v > 0.5:
                bad.append(f"{a} overlaps {b} by {v:.1f} mm3")
        for what, part in (("the boards", load("parts_raw")), ("the IMU", imu)) + ((("the IMU's way in", slide),) if a == "tip" else ()):
            v = (pieces[a] ^ part).volume()
            if v > 0.5:
                bad.append(f"{a} hits {what}: {v:.1f} mm3")
    # carving must leave the wall everywhere: a thinner skin must fit inside the carved surface
    xs, an, _ = sculpt_grid(z)
    for label, lo, hi, rad, want in (("handle", 1, front - 0.5, lambda a: octagon(a, z.in_w / 2, z.in_h / 2, 0.8), MIN_HANDLE_WALL),
                                     ("tip", tip - 2, bay1, lambda a: octagon(a, z.iw / 2 + SLACK, z.ih / 2 + SLACK, 0), MIN_TIP_WALL),
                                     ("joint", joint - PIN_LEN / 2, joint + PIN_LEN / 2, lambda a: np.full_like(a, PIN_D / 2 + 0.15), 1.8)):
        skin = surface(np.linspace(lo, hi, 60), an, np.repeat((rad(an) + want - 0.1)[None], 60, 0))
        v = (skin - outer).volume()
        if v > 0.5:
            bad.append(f"{label} wall thinner than {want} mm ({v:.1f} mm3 missing)")
    reach = m3.Manifold.cylinder(60, z.screw / 2 - 0.05, z.screw / 2 - 0.05, 48).translate([joint - PIN_LEN / 4, 0, flat + 0.3])
    if sum((reach ^ q).volume() for q in pieces.values()) > 0.5:
        bad.append("lock screw is blocked")
    if (reach.translate([0, 0, -0.8]) ^ pieces["shaft"]).volume() < 0.5:
        bad.append("lock screw misses the pin")
    # its end must arrive before its head does; under 1 mm left, so it doesn't stand needlessly far out
    for name, rod, at, stop, least, what in (("E", rod_z, lx, flat, 0.3, ("collar", "shaft")), ("F", rod_y, tx, z.iw / 2 - 1.0, 0.0, ("tip", "shaft"))):
        hit = lambda gap: sum((rod(at, HEAD_D, stop + LOCK_LEN - gap, 40) ^ pieces[q]).volume() for q in what) > 0.1
        if hit(least):
            bad.append(f"screw {name}: its head meets the stone before its end arrives")
        if not hit(1.0):
            bad.append(f"screw {name} is too long")
    # adapter and XMC where the bank's port really is
    under = PORT - (XMC_TALL - 1.6)                          # the XMC's USB is 1.6 mm below its top
    if under < -z.in_h / 2:
        bad.append("XMC too tall to line up with the bank's port")
    usb = box(z.x_link + 0.02, z.x_link + ADAPTER[0], *ADAPTER[1:]).translate([0, 0, PORT])
    xmc = box(z.x_link + ADAPTER[0], z.x_link + ADAPTER[0] + 52.08, 14.11, XMC_TALL).translate([0, 0, under + XMC_TALL / 2])
    screw_d = rod_z(z.x_btn + z.btn_pitch / 2, HEAD_D, z.face_z - 1.6 - 2.5, z.face_z - 1.6)
    board = box(z.x_btn + z.btn_pitch / 2 - 13, z.x_btn + z.btn_pitch / 2 + 13, 10, 3.2).translate([0, 0, z.face_z - 1.6]) + screw_d
    for name, part in (("adapter", usb), ("XMC", xmc)):
        if sum((part ^ q).volume() for q in pieces.values()) > 0.5 or (part ^ board).volume() > 0.3:
            bad.append(f"{name} does not fit at the bank's port")
    cover = box(bay1, bay1 + 2.0, z.iw + 2 * SLACK, z.ih + 2 * SLACK) - outer
    if cover.volume() > 0.5:
        bad.append(f"less than 2 mm of stone in front of the IMU ({cover.volume():.1f} mm3 missing)")
    # the lid over the two button caps must still be there to hold their flanges in
    for k in (0, 1):
        ring = m3.Manifold.cylinder(1.0, z.flange / 2, z.flange / 2, 48) - m3.Manifold.cylinder(1.0, z.btn_hole / 2 + 0.02, z.btn_hole / 2 + 0.02, 48)
        if (ring.translate([z.x_btn + k * z.btn_pitch, 0, z.ceil_z]) - pieces["top"]).volume() > 0.5:
            bad.append("less than 1 mm of lid over the buttons")
    caps = load("caps_raw")
    top_of_lid = pieces["top"].trim_by_plane((1, 0, 0), z.x_btn - 4).trim_by_plane((-1, 0, 0), -(z.x_btn + z.btn_pitch + 4)).bounding_box()[5]
    if caps.bounding_box()[5] < top_of_lid + 0.8:
        bad.append("button caps don't stand at least 0.8 mm above the lid")
    if z.flange < z.btn_hole + 1.5:
        bad.append("cap flange too small: it could fall out through the lid")
    for dz in (0.0, -0.15, -0.3):                                                # they must move: 0.3 mm of travel
        v = sum((caps.translate([0, 0, dz]) ^ q).volume() for q in pieces.values())
        if v > 0.3:
            bad.append(f"button caps rub on the lid ({v:.1f} mm3 at {dz} mm)")
    mid = z.x_btn + z.btn_pitch / 2
    need = (m3.Manifold.cylinder(z.ins_len, z.boss / 2 - 0.1, z.boss / 2 - 0.1, 48) - m3.Manifold.cylinder(z.ins_len, z.ins_d / 2 + 0.02, z.ins_d / 2 + 0.02, 48)).translate([mid, 0, z.face_z])
    if (need - pieces["top"]).volume() > 0.03 * need.volume():
        bad.append("not enough plastic round the button strip's insert")
    if bad:
        sys.exit("CHECK FAILED\n  " + "\n  ".join(bad))

    turn = {"bottom": lambda s: s.rotate([180, 0, 0]), "top": lambda s: s, "cap": lambda s: s.rotate([0, -90, 0]),
            "collar": lambda s: s.rotate([0, 90, 0]), "shaft": lambda s: s.rotate([0, 90, 0]), "tip": lambda s: s.rotate([0, -90, 0])}      # joint face on the bed; shaft: pin up, so pin and joint face need no support
    total = 0
    for n, s in pieces.items():
        s = s.simplify(0.006)
        for path, q in (("wand-" + n, turn[n](s)), ("place-" + n, s)):
            lo = q.bounding_box()[2]
            q = q.translate([0, 0, -lo]) if path.startswith("wand-") else q
            g = q.to_mesh()
            t = trimesh.Trimesh(g.vert_properties[:, :3], g.tri_verts, process=False)
            t.export(os.path.join(BUILD, path + ".stl"))
            if path.startswith("wand-"):
                e, total = t.extents, total + s.volume()
                print(f"{n:7s} {e[0]:6.1f} x {e[1]:5.1f} x {e[2]:5.1f} mm on the bed  {s.volume() / 1000:5.1f} cm3  {len(t.faces):7d} triangles  closed={t.is_watertight}")
    print(f"obsidian: all checks passed, {end + z.wall:.0f} mm long, {total / 1000:.0f} cm3; buttons {z.x_btn:.0f} and {z.x_btn + z.btn_pitch:.0f} mm from the butt, "
          f"IMU {end - bay1 + SLACK:.0f} mm from the end")


_grid = {}


def sculpt_grid(z):
    if not _grid:
        _grid["g"] = sculpt(z)
    return _grid["g"]


if __name__ == "__main__":
    main()
