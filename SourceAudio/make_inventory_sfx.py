"""Synthesizes the four inventory sound effects as mono 48 kHz 16-bit WAV files.

Usage: python make_inventory_sfx.py <output folder>
"""
import math
import random
import struct
import sys
import wave
from pathlib import Path

RATE = 48000
TAU = 2 * math.pi


def env(t, attack, decay):
    """Fast linear attack, exponential decay."""
    if t < attack:
        return t / attack
    return math.exp(-(t - attack) / decay)


class OnePole:
    """One-pole low-pass; cutoff in Hz."""

    def __init__(self, cutoff):
        self.a = math.exp(-TAU * cutoff / RATE)
        self.y = 0.0

    def __call__(self, x):
        self.y = (1 - self.a) * x + self.a * self.y
        return self.y


def chime(t, freq, decay, phase_mod=0.0):
    """Bell-ish tone: fundamental plus inharmonic partials."""
    tone = (math.sin(TAU * freq * t + phase_mod)
            + 0.45 * math.sin(TAU * freq * 2.76 * t)
            + 0.2 * math.sin(TAU * freq * 5.4 * t))
    return tone * math.exp(-t / decay)


def pouch_open(rng):
    length = 0.42
    low = OnePole(2600)
    high = OnePole(500)
    out = []
    for i in range(int(length * RATE)):
        t = i / RATE
        # Cloth/leather rustle: band-passed noise with a few grain bumps.
        noise = rng.uniform(-1, 1)
        band = low(noise) - high(noise)
        grains = 0.6 + 0.4 * math.sin(TAU * 23 * t) ** 2
        rustle = band * grains * env(t, 0.012, 0.09) * 1.6
        # Soft rising shimmer once the pouch is open.
        st = t - 0.05
        shimmer = 0.0
        if st > 0:
            freq = 880 + 440 * min(st / 0.12, 1.0)
            shimmer = 0.22 * math.sin(TAU * freq * st) * env(st, 0.02, 0.14)
            shimmer += 0.12 * math.sin(TAU * freq * 1.5 * st) * env(st, 0.03, 0.11)
        out.append(rustle + shimmer)
    return out


def pouch_store(rng):
    length = 0.3
    low = OnePole(3000)
    out = []
    phase = 0.0
    for i in range(int(length * RATE)):
        t = i / RATE
        # Downward "whoop" as the item shrinks away.
        freq = 950 * math.exp(-t / 0.07) + 260
        phase += TAU * freq / RATE
        whoop = 0.5 * math.sin(phase) * env(t, 0.006, 0.07)
        # Small pop where it lands in the pouch.
        pt = t - 0.13
        pop = 0.0
        if pt > 0:
            pop = 0.55 * math.sin(TAU * 180 * pt) * math.exp(-pt / 0.025)
            pop += 0.3 * low(rng.uniform(-1, 1)) * math.exp(-pt / 0.012)
        out.append(whoop + pop)
    return out


def circle_equip(rng):
    length = 0.85
    crackle_filter = OnePole(6000)
    out = []
    for i in range(int(length * RATE)):
        t = i / RATE
        # Brief electric crackle when the circle touches the glove.
        crackle = 0.0
        if t < 0.12 and rng.random() < 0.08:
            crackle = rng.uniform(-1, 1)
        crackle = crackle_filter(crackle) * 2.2 * env(t, 0.002, 0.05)
        # Seal resonance: two chimes a fifth apart with a slow shimmer.
        wobble = 0.6 * math.sin(TAU * 5.5 * t)
        seal = 0.32 * chime(t, 659.25, 0.32, wobble) + 0.22 * chime(t, 987.77, 0.26)
        seal *= min(t / 0.008, 1.0)
        # Low thump for weight.
        thump = 0.4 * math.sin(TAU * 110 * t) * math.exp(-t / 0.06)
        out.append(crackle + seal + thump)
    return out


def circle_fizzle(rng):
    length = 0.6
    low = OnePole(1800)
    out = []
    gate = 0.0
    phase = 0.0
    for i in range(int(length * RATE)):
        t = i / RATE
        # Sputtering crackle: random gates that thin out as it dies.
        if rng.random() < 0.004 * (1 - t / length):
            gate = 1.0
        gate *= 0.9985
        sputter = low(rng.uniform(-1, 1)) * gate * 1.8
        # Sagging tone: the spell trying and failing.
        freq = 420 * math.exp(-t / 0.25) + 70
        phase += TAU * freq / RATE
        sag = 0.28 * math.sin(phase) * env(t, 0.01, 0.18)
        out.append((sputter + sag) * env(t, 0.004, 0.3))
    return out


def write(path, samples, peak=0.7):
    largest = max(abs(s) for s in samples) or 1.0
    fade = int(0.01 * RATE)
    frames = bytearray()
    for i, s in enumerate(samples):
        tail = min(1.0, (len(samples) - i) / fade)
        value = int(max(-1.0, min(1.0, s / largest * peak * tail)) * 32767)
        frames += struct.pack("<h", value)
    with wave.open(str(path), "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(RATE)
        file.writeframes(bytes(frames))
    print(f"{path.name}: {len(samples) / RATE:.2f}s")


def main():
    folder = Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    rng = random.Random(7)
    write(folder / "pouch_open.wav", pouch_open(rng), 0.55)
    write(folder / "pouch_store.wav", pouch_store(rng), 0.6)
    write(folder / "circle_equip.wav", circle_equip(rng), 0.7)
    write(folder / "circle_fizzle.wav", circle_fizzle(rng), 0.65)


if __name__ == "__main__":
    main()
