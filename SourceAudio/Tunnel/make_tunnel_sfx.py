"""Synthesizes the seamless tunnel loops as mono 48 kHz 16-bit WAV files next to this script."""
import math
import random
import wave
from array import array
from pathlib import Path

RATE = 48000
TAU = 2 * math.pi


def save(name, data, peak):
    top = max(abs(x) for x in data)
    out = array('h', (int(x / top * peak * 32767) for x in data))
    with wave.open(str(Path(__file__).parent / name), 'wb') as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE); w.writeframes(out.tobytes())


def wind(seconds, rng):
    """Noise through two slowly moving resonators. The tail is crossfaded into the start."""
    n, fade = int(seconds * RATE), 2 * RATE
    out = [0.0] * (n + fade)
    for base, sweep, period, gain in ((210, 60, seconds, 1.0), (430, 150, seconds / 2, .38)):
        y1 = y2 = 0.0
        for i in range(n + fade):
            if i % 64 == 0:
                p = TAU * i / RATE / period
                f = base + sweep * math.sin(p) + sweep * .4 * math.sin(2 * p + 1)
                r = .9965
                a, b = 2 * r * math.cos(TAU * f / RATE), -r * r
                g = gain * (.55 + .45 * math.sin(p + base)) * (1 - r)
            y = rng.uniform(-1, 1) * g + a * y1 + b * y2
            y2, y1 = y1, y
            out[i] += y
    low = 0.0
    for i in range(n + fade):  # rumble
        low += .004 * (rng.uniform(-1, 1) - low)
        out[i] += low * .5
    for i in range(fade):
        k = i / fade
        out[i] = out[i] * math.sin(k * math.pi / 2) + out[n + i] * math.cos(k * math.pi / 2)
    return out[:n]


def drip(out, at, freq, gain, echoes):
    """A plink that rises in pitch, with dulling echoes that wrap around the loop."""
    n = len(out)
    for k in range(echoes + 1):
        g, start = gain * .5 ** k, int((at + .21 * k + .013 * k * k) * RATE)
        phase = 0.0
        for i in range(int(.16 * RATE)):
            t = i / RATE
            phase += TAU * freq * (1 + 1.6 * t) / RATE
            out[(start + i) % n] += g * math.sin(phase) * min(1, t / .002) * math.exp(-t / (.022 + .012 * k))


rng = random.Random(7)
bed = wind(16, rng)
top = max(abs(x) for x in bed)
bed = [x / top for x in bed]
for at, f in ((1.7, 1250), (4.9, 930), (7.2, 1480), (10.6, 1080), (11.1, 1330), (14.3, 870)):
    drip(bed, at, f, .2, 5)
save('tunnel_ambience_loop.wav', bed, .6)

near = [0.0] * (5 * RATE)
low = high = 0.0
for i in range(len(near)):
    x = rng.uniform(-1, 1)
    low += .25 * (x - low); high += .06 * (low - high)
    near[i] = (low - high) * .02
for k in range(13):
    drip(near, k * 5 / 13 + rng.uniform(0, .16), rng.uniform(850, 1900), rng.uniform(.45, 1), 2)
save('tunnel_drip_loop.wav', near, .7)
