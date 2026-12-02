#!/usr/bin/env python3
"""Synthesize the original sound effects into sounds/*.wav (just synth).

Overwrites the WAVs it makes. To use a recording instead, replace the WAV and
delete its function here.
"""

import array, math, os, random, wave
from gen_sounds import RATE, SOUNDS


def tone(freq, t):
    return math.sin(2 * math.pi * freq * t)


def sweep(seconds, f0, f1, decay, shape=math.sin):
    """falling or rising tone with an exponential decay"""
    out, phase, n = [], 0.0, int(seconds * RATE)
    for i in range(n):
        phase += 2 * math.pi * f0 * (f1 / f0) ** (i / n) / RATE
        out.append(shape(phase) * math.exp(-decay * i / RATE))
    return out


def square(phase):
    return 0.6 if math.sin(phase) > 0 else -0.6


def noise(seconds, cutoff0, cutoff1, envelope, rng):
    """noise through a low-pass whose cutoff moves from cutoff0 to cutoff1 Hz"""
    out, low, n = [], 0.0, int(seconds * RATE)
    for i in range(n):
        x = i / n
        a = 1 - math.exp(-2 * math.pi * cutoff0 * (cutoff1 / cutoff0) ** x / RATE)
        low += a * (rng.uniform(-1, 1) - low)
        out.append(low * envelope(x))
    return out


def mix(*layers):
    """(samples, gain, start seconds) layers added together"""
    out = [0.0] * max(int(at * RATE) + len(s) for s, _, at in layers)
    for s, gain, at in layers:
        for i, v in enumerate(s):
            out[int(at * RATE) + i] += v * gain
    return out


def fade(x):
    return (1 - x) ** 2


def swell(x):
    return math.sin(math.pi * x) ** 1.5


def note(freq, seconds, decay):
    return [(tone(freq, i / RATE) + 0.35 * tone(2 * freq, i / RATE) + 0.15 * tone(3 * freq, i / RATE))
            * math.exp(-decay * i / RATE) for i in range(int(seconds * RATE))]


def fire_cast(r):
    return mix((noise(0.45, 400, 3500, swell, r), 2.0, 0), (sweep(0.4, 120, 320, 5), 0.5, 0))


def fire_hit(r):  # crack, thump, rumbling tail
    return mix((noise(0.06, 9000, 3000, fade, r), 1.2, 0), (sweep(0.45, 160, 38, 7), 1.8, 0),
               (noise(0.95, 1800, 150, fade, r), 2.6, 0.01))


def zap_cast(r):
    buzz = sweep(0.4, 90, 420, 1, square)
    return mix(([v * (i / len(buzz)) * (1 if (i // 330) % 2 else 0.4) for i, v in enumerate(buzz)], 0.7, 0),
               (noise(0.4, 900, 6000, lambda x: x * x * (1 - x) * 4, r), 0.8, 0))


def zap_hit(r):  # snap, electric sweep, thunder
    return mix((noise(0.09, 11000, 5000, fade, r), 1.6, 0), (sweep(0.22, 2400, 110, 12, square), 0.8, 0),
               (sweep(0.4, 110, 32, 6), 1.4, 0.02), (noise(1.1, 900, 90, fade, r), 3.2, 0.04))


def shield_up(r):
    return mix((sweep(0.5, 330, 990, 4), 0.6, 0), (sweep(0.5, 495, 1485, 5), 0.35, 0.03),
               (noise(0.4, 5000, 8000, swell, r), 0.15, 0))


def block(r):  # metallic clang
    return mix(*[(note(f, 0.4, d), g, 0) for f, d, g in [(523, 10, .5), (1187, 14, .4), (1873, 18, .3), (2659, 24, .2)]],
               (noise(0.03, 9000, 4000, fade, r), 1.0, 0))


def heal(r):
    return mix(*[(note(f, 0.4, 7), 0.5, i * 0.08) for i, f in enumerate([523.25, 659.25, 783.99, 1046.5])])


def fizzle(r):
    return mix((sweep(0.3, 260, 80, 6, square), 0.6, 0), (noise(0.25, 2500, 400, fade, r), 0.6, 0))


def count(r):
    return note(587.33, 0.16, 18)


def start(r):
    return mix((note(1174.66, 0.5, 6), 0.8, 0), (note(880, 0.5, 6), 0.4, 0), (noise(0.05, 8000, 3000, fade, r), 0.5, 0))


def victory(r):
    chord = [(note(f, 0.9, 3), 0.4, 0.45) for f in (523.25, 659.25, 783.99, 1046.5)]
    return mix(*[(note(f, 0.3, 9), 0.6, i * 0.15) for i, f in enumerate([392, 523.25, 659.25])], *chord)


def perfect(r):  # near-perfect gesture: quick bright rising arpeggio with a shimmer
    arp = [(note(f, 0.35, 11), 0.5, i * 0.045) for i, f in enumerate([1318.51, 1567.98, 1975.53, 2637.02])]
    return mix(*arp, (note(3951.07, 0.4, 9), 0.25, 0.18), (noise(0.45, 6000, 11000, swell, r), 0.25, 0.02))


def save(name, samples):
    peak = max(abs(v) for v in samples)
    n, edge = len(samples), int(0.005 * RATE)  # 5 ms fade-out: no click at the end
    data = array.array("h", (int(v / peak * 29000 * min(1, (n - 1 - i) / edge)) for i, v in enumerate(samples)))
    with wave.open(os.path.join(SOUNDS, name + ".wav"), "wb") as w:
        w.setnchannels(1), w.setsampwidth(2), w.setframerate(RATE)
        w.writeframes(data.tobytes())


if __name__ == "__main__":
    for f in (fire_cast, fire_hit, zap_cast, zap_hit, shield_up, block, heal, fizzle, count, start, victory, perfect):
        save(f.__name__, f(random.Random(f.__name__)))
