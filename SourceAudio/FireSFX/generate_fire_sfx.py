"""Extracts and synthesizes a pack of Roy Mustang / Fire & Explosion SFX
as mono 48 kHz 16-bit PCM WAV files (Unreal Engine / Meta Quest VR ready).

Usage:
    uv run --with numpy --with scipy python generate_fire_sfx.py <source_audio.wav> <output_dir>
"""

import math
import sys
import wave
from pathlib import Path

import numpy as np
from scipy import signal

SR = 48000
TAU = 2.0 * math.pi


def read_wav_mono_48k(path: Path) -> np.ndarray:
    with wave.open(str(path), "rb") as w:
        sr_in = w.getframerate()
        ch = w.getnchannels()
        sw = w.getsampwidth()
        n = w.getnframes()
        raw = w.readframes(n)
    if sw != 2:
        raise ValueError(f"Expected 16-bit PCM WAV, got {sw * 8}-bit")
    data = np.frombuffer(raw, dtype=np.int16).astype(np.float64) / 32768.0
    if ch > 1:
        data = data.reshape(-1, ch).mean(axis=1)
    if sr_in != SR:
        g = math.gcd(SR, sr_in)
        data = signal.resample_poly(data, SR // g, sr_in // g)
    return data


def write_wav_mono_48k(path: Path, x: np.ndarray, peak_db: float = -1.0) -> None:
    x = np.asarray(x, dtype=np.float64)
    # DC-blocking high-pass at 26 Hz
    sos_dc = signal.butter(2, 26.0, btype="highpass", fs=SR, output="sos")
    x = signal.sosfilt(sos_dc, x)

    # Gentle soft limiter to keep punch while controlling peaks
    max_abs = np.max(np.abs(x)) + 1e-12
    target_lin = 10.0 ** (peak_db / 20.0)
    x = x / max_abs * target_lin
    x = np.clip(x, -0.999, 0.999)

    pcm = np.round(x * 32767.0).astype(np.int16)
    with wave.open(str(path), "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())
    rms = np.sqrt(np.mean(x**2)) + 1e-12
    print(f"  wrote {path.name:36s} | {len(x)/SR:5.2f}s | rms={20*math.log10(rms):5.1f} dBFS | peak={peak_db:4.1f} dBFS")


def sos_filter(x: np.ndarray, btype: str, cutoff, order: int = 4) -> np.ndarray:
    sos = signal.butter(order, cutoff, btype=btype, fs=SR, output="sos")
    return signal.sosfilt(sos, x)


def soft_saturate(x: np.ndarray, drive: float = 1.5) -> np.ndarray:
    return np.tanh(x * drive) / math.tanh(drive)


def make_seamless_loop(x: np.ndarray, target_sec: float, xfade_sec: float = 0.45) -> np.ndarray:
    """Create a seamless circular-crossfaded loop of target_sec from source x."""
    target_n = int(target_sec * SR)
    xf_n = min(int(xfade_sec * SR), target_n // 3)
    # If x is shorter than target_n + xf_n, tile with equal-power overlap-add first
    if len(x) < target_n + xf_n:
        seg = x.copy()
        ov = min(int(0.35 * SR), len(seg) // 3)
        step = len(seg) - ov
        pieces = []
        # Alternate slightly varied slices to avoid mechanical periodicity
        cur = seg
        out = seg.copy()
        while len(out) < target_n + xf_n:
            # Take a slightly offset view of seg (re-ordered half)
            half = len(seg) // 2
            nxt = np.concatenate([seg[half:], seg[:half]]) if len(pieces) % 2 == 0 else seg
            t = np.linspace(0, 1, ov)
            fade_out = np.cos(t * math.pi * 0.5)
            fade_in = np.sin(t * math.pi * 0.5)
            out[-ov:] = out[-ov:] * fade_out + nxt[:ov] * fade_in
            out = np.concatenate([out, nxt[ov:]])
            pieces.append(1)
        x = out

    body = x[:target_n].copy()
    tail = x[target_n : target_n + xf_n]
    t = np.linspace(0, 1, xf_n)
    fade_in = np.sin(t * math.pi * 0.5)
    fade_out = np.cos(t * math.pi * 0.5)
    body[:xf_n] = body[:xf_n] * fade_in + tail * fade_out
    return body


def fade_edges(x: np.ndarray, fade_in_ms: float = 3.0, fade_out_ms: float = 80.0) -> np.ndarray:
    y = x.copy()
    fi = min(int(fade_in_ms * 0.001 * SR), len(y) // 4)
    fo = min(int(fade_out_ms * 0.001 * SR), len(y) // 2)
    if fi > 0:
        y[:fi] *= np.linspace(0.0, 1.0, fi) ** 1.5
    if fo > 0:
        y[-fo:] *= np.linspace(1.0, 0.0, fo) ** 1.8
    return y


def pink_noise(rng: np.random.Generator, n: int) -> np.ndarray:
    """Fast FFT 1/f pink noise."""
    w = rng.standard_normal(n)
    spec = np.fft.rfft(w)
    freqs = np.fft.rfftfreq(n, 1.0 / SR)
    scale = 1.0 / np.maximum(freqs, 20.0) ** 0.55
    scale[0] = 0.0
    y = np.fft.irfft(spec * scale, n=n)
    return y / (np.std(y) + 1e-12)


def brown_noise(rng: np.random.Generator, n: int) -> np.ndarray:
    """Fast FFT 1/f^2 deep rumble noise."""
    w = rng.standard_normal(n)
    spec = np.fft.rfft(w)
    freqs = np.fft.rfftfreq(n, 1.0 / SR)
    scale = 1.0 / np.maximum(freqs, 25.0) ** 1.05
    scale[0] = 0.0
    y = np.fft.irfft(spec * scale, n=n)
    return y / (np.std(y) + 1e-12)


def spectral_shaped_noise(rng: np.random.Generator, n: int, ref: np.ndarray, smooth_bins: int = 35) -> np.ndarray:
    """Generate fresh organic noise matching the smoothed spectral profile of `ref`."""
    n_fft = 4096
    _, psd = signal.welch(ref, fs=SR, nperseg=min(n_fft, len(ref)))
    mag = np.sqrt(np.maximum(psd, 1e-14))
    # Smooth spectral envelope slightly
    k = min(smooth_bins, len(mag) // 4) | 1
    if k >= 3:
        mag = np.convolve(mag, np.ones(k) / k, mode="same")
    w = rng.standard_normal(n)
    spec = np.fft.rfft(w)
    freqs_w = np.fft.rfftfreq(n, 1.0 / SR)
    freqs_ref = np.linspace(0, SR / 2, len(mag))
    env = np.interp(freqs_w, freqs_ref, mag)
    y = np.fft.irfft(spec * env, n=n)
    return y / (np.std(y) + 1e-12)


def pitch_shift_resample(x: np.ndarray, ratio: float) -> np.ndarray:
    """Simple varispeed resample (ratio > 1 = higher pitch/shorter, < 1 = deeper/longer)."""
    n_out = max(16, int(len(x) / ratio))
    idx = np.linspace(0, len(x) - 1, n_out)
    return np.interp(idx, np.arange(len(x)), x)


def turbulent_env(rng: np.random.Generator, n: int, rate_hz: float = 10.0, depth: float = 0.55) -> np.ndarray:
    """Irregular convective fire turbulence envelope."""
    w = rng.standard_normal(n)
    lfo = sos_filter(w, "lowpass", rate_hz, order=2)
    lfo = lfo / (np.std(lfo) + 1e-12)
    # Softly map to [1 - depth, 1 + depth]
    return np.clip(1.0 + depth * 0.45 * lfo, 0.2, 2.0)


def generate_crackles(rng: np.random.Generator, n: int, density_hz: float = 35.0, bright: float = 1.0) -> np.ndarray:
    """Realistic sparse micro-explosion fire crackles and ember pops."""
    out = np.zeros(n, dtype=np.float64)
    count = int(density_hz * (n / SR))
    positions = rng.integers(0, max(1, n - 400), size=count)
    for pos in positions:
        dur = int(rng.uniform(0.0012, 0.0075) * SR)
        if pos + dur >= n:
            continue
        t = np.arange(dur) / SR
        amp = rng.uniform(0.15, 1.0) ** 2.2
        f0 = rng.uniform(1800, 7500) * bright
        # Sharp percussive pop: tiny damped noise burst + short resonant ping
        pop = (rng.standard_normal(dur) * 0.75 + 0.25 * np.sin(TAU * f0 * t)) * np.exp(-t / rng.uniform(0.00035, 0.0018))
        out[pos : pos + dur] += pop * amp
    out = sos_filter(out, "bandpass", [1100.0, min(14000.0, 11000.0 * bright)], order=2)
    return out / (np.max(np.abs(out)) + 1e-12)


def add_tunnel_reverb(x: np.ndarray, wet: float = 0.24, decay_sec: float = 1.1) -> np.ndarray:
    """Subtle dark underground-tunnel early reflections + diffused feedback tail."""
    pad = int(decay_sec * SR)
    buf = np.concatenate([x, np.zeros(pad)])
    # Multi-tap early reflections (stone tunnel geometry)
    taps = [(0.023, 0.34), (0.041, -0.28), (0.067, 0.23), (0.097, -0.19), (0.143, 0.15), (0.211, -0.11)]
    er = np.zeros_like(buf)
    for dt, g in taps:
        d = int(dt * SR)
        if d < len(buf):
            er[d:] += buf[:-d] * g
    # Diffused resonant tail via 4 parallel damped comb-like delays
    tail = np.zeros_like(buf)
    delays_ms = [31.7, 43.3, 59.1, 78.7]
    for dms in delays_ms:
        d = int(dms * 0.001 * SR)
        g = 0.001 ** (dms * 0.001 / max(decay_sec, 0.2))
        y = np.zeros_like(buf)
        # Vectorized chunked feedback approximation (3-4 echoes is super fast and clean)
        src = er
        cur = src.copy()
        for k in range(1, 14):
            shift = k * d
            if shift >= len(buf):
                break
            att = g**k
            if att < 0.008:
                break
            y[shift:] += cur[:-shift] * att
        tail += y * 0.25
    # Darken the reverb tail (stone absorbs highs)
    tail = sos_filter(tail, "lowpass", 1600.0, order=2)
    tail = sos_filter(tail, "highpass", 65.0, order=2)
    return buf + wet * (0.45 * er + 0.85 * tail)


def make_glove_snap(rng: np.random.Generator, variant: int = 0) -> np.ndarray:
    """Roy Mustang ignition-cloth glove snap + spark flash (total ~0.16s)."""
    n = int(0.16 * SR)
    t = np.arange(n) / SR
    out = np.zeros(n)

    # 1. Brief leather/cloth friction scrape before snap (0.000 - 0.028s)
    f_len = int(0.028 * SR)
    fric = sos_filter(rng.standard_normal(f_len), "bandpass", [2200, 7500], order=2)
    fric *= np.sin(np.linspace(0, math.pi, f_len)) ** 1.4
    out[:f_len] += fric * 0.22

    # 2. Sharp finger snap crack at t = 0.026s
    s0 = int(0.026 * SR)
    ts = np.arange(n - s0) / SR
    f_snap = 2350.0 + variant * 280.0
    # Resonant body pop + crisp skin/cloth crack
    snap_body = np.sin(TAU * (f_snap * np.exp(-ts / 0.004) + 580.0) * ts) * np.exp(-ts / 0.0045)
    snap_click = sos_filter(rng.standard_normal(len(ts)), "bandpass", [1600, 9000], order=3)
    snap_click *= np.exp(-ts / 0.0038)
    snap_low = np.sin(TAU * 340.0 * ts) * np.exp(-ts / 0.007)
    out[s0:] += 0.55 * snap_body + 1.15 * snap_click + 0.35 * snap_low

    # 3. Spark crackle + oxygen ignition flash (0.032 - 0.14s)
    sp0 = int(0.034 * SR)
    tsp = np.arange(n - sp0) / SR
    spark = sos_filter(rng.standard_normal(len(tsp)), "bandpass", [3800, 12500], order=2)
    spark *= (np.exp(-tsp / 0.022) * 0.7 + np.exp(-((tsp - 0.02) / 0.015) ** 2) * 0.5)
    # Rapid air-suck / flash buildup right before detonation
    flash = sos_filter(rng.standard_normal(len(tsp)), "bandpass", [450, 3200], order=2)
    flash *= (tsp / 0.11) ** 1.8 * np.exp(-np.maximum(0, tsp - 0.085) / 0.025)
    out[sp0:] += 0.48 * spark + 0.55 * flash

    return soft_saturate(out, 1.4) / (np.max(np.abs(out)) + 1e-12)


def synth_fire_explosion(
    rng: np.random.Generator,
    clip_roar: np.ndarray,
    clip_sizzle: np.ndarray,
    duration: float = 2.4,
    sub_start_hz: float = 135.0,
    sub_end_hz: float = 28.0,
    sub_decay: float = 0.26,
    roar_decay: float = 0.65,
    pitch_scale: float = 1.0,
    reverb_wet: float = 0.22,
    crackle_amt: float = 0.22,
    snap_lead: bool = False,
    snap_variant: int = 0,
    punch_drive: float = 2.2,
) -> np.ndarray:
    """Multi-layer hybrid fire explosion modeled on the Mustang clip's spectral DNA."""
    n = int(duration * SR)
    t = np.arange(n) / SR

    # Layer 1: Crisp initial detonation crack (0 - 90ms)
    crack_n = rng.standard_normal(n)
    crack = sos_filter(crack_n, "bandpass", [320.0 * pitch_scale, min(6800.0 * pitch_scale, 16000.0)], order=2)
    crack *= np.exp(-t / 0.042) * (1.0 - np.exp(-t / 0.0018))

    # Layer 2: Deep sub-bass shockwave pitch drop + sub rumble
    freq_sub = sub_end_hz + (sub_start_hz - sub_end_hz) * np.exp(-t / (sub_decay * 0.45))
    phase_sub = np.cumsum(TAU * freq_sub / SR)
    sub_sine = (np.sin(phase_sub) + 0.30 * np.sin(2.0 * phase_sub)) * np.exp(-t / sub_decay)
    sub_sine *= (1.0 - np.exp(-t / 0.003))
    sub_rumble = sos_filter(brown_noise(rng, n), "lowpass", 130.0 * pitch_scale, order=3)
    sub_rumble *= turbulent_env(rng, n, rate_hz=8.0, depth=0.45) * np.exp(-t / (roar_decay * 1.15))

    # Layer 3: Organic roaring fireball core (clip-spectrum matched + clip texture blend)
    roar_spec = spectral_shaped_noise(rng, n, clip_roar)
    roar_spec *= turbulent_env(rng, n, rate_hz=11.0 * pitch_scale, depth=0.65)
    # Time-varying fireball expansion: brighter at ignition, darker/deeper as it billows
    bright_part = sos_filter(roar_spec, "bandpass", [700.0 * pitch_scale, min(5500.0 * pitch_scale, 14000.0)], order=2)
    mid_part = sos_filter(roar_spec, "bandpass", [160.0 * pitch_scale, 1600.0 * pitch_scale], order=2)
    deep_part = sos_filter(roar_spec, "lowpass", 320.0 * pitch_scale, order=2)

    env_attack = 1.0 - np.exp(-t / 0.008)
    roar_core = (
        0.70 * bright_part * np.exp(-t / (roar_decay * 0.48))
        + 1.05 * mid_part * np.exp(-t / (roar_decay * 0.92))
        + 0.85 * deep_part * np.exp(-t / (roar_decay * 1.45))
    ) * env_attack

    # Blend subtle pitch-varied clean clip roar segment for authentic anime/cinematic grain
    clip_var = pitch_shift_resample(clip_roar, pitch_scale)
    if len(clip_var) < n:
        clip_var = np.pad(clip_var, (0, n - len(clip_var)))
    else:
        clip_var = clip_var[:n]
    clip_var = clip_var / (np.std(clip_var) + 1e-12)
    clip_layer = clip_var * env_attack * np.exp(-t / (roar_decay * 0.85)) * 0.42

    # Layer 4: High-heat sizzle + organic ember crackle tail
    sizz = spectral_shaped_noise(rng, n, clip_sizzle)
    sizz = sos_filter(sizz, "bandpass", [1800.0, 11000.0], order=2)
    sizz *= turbulent_env(rng, n, rate_hz=14.0, depth=0.5) * np.exp(-t / (roar_decay * 0.72)) * env_attack
    crackles = generate_crackles(rng, n, density_hz=45.0, bright=pitch_scale)
    crackles *= np.exp(-t / (roar_decay * 1.5)) * (1.0 - np.exp(-t / 0.04))

    # Mix & glue with punchy saturation
    blast = (
        1.15 * crack
        + 1.05 * sub_sine
        + 0.65 * sub_rumble
        + 0.95 * roar_core
        + clip_layer
        + 0.25 * sizz
        + crackle_amt * crackles
    )
    blast = soft_saturate(blast, drive=punch_drive)

    if reverb_wet > 0.0:
        blast = add_tunnel_reverb(blast, wet=reverb_wet, decay_sec=min(1.2, duration * 0.45))

    if snap_lead:
        snap = make_glove_snap(rng, variant=snap_variant)
        offset = int(0.088 * SR)  # Blast ignites ~62ms after snap peak!
        total = np.zeros(offset + len(blast))
        total[: len(snap)] += snap * 0.78
        total[offset : offset + len(blast)] += blast
        blast = total

    # Trim silence tail cleanly
    target_len = int((duration + (0.45 if reverb_wet > 0 else 0.05) + (0.09 if snap_lead else 0.0)) * SR)
    blast = blast[: min(len(blast), target_len)]
    return fade_edges(blast, fade_in_ms=2.0, fade_out_ms=140.0)


def synth_fire_whoosh(rng: np.random.Generator, clip_roar: np.ndarray, duration: float = 1.35) -> np.ndarray:
    """Dynamic fireball pass-by / flame throw whoosh."""
    n = int(duration * SR)
    t = np.arange(n) / SR
    # Asymmetric swell envelope peaking around 35% through
    peak_t = 0.34 * duration
    env = np.where(
        t < peak_t,
        (t / peak_t) ** 1.65,
        np.exp(-(t - peak_t) / (0.28 * duration)),
    )

    # Multiple resonant frequency bands fading in sequence to simulate Doppler / sweeping air rush
    base_roar = spectral_shaped_noise(rng, n, clip_roar)
    base_pink = pink_noise(rng, n)
    src = 0.6 * base_roar + 0.4 * base_pink

    b_low = sos_filter(src, "bandpass", [90, 320], order=3)
    b_mid = sos_filter(src, "bandpass", [300, 1100], order=3)
    b_hi = sos_filter(src, "bandpass", [950, 3400], order=3)
    b_air = sos_filter(rng.standard_normal(n), "bandpass", [2200, 8000], order=2)

    # Sweep emphasis: low -> mid -> bright peak -> warm mid/low tail
    w_low = np.exp(-((t - 0.42 * duration) / (0.36 * duration)) ** 2)
    w_mid = np.exp(-((t - 0.35 * duration) / (0.24 * duration)) ** 2)
    w_hi = np.exp(-((t - 0.30 * duration) / (0.16 * duration)) ** 2)
    w_air = np.exp(-((t - 0.28 * duration) / (0.14 * duration)) ** 2)

    turb = turbulent_env(rng, n, rate_hz=13.0, depth=0.6)
    whoosh = (0.9 * b_low * w_low + 1.25 * b_mid * w_mid + 0.95 * b_hi * w_hi + 0.45 * b_air * w_air) * turb * env
    # Subtle flame crackle riding the wave
    crk = generate_crackles(rng, n, density_hz=30.0, bright=1.1) * env * 0.20
    out = soft_saturate(whoosh + crk, drive=1.7)
    out = add_tunnel_reverb(out, wet=0.14, decay_sec=0.5)
    return fade_edges(out[: int((duration + 0.2) * SR)], fade_in_ms=10.0, fade_out_ms=120.0)


def synth_ambient_burn_loop(rng: np.random.Generator, clip_sizzle: np.ndarray, duration: float = 6.0) -> np.ndarray:
    """Seamless warm burning fire & organic crackling embers loop."""
    raw_len = duration + 0.8
    n = int(raw_len * SR)

    # Gentle warm convective flame bed (soft low breathing, not windy)
    rumble = sos_filter(brown_noise(rng, n), "bandpass", [45, 160], order=3)
    rumble *= turbulent_env(rng, n, rate_hz=3.2, depth=0.55) * 0.42

    # Soft organic flame flutter / lapping
    lick = sos_filter(pink_noise(rng, n), "bandpass", [180, 750], order=2)
    lick *= turbulent_env(rng, n, rate_hz=7.5, depth=0.70) * 0.24

    # Subtle gentle heat whisper (much softer, warm rolloff)
    hiss = spectral_shaped_noise(rng, n, clip_sizzle)
    hiss = sos_filter(hiss, "bandpass", [2000, 7500], order=2)
    hiss *= turbulent_env(rng, n, rate_hz=5.5, depth=0.45) * 0.11

    # Prominent, crisp, natural multi-scale burning fire crackles & ember pops
    crk_fine = generate_crackles(rng, n, density_hz=68.0, bright=1.15) * 0.62
    crk_med = generate_crackles(rng, n, density_hz=22.0, bright=0.85) * 0.78
    crk_big = generate_crackles(rng, n, density_hz=7.5, bright=0.55) * 0.92

    mix = soft_saturate(rumble + lick + hiss + crk_fine + crk_med + crk_big, drive=1.10)
    return make_seamless_loop(mix, target_sec=duration, xfade_sec=0.65)


def synth_flame_jet_loop(rng: np.random.Generator, clip_roar: np.ndarray, clip_sizzle: np.ndarray, duration: float = 4.5) -> np.ndarray:
    """Seamless intense continuous pressurized flame jet / flamethrower loop."""
    raw_len = duration + 0.7
    n = int(raw_len * SR)

    # Smooth, deep roaring jet core without harsh upper-mid buzz
    roar = spectral_shaped_noise(rng, n, clip_roar)
    roar_lo = sos_filter(roar, "bandpass", [50, 260], order=3) * turbulent_env(rng, n, rate_hz=9.5, depth=0.48)
    roar_mid = sos_filter(roar, "bandpass", [240, 1250], order=2) * turbulent_env(rng, n, rate_hz=13.0, depth=0.42)
    roar_hi = sos_filter(pink_noise(rng, n), "bandpass", [1200, 4800], order=2)
    roar_hi *= turbulent_env(rng, n, rate_hz=15.0, depth=0.38)

    # Blend looped clip roar grain underneath, softly low-passed for warmth
    clip_bed = make_seamless_loop(clip_roar, target_sec=raw_len, xfade_sec=0.45)
    clip_bed = sos_filter(clip_bed, "lowpass", 2800.0, order=2)
    clip_bed = clip_bed / (np.std(clip_bed) + 1e-12)

    mix = soft_saturate(1.05 * roar_lo + 0.90 * roar_mid + 0.24 * roar_hi + 0.45 * clip_bed, drive=1.15)
    return make_seamless_loop(mix, target_sec=duration, xfade_sec=0.55)


def synth_fire_ignite_flare(rng: np.random.Generator, clip_roar: np.ndarray, duration: float = 1.05) -> np.ndarray:
    """Fast sharp flame ignition flare ('FWOOSH!') for lighting fire / transmutation circle."""
    n = int(duration * SR)
    t = np.arange(n) / SR

    # Sharp initial oxygen pop (0 - 60ms)
    pop_freq = 55.0 + 140.0 * np.exp(-t / 0.035)
    pop = np.sin(np.cumsum(TAU * pop_freq / SR)) * np.exp(-t / 0.075) * (1.0 - np.exp(-t / 0.002))

    # Rising & blooming flame whoosh
    env = (1.0 - np.exp(-t / 0.022)) * np.exp(-t / 0.24)
    src = 0.55 * spectral_shaped_noise(rng, n, clip_roar) + 0.45 * pink_noise(rng, n)
    lo = sos_filter(src, "bandpass", [90, 420], order=2) * np.exp(-t / 0.34)
    mid = sos_filter(src, "bandpass", [380, 1900], order=2) * np.exp(-t / 0.20)
    hi = sos_filter(src, "bandpass", [1800, 6800], order=2) * np.exp(-t / 0.11)
    turb = turbulent_env(rng, n, rate_hz=15.0, depth=0.55)

    crk = generate_crackles(rng, n, density_hz=45.0, bright=1.1) * env * 0.25
    out = soft_saturate(0.75 * pop + (0.85 * lo + 1.15 * mid + 0.65 * hi) * turb * env + crk, drive=1.65)
    out = add_tunnel_reverb(out, wet=0.12, decay_sec=0.4)
    return fade_edges(out[: int((duration + 0.15) * SR)], fade_in_ms=2.0, fade_out_ms=90.0)


def main():
    if len(sys.argv) < 3:
        print("Usage: generate_fire_sfx.py <source_audio.wav> <output_dir>")
        sys.exit(1)

    src_path = Path(sys.argv[1])
    out_dir = Path(sys.argv[2])
    out_dir.mkdir(parents=True, exist_ok=True)

    print(f"Loading source audio: {src_path}")
    src = read_wav_mono_48k(src_path)
    print(f"Loaded {len(src)/SR:.2f}s at {SR} Hz mono\n")

    # Clean, voice-free, music-free regions verified from Mustang_Vs_Envy.mp4:
    # - 27.55s .. 33.80s: massive explosion detonation + roaring flames + deep afterburn rumble
    # - 28.25s .. 30.45s: super clean secondary detonation + intense roaring flame core
    # - 34.50s .. 36.12s: clean intense fire sizzle / searing crackle (before gasp at 36.25s)
    clip_massive = src[int(27.55 * SR) : int(33.80 * SR)].copy()
    clip_blast = src[int(28.25 * SR) : int(30.45 * SR)].copy()
    clip_roar_core = src[int(28.35 * SR) : int(30.35 * SR)].copy()
    clip_sizzle = src[int(34.52 * SR) : int(36.12 * SR)].copy()

    print("=== Group A: Extracted & Mastered from Mustang_Vs_Envy.mp4 ===")

    # 1. Massive full explosion + afterburn tail from clip (with subtle sub-bass polish)
    sub_boost = sos_filter(clip_massive, "lowpass", 110.0, order=2) * 0.35
    massive_master = soft_saturate(clip_massive + sub_boost, drive=1.2)
    massive_master = fade_edges(massive_master, fade_in_ms=12.0, fade_out_ms=350.0)
    write_wav_mono_48k(out_dir / "fire_explosion_massive_clip.wav", massive_master, peak_db=-1.0)

    # 2. Tight punchy fire blast impact extracted from 28.25s-30.45s
    blast_t = np.arange(len(clip_blast)) / SR
    blast_env = np.where(blast_t < 1.0, 1.0, np.exp(-(blast_t - 1.0) / 0.45))
    blast_sub = sos_filter(clip_blast, "lowpass", 120.0, order=2) * 0.45
    blast_master = soft_saturate((clip_blast + blast_sub) * blast_env, drive=1.35)
    blast_master = fade_edges(blast_master, fade_in_ms=6.0, fade_out_ms=260.0)
    write_wav_mono_48k(out_dir / "fire_explosion_blast_clip.wav", blast_master, peak_db=-1.0)

    # 3. Seamless roaring inferno loop extracted from clip
    roar_loop = make_seamless_loop(clip_roar_core, target_sec=3.6, xfade_sec=0.45)
    write_wav_mono_48k(out_dir / "fire_roar_inferno_loop_clip.wav", roar_loop, peak_db=-3.0)

    # 4. Seamless searing/sizzling fire loop extracted from clip
    sizzle_loop = make_seamless_loop(clip_sizzle, target_sec=3.2, xfade_sec=0.35)
    write_wav_mono_48k(out_dir / "fire_sizzle_sear_loop_clip.wav", sizzle_loop, peak_db=-3.5)

    print("\n=== Group B: Recreated & Hybrid-Synthesized Variations ===")
    rng = np.random.default_rng(2026)

    # 5. Signature Mustang Glove Snap + Medium Flame Explosion
    s5 = synth_fire_explosion(
        rng, clip_roar_core, clip_sizzle,
        duration=1.85, sub_start_hz=140.0, sub_end_hz=32.0, sub_decay=0.22,
        roar_decay=0.52, pitch_scale=1.05, reverb_wet=0.20, crackle_amt=0.26,
        snap_lead=True, snap_variant=0, punch_drive=2.1,
    )
    write_wav_mono_48k(out_dir / "fire_snap_explosion_01.wav", s5, peak_db=-1.0)

    # 6. Heavy Mustang Glove Snap + Massive Concussive Flame Blast
    s6 = synth_fire_explosion(
        rng, clip_roar_core, clip_sizzle,
        duration=2.55, sub_start_hz=120.0, sub_end_hz=25.0, sub_decay=0.34,
        roar_decay=0.80, pitch_scale=0.86, reverb_wet=0.26, crackle_amt=0.24,
        snap_lead=True, snap_variant=1, punch_drive=2.4,
    )
    write_wav_mono_48k(out_dir / "fire_snap_explosion_02.wav", s6, peak_db=-1.0)

    # 7. Rapid Quick-Snap Fire Pop (for fast consecutive snaps)
    s7 = synth_fire_explosion(
        rng, clip_roar_core, clip_sizzle,
        duration=1.05, sub_start_hz=165.0, sub_end_hz=42.0, sub_decay=0.14,
        roar_decay=0.28, pitch_scale=1.22, reverb_wet=0.14, crackle_amt=0.30,
        snap_lead=True, snap_variant=2, punch_drive=2.0,
    )
    write_wav_mono_48k(out_dir / "fire_snap_explosion_03.wav", s7, peak_db=-1.0)

    # 8. Heavy Cinematic Fireball Explosion (no snap lead, instant impact!)
    s8 = synth_fire_explosion(
        rng, clip_roar_core, clip_sizzle,
        duration=3.20, sub_start_hz=118.0, sub_end_hz=24.0, sub_decay=0.40,
        roar_decay=0.98, pitch_scale=0.82, reverb_wet=0.28, crackle_amt=0.25,
        snap_lead=False, punch_drive=2.5,
    )
    write_wav_mono_48k(out_dir / "fire_explosion_heavy_01.wav", s8, peak_db=-1.0)

    # 9. Medium Punchy Fire Detonation (instant impact variation)
    s9 = synth_fire_explosion(
        rng, clip_roar_core, clip_sizzle,
        duration=2.05, sub_start_hz=148.0, sub_end_hz=34.0, sub_decay=0.24,
        roar_decay=0.58, pitch_scale=1.08, reverb_wet=0.20, crackle_amt=0.28,
        snap_lead=False, punch_drive=2.2,
    )
    write_wav_mono_48k(out_dir / "fire_explosion_medium_02.wav", s9, peak_db=-1.0)

    # 10. Flame Whoosh / Fireball Throw
    s10 = synth_fire_whoosh(rng, clip_roar_core, duration=1.35)
    write_wav_mono_48k(out_dir / "fire_whoosh_throw_01.wav", s10, peak_db=-1.5)

    # 11. Clean Loopable Burning Fire & Crackling Embers
    s11 = synth_ambient_burn_loop(rng, clip_sizzle, duration=6.0)
    write_wav_mono_48k(out_dir / "fire_ambient_burn_loop.wav", s11, peak_db=-4.0)

    # 12. Continuous Pressurized Flame Jet / Flamethrower Loop
    s12 = synth_flame_jet_loop(rng, clip_roar_core, clip_sizzle, duration=4.5)
    write_wav_mono_48k(out_dir / "fire_jet_roar_loop.wav", s12, peak_db=-3.5)

    # 13. Isolated Mustang Glove Snap + Spark (for 3D hand-attached playback!)
    s13 = fade_edges(make_glove_snap(rng, variant=0), fade_in_ms=1.0, fade_out_ms=25.0)
    write_wav_mono_48k(out_dir / "fire_snap_spark_only.wav", s13, peak_db=-1.5)

    # 14. Quick Sharp Flame Ignition Flare ('FWOOSH!')
    s14 = synth_fire_ignite_flare(rng, clip_roar_core, duration=1.05)
    write_wav_mono_48k(out_dir / "fire_ignite_flare_01.wav", s14, peak_db=-1.0)

    print(f"\nDone! Generated 14 WAV files in {out_dir}")


if __name__ == "__main__":
    main()
