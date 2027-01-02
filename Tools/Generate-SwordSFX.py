#!/usr/bin/env python3
"""Deterministic, original procedural sword test SFX. Python stdlib only."""
from __future__ import annotations

import argparse
import hashlib
import io
import math
from pathlib import Path
import random
import struct
import wave

RATE = 48_000
ROOT = Path(__file__).resolve().parents[1]
TAU = math.tau


def smooth(x: float) -> float:
    x = max(0.0, min(1.0, x))
    return x * x * (3.0 - 2.0 * x)


class Lowpass:
    """Stable one-pole filter, with a controllable cutoff."""
    def __init__(self) -> None:
        self.y = 0.0

    def step(self, x: float, cutoff: float) -> float:
        a = math.exp(-TAU * cutoff / RATE)
        self.y = a * self.y + (1.0 - a) * x
        return self.y


def white(rng: random.Random) -> float:
    return rng.uniform(-1.0, 1.0)


def life(t: float, attack: float, decay: float) -> float:
    return smooth(t / attack) * math.exp(-t / decay)


def gate(t: float, duration: float, attack: float, release: float) -> float:
    return smooth(t / attack) * smooth((duration - t) / release)


def whoosh(duration: float, seed: int, speed: float) -> list[float]:
    rng = random.Random(seed)
    low, mid, high, narrow, hiss = (Lowpass() for _ in range(5))
    result = []
    # One accelerating broad-band gust, a distinct bright pass-by and short tail.
    for i in range(round(duration * RATE)):
        t = i / RATE
        u = t / duration
        n = white(rng)
        bell = smooth(u / .42) * smooth((1.0 - u) / .56)
        edge = smooth((u - .18) / .26) * smooth((.82 - u) / .30)
        sweep = (0.55 + 1.65 * edge) * speed
        a = low.step(n, 190)
        b = mid.step(n, 1150 * sweep)
        c = high.step(n, 4200 * sweep)
        d = narrow.step(n, 580 * sweep)
        h = hiss.step(white(rng), 9800)
        body = (b - a) * .86 + (c - d) * .40
        air = (h - c * .35) * edge * .24
        result.append(gate(t, duration, .007, .028) * (body * bell + air))
    return result


def impact(kind: str, duration: float, seed: int, hard: float) -> list[float]:
    rng = random.Random(seed)
    low, body, crack, air = (Lowpass() for _ in range(4))
    if kind == "metal":
        # Inharmonic struck-metal modes, not musical pitches or a motif.
        frequencies = (890, 1437, 2375, 3641, 5119, 7163)
        amps = (.17, .23, .16, .12, .075, .04)
        decays = (.105, .135, .078, .058, .042, .028)
    elif kind == "wood":
        frequencies = (129, 217, 381, 727, 1237)
        amps = (.31, .20, .10, .07, .025)
        decays = (.038, .030, .027, .018, .010)
    elif kind == "body":
        # Training-pad-like blunt thud/slap, non-graphic.
        frequencies = (82, 137, 279, 461)
        amps = (.34, .22, .09, .05)
        decays = (.042, .033, .024, .016)
    else:
        raise ValueError(kind)
    freq = [f * rng.uniform(.95, 1.05) * hard for f in frequencies]
    phase = [rng.uniform(0, TAU) for _ in frequencies]
    result = []
    for i in range(round(duration * RATE)):
        t = i / RATE
        n = white(rng)
        a = low.step(n, 145)
        b = body.step(n, 850 * hard)
        c = crack.step(n, (6600 if kind == "metal" else 3400) * hard)
        h = air.step(white(rng), 9500)
        modes = sum(g * math.exp(-t / d) * math.sin(TAU * f * t + ph)
                    for f, g, d, ph in zip(freq, amps, decays, phase))
        modes *= smooth(t / .0018)
        if kind == "metal":
            noise = 1.00 * (c - b) * life(t, .0009, .017) + .22 * h * life(t, .0005, .005)
            noise += .19 * a * life(t, .0015, .048)
        elif kind == "wood":
            noise = .65 * (c - b) * life(t, .001, .019) + 1.1 * (b - a) * life(t, .0018, .042)
        else:
            noise = .30 * (c - b) * life(t, .0015, .021) + 1.6 * (b - a) * life(t, .0015, .045)
            noise += .5 * a * life(t, .003, .060)
        result.append(gate(t, duration, .001, .027) * (noise + modes))
    return result


def magic_charge(duration: float, seed: int, intensity: float) -> list[float]:
    rng = random.Random(seed)
    low, mid, upper, high, rustle = (Lowpass() for _ in range(5))
    result = []
    # Rising filtered wind/noise with irregular flutter. No melody, pitched
    # intervals, recorded source, or recognizable musical passage.
    for i in range(round(duration * RATE)):
        t = i / RATE
        u = t / duration
        n = white(rng)
        cutoff = 350 + 2900 * (u ** 1.55) * intensity
        a = low.step(n, 100 + 90 * u)
        b = mid.step(n, cutoff)
        c = upper.step(n, cutoff * .39)
        h = high.step(white(rng), 9000)
        r = rustle.step(white(rng), 22)
        flutter = .72 + .28 * math.sin(TAU * (7 * t + 10 * t * t)) + .35 * r
        rising = .12 + .88 * smooth(u)
        signal = (.78 * (b - a) + .43 * (b - c) * flutter + .20 * h * rising)
        result.append(gate(t, duration, .04, .075) * rising * signal)
    return result


def magic_release(duration: float, seed: int, intensity: float) -> list[float]:
    rng = random.Random(seed)
    low, mid, upper, high = (Lowpass() for _ in range(4))
    result = []
    for i in range(round(duration * RATE)):
        t = i / RATE
        n = white(rng)
        sweep = 800 + 5700 * math.exp(-t / .090) * intensity
        a = low.step(n, 170)
        b = mid.step(n, 1300)
        c = upper.step(n, sweep)
        h = high.step(white(rng), 10500)
        boom = math.sin(TAU * (72 * t + 32 * (1 - math.exp(-t / .055)) * .055)) * math.exp(-t / .058)
        spark = (h - b * .3) * life(t, .001, .016)
        air = (c - a) * life(t, .012, .10)
        result.append(gate(t, duration, .002, .05) * (.33 * boom + .45 * spark + .93 * air))
    return result


def encode(samples: list[float], peak_db: float) -> tuple[bytes, float, float]:
    """Return mono PCM16 WAV, normalized to controlled headroom."""
    # Remove residual bias, protect endpoints and normalize after fade.
    mean = sum(samples) / len(samples)
    taper = round(RATE * .004)
    data = [(x - mean) * smooth(i / taper) * smooth((len(samples) - 1 - i) / taper)
            for i, x in enumerate(samples)]
    peak = max(abs(x) for x in data)
    if not math.isfinite(peak) or peak < 1e-8:
        raise ValueError("silent/nonfinite synth")
    gain = (10.0 ** (peak_db / 20.0)) / peak
    pcm = [round(max(-1., min(1., x * gain)) * 32767) for x in data]
    buffer = io.BytesIO()
    with wave.open(buffer, "wb") as out:
        out.setnchannels(1)
        out.setsampwidth(2)
        out.setframerate(RATE)
        out.writeframes(struct.pack(f"<{len(pcm)}h", *pcm))
    return buffer.getvalue(), max(abs(x) for x in pcm) / 32767, math.sqrt(sum(x * x for x in pcm) / len(pcm)) / 32767


def perfect_parry() -> list[float]:
    # A crisp, original notification impact: one bright inharmonic metallic
    # transient and resonant decay, not a melody or a copy of another game.
    duration = .40
    rng = random.Random(92117)
    lp = Lowpass()
    result = []
    for i in range(round(duration * RATE)):
        t = i / RATE
        tick = (white(rng) - lp.step(white(rng), 850)) * life(t, .001, .010)
        ring = sum(a * math.sin(TAU * f * t + ph) * life(t,.002,decay)
                   for f,a,ph,decay in ((932,.42,.2,.115),(1581,.30,1.1,.09),
                   (2483,.20,.7,.072),(3819,.13,1.7,.042),(5993,.07,.3,.028)))
        result.append(gate(t,duration,.002,.045)*(.24*tick+ring))
    return result


def recipes():
    for i, (duration, speed) in enumerate(((.31, .96), (.36, 1.12), (.42, .83)), 1):
        yield f"LS_SwordWhoosh_{i:02d}.wav", whoosh(duration, 16300 + i, speed), -6.
    for kind, prefix, durations, db in (
        ("metal", "LS_ImpactMetal", (.37, .42, .33), -4.),
        ("wood", "LS_ImpactWood", (.22, .25, .20), -4.),
        ("body", "LS_ImpactBody", (.24, .20, .27), -5.),
    ):
        for i, (duration, hard) in enumerate(zip(durations, (1., .91, 1.09)), 1):
            yield f"{prefix}_{i:02d}.wav", impact(kind, duration, 17000 + sum(map(ord, kind)) * 10 + i, hard), db
    for i, (duration, intensity) in enumerate(((1.18, 1.), (1.24, .88)), 1):
        yield f"LS_MagicCharge_{i:02d}.wav", magic_charge(duration, 18920 + i, intensity), -8.
    for i, (duration, intensity) in enumerate(((.43, 1.), (.51, .89)), 1):
        yield f"LS_MagicRelease_{i:02d}.wav", magic_release(duration, 19010 + i, intensity), -5.
    yield "LS_PerfectParry_01.wav", perfect_parry(), -5.


def verify_wav(data: bytes) -> tuple[float, float, float]:
    with wave.open(io.BytesIO(data), "rb") as src:
        if (src.getnchannels(), src.getsampwidth(), src.getframerate(), src.getcomptype()) != (1, 2, RATE, "NONE"):
            raise ValueError("wrong WAV format")
        count = src.getnframes()
        values = struct.unpack(f"<{count}h", src.readframes(count))
    peak = max(abs(x) for x in values) / 32767
    rms = math.sqrt(sum(x * x for x in values) / count) / 32767
    if not (.15 <= peak <= .72 and .004 <= rms < peak and values[0] == 0 and values[-1] == 0):
        raise ValueError(f"bad audio metrics: {peak=}, {rms=}")
    return count / RATE, peak, rms


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, default=ROOT / "Saved" / "LarpsoulsSFX")
    parser.add_argument("--overwrite", action="store_true", help="replace differing files at the exact output names")
    parser.add_argument("--check", action="store_true", help="generate twice in memory and assert byte-identical output")
    args = parser.parse_args()
    generated = {}
    hashes = set()
    for name, samples, db in recipes():
        data, peak, rms = encode(samples, db)
        duration, actual_peak, actual_rms = verify_wav(data)
        if abs(peak - actual_peak) > 1e-8 or abs(rms - actual_rms) > 1e-8:
            raise ValueError("PCM encoding verification failed")
        sig = hashlib.sha256(data).hexdigest()
        if sig in hashes:
            raise ValueError("duplicate sample bytes")
        hashes.add(sig)
        generated[name] = data
        print(f"{name:27s} {duration:5.3f}s peak={peak:.3f} rms={rms:.3f} sha256={sig[:16]}")
    if args.check:
        repeated = {name: encode(samples, db)[0] for name, samples, db in recipes()}
        if repeated != generated:
            raise ValueError("non-deterministic generation")
    # Refuse any unrelated content overwrite before writing a single file.
    for name, data in generated.items():
        path = args.out / name
        if path.exists() and path.read_bytes() != data and not args.overwrite:
            raise FileExistsError(f"{path} differs; use a new --out directory or explicit --overwrite")
    args.out.mkdir(parents=True, exist_ok=True)
    for name, data in generated.items():
        path = args.out / name
        if not path.exists() or path.read_bytes() != data:
            path.write_bytes(data)
        if path.read_bytes() != data:
            raise ValueError(f"file verification failed: {path}")
    print(f"Verified {len(generated)} original WAV files ({sum(map(len, generated.values())):,} bytes) in {args.out}")


if __name__ == "__main__":
    main()
