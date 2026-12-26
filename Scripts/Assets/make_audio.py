"""Synthesise every DEADLINE sound. No recordings or third-party samples are used.

Loops are built in the frequency domain, which makes them periodic, so they repeat
without a click. One-shots are mono for spatialisation; ambience beds are stereo.
"""
import pathlib
import sys

import numpy as np
from scipy import signal
from scipy.io import wavfile

SR = 48000
OUT = pathlib.Path(__file__).resolve().parents[2] / "RawAssets/Audio"
rng = np.random.default_rng(20261226)


def save(name, x, peak_db=-3.0):
    x = np.asarray(x, dtype=float)
    x = x - x.mean(axis=0)
    x = x / max(np.abs(x).max(), 1e-9) * 10 ** (peak_db / 20)
    wavfile.write(OUT / f"S_{name}.wav", SR, (x * 32767).astype(np.int16))


def t(sec):
    return np.arange(int(sec * SR)) / SR


def loop_noise(sec, shape):
    """Periodic noise whose magnitude spectrum is shape(frequency)."""
    n = int(sec * SR)
    f = np.fft.rfftfreq(n, 1 / SR)
    spec = shape(np.maximum(f, 1)) * np.exp(2j * np.pi * rng.random(f.size))
    spec[0] = 0
    x = np.fft.irfft(spec, n)
    return x / x.std()


def loop_lfo(sec, max_hz, lo, hi):
    """Periodic slow control curve between lo and hi."""
    n = int(sec * SR)
    k = np.arange(1, max(2, int(max_hz * sec)))
    tt = np.arange(0, n, 64) / n
    y = sum(np.sin(2 * np.pi * (i * tt + rng.random())) / np.sqrt(i) for i in k)
    y = (y - y.min()) / (y.max() - y.min())
    return np.interp(np.arange(n), np.arange(0, n, 64), y, period=n) * (hi - lo) + lo


def band(lo, hi, slope=0.0):
    return lambda f: (f ** slope) / (1 + (lo / f) ** 4) / (1 + (f / hi) ** 4)


def noise(sec):
    return rng.standard_normal(int(sec * SR))


def filt(x, lo=None, hi=None, order=2):
    if lo and hi:
        sos = signal.butter(order, [lo, hi], "bandpass", fs=SR, output="sos")
    elif lo:
        sos = signal.butter(order, lo, "highpass", fs=SR, output="sos")
    else:
        sos = signal.butter(order, hi, "lowpass", fs=SR, output="sos")
    return signal.sosfilt(sos, x)


def env(sec, attack, decay):
    x = t(sec)
    e = np.minimum(x / max(attack, 1e-5), 1) * np.exp(-np.maximum(x - attack, 0) / decay)
    return e * np.minimum((sec - x) / min(0.02, sec / 4), 1)


def stereo(fn):
    return np.stack([fn(), fn()], axis=1)


def ambience():
    gust = loop_lfo(16, 0.6, 0.35, 1)
    save("WindLow", stereo(lambda: loop_noise(16, band(60, 380, -0.6)) * gust), -6)
    whistle = loop_lfo(16, 0.9, 0, 1) ** 2
    save("WindHigh", stereo(lambda: loop_noise(16, band(500, 2600, -0.5)) * (0.25 + whistle)
                            + 0.8 * whistle * loop_noise(16, band(760, 860))), -8)
    flutter = loop_lfo(12, 9, 0.15, 1) ** 2
    save("Leaves", stereo(lambda: loop_noise(12, band(2200, 9000)) * flutter), -10)

    def rain(sec, drops, bed, lo):
        n = int(sec * SR)
        x = bed * loop_noise(sec, band(lo, 11000, -0.25))
        for _ in range(drops):
            m = int(rng.uniform(0.002, 0.012) * SR)
            f0 = rng.uniform(1500, 6500)
            d = np.sin(2 * np.pi * f0 * np.arange(m) / SR) * np.exp(-np.arange(m) / (m / 5)) * rng.uniform(0.5, 3)
            x[(rng.integers(n) + np.arange(m)) % n] += d
        return x
    save("RainLight", stereo(lambda: rain(10, 1400, 0.35, 900)), -10)
    save("RainHeavy", stereo(lambda: rain(10, 5000, 1.0, 260)), -6)

    # Cicada-like pulses: two carriers with periodic trains.
    n = int(8 * SR)
    x = np.arange(n) / SR
    chirp = np.sin(2 * np.pi * 4300 * x) * (0.5 + 0.5 * signal.square(2 * np.pi * 17 * x, 0.35)) * loop_lfo(8, 0.8, 0, 1)
    chirp2 = np.sin(2 * np.pi * 5125 * x) * (0.5 + 0.5 * np.sin(2 * np.pi * 31 * x)) * loop_lfo(8, 0.5, 0, 0.6)
    save("Insects", signal.sosfiltfilt(signal.butter(2, [3500, 7000], "bandpass", fs=SR, output="sos"),
                                       np.tile(chirp + chirp2, 3))[n:2 * n], -16)

    s = loop_noise(10, band(250, 3200, -0.4)) * 0.4
    m = s.size
    for _ in range(900):  # bubbles rise in pitch as they shrink
        k = int(rng.uniform(0.015, 0.06) * SR)
        f = rng.uniform(350, 1500) * (1 + 0.5 * np.arange(k) / k)
        b = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.hanning(k) * rng.uniform(0.2, 1.2)
        s[(rng.integers(m) + np.arange(k)) % m] += b
    save("Stream", s, -9)

    for i in (1, 2):
        sec = 7.0
        rumble = filt(noise(sec), hi=130) * env(sec, 0.12, 2.0) * (1 + 0.8 * np.interp(t(sec), np.linspace(0, sec, 24), rng.random(24)))
        crack = filt(noise(sec), 180, 1800) * env(sec, 0.02, 0.35) * (0.25 if i == 1 else 0.08)
        save(f"Thunder_{i}", rumble / rumble.std() + crack / crack.std() * 0.4, -3)

    calls = [[(3100, 3900, .09), (3900, 3300, .12), (3300, 3300, .16)],
             [(2300, 2500, .22), (1900, 1850, .34)],
             [(4300, 5100, .05)] * 6,
             [(2700, 3500, .07), (3500, 2600, .09), (2700, 3600, .07), (3600, 2400, .14)]]
    for i, call in enumerate(calls, 1):
        parts = []
        for a, b, d in call:
            f = np.geomspace(a, b, int(d * SR)) * (1 + 0.012 * np.sin(2 * np.pi * 38 * t(d)[:int(d * SR)]))
            ph = 2 * np.pi * np.cumsum(f) / SR
            parts += [(np.sin(ph) + 0.12 * np.sin(2 * ph)) * np.hanning(f.size), np.zeros(int(rng.uniform(.03, .07) * SR))]
        dry = np.concatenate(parts + [np.zeros(int(.9 * SR))])
        ir = noise(.8) * np.exp(-t(.8) / .18)
        wet = signal.fftconvolve(dry, filt(ir, 900, 6000))[:dry.size]
        save(f"Bird_{i}", dry + 0.16 * wet / np.abs(wet).max(), -9)


def foley():
    for i in range(1, 5):
        sec = .34
        body = filt(noise(sec), hi=170) * env(sec, .006, .035) * 5
        swish = filt(noise(sec), 1600, 7500) * env(sec, .03, .06) * (.7 + .6 * np.interp(t(sec), np.linspace(0, sec, 30), rng.random(30)))
        save(f"Step_Grass_{i}", body + swish, -9)
        grit = np.zeros(int(sec * SR))
        for _ in range(26):
            k = int(rng.uniform(.002, .007) * SR)
            p = int(min(abs(rng.normal(.03, .045)), .3) * SR)
            grit[p:p + k] += (noise(.01)[:k] * np.exp(-np.arange(k) / (k / 4)) * rng.uniform(.3, 1))[:grit.size - p]
        save(f"Step_Rock_{i}", body * .8 + filt(grit, 700, 6500) * 2.2, -8)
    for i in (1, 2):
        sec = .4
        save(f"Cloth_{i}", filt(noise(sec), 700, 4200) * np.hanning(int(sec * SR)) * (0.4 + np.interp(t(sec), np.linspace(0, sec, 14), rng.random(14))), -14)


def rifle():
    """A bolt-action rifle outdoors, modelled from its parts: pressure pulse, muzzle blast, ground slap and echoes."""
    for i in range(1, 4):
        sec = 1.6
        x = t(sec)
        d = rng.uniform(.95, 1.05)
        # Friedlander-style pressure pulse: an instant rise, then a longer suction phase.
        tau = .0011 * d
        pulse = np.where(x < .02, (1 - x / tau) * np.exp(-x / tau), 0) * 5
        blast = filt(noise(sec), 90, 9000) * env(sec, .0002, .016) * 1.5
        body = filt(noise(sec), 60, 900) * env(sec, .001, .075) * 3
        thump = np.sin(2 * np.pi * np.cumsum(48 * d + 70 * np.exp(-x / .02)) / SR) * env(sec, .002, .11) * 1.4
        slap = np.zeros_like(x)  # reflections off the deck, bench and shelter
        for gap, g in ((.0047, .5), (.0112, .35), (.041, .3), (.066, .18)):
            p = int(gap * d * SR)
            slap[p:] += (blast * g)[:slap.size - p]
        air = filt(noise(sec), 200, 2400) * env(sec, .01, .28) * .22
        save(f"Launch_{i}", np.tanh(1.9 * (pulse + blast + body + thump + filt(slap, hi=4200) + air)), -1)
    sec = 7.0  # the report returning from the valley walls, each echo later, longer and duller
    x = np.zeros(int(sec * SR))
    for k, d in enumerate((.38, .71, .93, 1.36, 1.92, 2.45, 3.2)):
        hit = filt(noise(3), 45, 1700 / (1 + .6 * k)) * env(3, .02 + .035 * k, .28 + .11 * k) * .7 ** k
        p = int(d * SR)
        x[p:p + hit.size] += hit[:x.size - p]
    roll = filt(noise(sec), 40, 320) * env(sec, .25, 1.5) * .55
    save("LaunchTail", (x + roll) * np.minimum((sec - t(sec)) / 1.0, 1), -7)

    # Bolt cycle, timed to the animation in DeadlineInstrument.cpp: lift .15-.35 s, draw -.60, close -.85, turn down -1.10.
    for i in (1, 2):
        sec = 1.35
        x = np.zeros(int(sec * SR))
        for at, modes, decay, level in ((.17, (2100, 3650, 5900), .012, .5), (.33, (1500, 2900, 4700), .016, .7), (.58, (900, 2250, 3900), .03, 1),
                                        (.83, (1150, 2600, 4300), .024, .95), (1.06, (1750, 3300, 5200), .014, .8)):
            m = int(.18 * SR)
            y = np.arange(m) / SR
            hit = sum(np.sin(2 * np.pi * f * rng.uniform(.97, 1.03) * y) * np.exp(-y / (decay * 900 / f + .004)) for f in modes)
            hit += filt(noise(.18), 1200, 9000) * np.exp(-y / .005) * 2
            p = int((at + rng.uniform(-.008, .008)) * SR)
            x[p:p + m] += (hit * level)[:x.size - p]
        for a, b in ((.36, .57), (.61, .81)):  # steel sliding in the receiver
            n = int((b - a) * SR)
            x[int(a * SR):int(a * SR) + n] += filt(noise(b - a), 1400, 6500)[:n] * np.hanning(n) * .4
        save(f"Bolt_{i}", x, -9)
    for name, up in (("OpticIn", True), ("OpticOut", False)):
        sec = .28
        f = np.geomspace(260, 540, int(sec * SR))[::1 if up else -1]
        tone = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.hanning(int(sec * SR)) * .35
        click = filt(noise(sec), 2000, 7000) * env(sec, .001, .008)
        save(name, tone + filt(noise(sec), 500, 3000) * np.hanning(int(sec * SR)) * .2 + click * .7, -12)
    save("ZoomTick", filt(noise(.06), 1800, 6000) * env(.06, .0005, .006) + .4 * np.sin(2 * np.pi * 1900 * t(.06)) * env(.06, .0005, .008), -14)


def impacts():
    ratios = np.array([1, 1.59, 2.14, 2.30, 2.65, 2.92, 3.16, 3.60, 4.06, 5.13, 6.4])  # free circular plate modes, roughly
    for size, base, decay in (("Small", 1180, .55), ("Large", 430, 1.5)):
        for i in range(1, 4):
            sec = decay * 2.6
            x = t(sec)
            f0 = base * rng.uniform(.97, 1.03)
            ring = np.zeros_like(x)
            for r in ratios:
                tau = decay / (1 + .55 * (r - 1))
                split = f0 * r * rng.uniform(.0008, .0025)
                ring += rng.uniform(.4, 1) / r ** .6 * np.exp(-x / tau) * (np.sin(2 * np.pi * f0 * r * x) + .7 * np.sin(2 * np.pi * (f0 * r + split) * x))
            strike = filt(noise(sec), 1200, 9000) * env(sec, .0004, .006) * 2.5
            save(f"Steel_{size}_{i}", np.tanh(.6 * (ring + strike)) * np.minimum((sec - x) / .05, 1), -2)
    for i in range(1, 4):
        sec = .8
        thud = np.sin(2 * np.pi * np.cumsum(62 + 90 * np.exp(-t(sec) / .02)) / SR) * env(sec, .002, .06)
        spray = filt(noise(sec), 500, 4800) * env(sec, .01, .12) * .55
        save(f"Dirt_{i}", thud + spray, -5)


def interface():
    def tone(fs, sec, dec, gap=0.0):
        x = np.zeros(int((sec + gap * len(fs)) * SR))
        for k, f in enumerate(fs):
            y = (np.sin(2 * np.pi * f * t(sec)) + .2 * np.sin(2 * np.pi * 2 * f * t(sec))) * env(sec, .004, dec)
            p = int(k * gap * SR)
            x[p:p + y.size] += y[:x.size - p]
        return x
    save("UI_Hover", tone([1320], .07, .018), -20)
    save("UI_Click", tone([880], .10, .025), -14)
    save("UI_Confirm", tone([659.3, 987.8], .32, .09, .07), -12)
    save("UI_Back", tone([659.3, 440], .26, .06, .06), -14)
    save("RingChime", tone([1174.7, 1760, 2349.3], .9, .28, .055), -10)


def music():
    """Slow four-chord pad, 32 s, wrapped so the tail meets the start."""
    sec, n = 32, 32 * SR
    chords = [(110, 164.8, 220, 261.6, 392), (87.3, 174.6, 220, 261.6, 329.6), (130.8, 196, 246.9, 329.6, 392), (98, 146.8, 246.9, 293.7, 440)]
    out = np.zeros((n, 2))
    k = 11 * SR
    x = np.arange(k) / SR
    e = np.minimum(x / 3.2, 1) * np.minimum((11 - x) / 3.6, 1)
    e = e * e * (3 - 2 * e)
    for c, chord in enumerate(chords):
        for f in chord:
            for ch in (0, 1):
                v = sum(np.sin(2 * np.pi * f * h * (1 + rng.uniform(-.0016, .0016)) * x + rng.random() * 6) / h ** 2 for h in (1, 1, 2, 3))
                idx = (c * 8 * SR + np.arange(k)) % n
                out[idx, ch] += v * e * (220 / f) ** .35
    for b, f in enumerate((659.3, 784, 987.8, 880, 659.3, 587.3, 784, 493.9)):
        y = np.sin(2 * np.pi * f * t(5)) * env(5, .01, 1.3)
        idx = (int((b * 4 + 1) * SR) + np.arange(y.size)) % n
        pan = rng.uniform(.3, .7)
        out[idx, 0] += y * pan * .9
        out[idx, 1] += y * (1 - pan) * .9
    ir = np.stack([filt(noise(3) * np.exp(-t(3) / .8), 200, 4000) for _ in (0, 1)], 1)
    ir = np.concatenate([ir, np.zeros((n - ir.shape[0], 2))])
    wet = np.fft.irfft(np.fft.rfft(out, axis=0) * np.fft.rfft(ir, axis=0), n, axis=0)
    save("MusicMenu", out + wet / np.abs(wet).max() * np.abs(out).max() * .35, -9)


if __name__ == "__main__":
    OUT.mkdir(parents=True, exist_ok=True)
    for part in (ambience, foley, rifle, impacts, interface, music):
        part()
    files = sorted(OUT.glob("S_*.wav"))
    bad = []
    for p in files:
        _, d = wavfile.read(p)
        d = d.astype(float) / 32767
        loop = any(s in p.stem for s in ("Wind", "Leaves", "Rain", "Insects", "Stream", "Music"))
        seam = np.abs(d[0] - d[-1]).max() if loop else np.abs(d[-1]).max()
        if seam > (0.25 if loop else 0.01) or not np.isfinite(d).all() or d.std() < 1e-4:
            bad.append((p.name, seam))
    print(len(files), "sounds,", sum(p.stat().st_size for p in files) // 1024, "KB; problems:", bad)
    sys.exit(bool(bad))
