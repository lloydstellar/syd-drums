#!/usr/bin/env python3
"""Draw the figures of the manual as SVG, from real renders of the Syd Drums engine.

Usage: python3 -I scripts/manual/make_figures.py <syd-render> <output folder>

Every figure except the velocity curves renders one channel with syd-render (engine rate,
38,085.9375 Hz, no resampling) and measures the result: level over time for the envelopes and
the echo, the waveform for the clicks, and the averaged spectrum of the noise for the filter
types. The velocity curves are drawn from the formulas in docs/spec/voice.md 3.2.
Plain Python, no extra packages.
"""
import math
import os
import struct
import subprocess
import sys
import tempfile
import wave

RENDER, OUT = sys.argv[1], sys.argv[2]
FS = 38085.9375

INK = "#1a1416"
DIM = "#6e6164"
RULE = "#e4dadb"
GRID = "#efe8e9"
RED = "#b9031a"
GREY = "#9a9092"
FONT = "Barlow Condensed, Arial Narrow, sans-serif"

# A plain channel: tone only, no click, flat EQ, no effects, centred.
TONE_ONLY = {"c1_mix": 40, "c1_click_level": 0, "c1_tone_wave": 0, "c1_tone_punch": 0, "c1_tone_bend": 50}
# Noise only, with the filter fully open.
NOISE_ONLY = {"c1_mix": 0, "c1_click_level": 0, "c1_noise_filter_type": 0, "c1_noise_filter_freq": 50,
              "c1_noise_filter_res": 0, "c1_noise_filter_env": 50}


# The output gains of a new engine rise from 0 to their targets (time constant 27 ms), so every
# render waits this long before its first hit and returns the samples from the hit on.
LEAD = 0.3


def render(settings, vel=127, seconds=2.0):
    """Left channel from the hit on, as floats (1.0 = full scale). One hit at LEAD seconds."""
    with tempfile.TemporaryDirectory() as tmp:
        path = os.path.join(tmp, "out.wav")
        args = [RENDER, "--hits", f"{LEAD}:1:{vel}", "--seconds", str(seconds + LEAD), "--out", path]
        for k, v in settings.items():
            args += ["--set", f"{k}={v}"]
        subprocess.run(args, check=True, stdout=subprocess.DEVNULL)
        w = wave.open(path)
        n, ch, width = w.getnframes(), w.getnchannels(), w.getsampwidth()
        raw = w.readframes(n)
    assert width == 4
    vals = struct.unpack(f"<{n * ch}i", raw)
    start = int(math.ceil(LEAD * FS)) - 2
    return [v / 2147483648.0 for v in vals[0::ch]][start:]


def peaks(x, window):
    """Peak level per window of `window` seconds: list of (time, peak)."""
    n = max(1, int(round(window * FS)))
    return [((i + n / 2) / FS, max(abs(s) for s in x[i:i + n])) for i in range(0, len(x) - n + 1, n)]


def db(a, ref):
    return 20 * math.log10(a / ref) if a > 0 else -200.0


def text(x, y, s, size=13, color=INK, anchor="start", weight=500):
    return (f'<text x="{x:.1f}" y="{y:.1f}" font-family="{FONT}" font-size="{size}" fill="{color}" '
            f'text-anchor="{anchor}" font-weight="{weight}" letter-spacing="0.03em">{s}</text>')


def line(x1, y1, x2, y2, color=RULE, width=1, dash=None):
    d = f' stroke-dasharray="{dash}"' if dash else ""
    return f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" stroke="{color}" stroke-width="{width}"{d}/>'


def path(points, color=RED, width=2, dash=None):
    if not points:
        return ""
    d = "M" + " L".join(f"{x:.1f},{y:.1f}" for x, y in points)
    extra = f' stroke-dasharray="{dash}"' if dash else ""
    return (f'<path d="{d}" fill="none" stroke="{color}" stroke-width="{width}" '
            f'stroke-linejoin="round" stroke-linecap="round"{extra}/>')


def svg(w, h, body):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}">'
            + "".join(body) + "</svg>\n")


def save(name, content):
    with open(os.path.join(OUT, name + ".svg"), "w") as f:
        f.write(content)
    print(name)


def level_panel(x0, y0, w, h, curves, seconds, title, floor=-60.0, ticks=None):
    """Level in dB over linear time. curves: list of (points [(t, peak)], ref, colour, dash, label)."""
    body = [text(x0, y0 - 10, title, 12, DIM, weight=600)]
    for d in range(0, int(floor) - 1, -20):
        y = y0 + h * d / floor
        body.append(line(x0, y, x0 + w, y, GRID))
        body.append(text(x0 + w + 6, y + 4, f"{d} dB", 11, DIM))
    for t in ticks or []:
        x = x0 + w * t / seconds
        body.append(line(x, y0, x, y0 + h, GRID))
        body.append(text(x, y0 + h + 15, f"{t:g} s" if t >= 1 or t == 0 else f"{int(round(t * 1000))} ms", 11, DIM, "middle"))
    body.append(line(x0, y0 + h, x0 + w, y0 + h, DIM))
    for pts, ref, colour, dash, label, lx, ly in curves:
        p = []
        for t, a in pts:
            if t > seconds:
                break
            d = max(floor, db(a, ref))
            p.append((x0 + w * t / seconds, y0 + h * d / floor))
        body.append(path(p, colour, 2, dash))
        if label:
            body.append(text(x0 + lx, y0 + ly, label, 13, colour, weight=600))
    return body


def fig_tone_decay():
    common = dict(TONE_ONLY, c1_tone_pitch=120)
    exp_ = peaks(render(dict(common, c1_tone_decay=25, c1_tone_decay_type=0)), 0.005)
    lin_ = peaks(render(dict(common, c1_tone_decay=25, c1_tone_decay_type=1)), 0.005)
    ref = max(a for _, a in exp_)
    declo = dict(common, c1_tone_decay=32, c1_tone_decay_type=0, c1_tone_dec_lo=11)
    hard = peaks(render(declo, 127), 0.005)
    soft = peaks(render(declo, 40), 0.005)
    ref2 = max(a for _, a in hard)
    body = level_panel(10, 30, 300, 150, [
        (exp_, ref, RED, None, "EXP", 165, 100),
        (lin_, ref, INK, "5 4", "LIN", 104, 26)], 1.5, "DECAY 25, EXP AND LIN", ticks=[0, 0.5, 1, 1.5])
    body += level_panel(390, 30, 300, 150, [
        (hard, ref2, RED, None, "VELOCITY 127", 150, 30),
        (soft, ref2, INK, "5 4", "VELOCITY 40", 40, 70)], 1.5, "DECAY 32, DEC LO 10", ticks=[0, 0.5, 1, 1.5])
    save("tone-decay", svg(740, 205, body))


def fig_noise_modes():
    rows = [
        ("AD", "Attack 15, Decay 20", dict(NOISE_ONLY, c1_noise_atk_mode=0, c1_noise_attack=15, c1_noise_decay=20)),
        ("LFO1", "saw down, Rate 15", dict(NOISE_ONLY, c1_noise_atk_mode=1, c1_noise_attack=15, c1_noise_decay=24)),
        ("LFO2", "saw up, Rate 15", dict(NOISE_ONLY, c1_noise_atk_mode=2, c1_noise_attack=15, c1_noise_decay=24)),
        ("LFO3", "triangle, Rate 15", dict(NOISE_ONLY, c1_noise_atk_mode=3, c1_noise_attack=15, c1_noise_decay=24)),
        ("CLAP 3", "Rate 22, Decay 10", dict(NOISE_ONLY, c1_noise_atk_mode=6, c1_noise_attack=22, c1_noise_decay=10)),
    ]
    seconds, W, x0, pw, rowh = 0.4, 740, 150, 560, 62
    renders = [(a, b, peaks(render(s, seconds=0.5), 0.0007)) for a, b, s in rows]
    top = max(a for _, _, r in renders for _, a in r)
    body = [text(x0, 14, "NOISE LEVEL OVER THE FIRST 400 MS, ONE HIT AT VELOCITY 127", 12, DIM, weight=600)]
    for i, (name, sub, pts) in enumerate(renders):
        y = 30 + i * rowh
        body.append(text(0, y + 24, name, 17, INK, weight=600))
        body.append(text(0, y + 42, sub, 13, DIM))
        body.append(line(x0, y + 50, x0 + pw, y + 50, RULE))
        p = [(x0 + pw * t / seconds, y + 50 - 46 * a / top) for t, a in pts if t <= seconds]
        body.append(path(p, RED, 1.6))
    y = 30 + len(rows) * rowh
    for t in (0, 0.1, 0.2, 0.3, 0.4):
        x = x0 + pw * t / seconds
        body.append(line(x, y - 8, x, y - 4, DIM))
        body.append(text(x, y + 10, f"{int(t * 1000)} ms", 11, DIM, "middle"))
    save("noise-modes", svg(W, y + 18, body))


def spectrum(x, freqs, seg=2048, count=16, start=0.0):
    """Average power at each frequency over `count` Hann-windowed segments (Goertzel)."""
    win = [0.5 - 0.5 * math.cos(2 * math.pi * i / (seg - 1)) for i in range(seg)]
    s0 = int(start * FS)
    power = [0.0] * len(freqs)
    for k in range(count):
        block = [a * b for a, b in zip(x[s0 + k * seg:s0 + (k + 1) * seg], win)]
        for j, f in enumerate(freqs):
            c = 2 * math.cos(2 * math.pi * f / FS)
            q1 = q2 = 0.0
            for v in block:
                q1, q2 = v + c * q1 - q2, q1
            power[j] += q1 * q1 + q2 * q2 - c * q1 * q2
    return [p / count for p in power]


def fig_filter_types():
    names = ["LP12", "LP24", "BP6", "BP12", "HP12", "HP24", "HPHC"]
    freqs = [40 * (17000 / 40) ** (i / 59) for i in range(60)]
    curves = []
    for t in range(7):
        s = dict(NOISE_ONLY, c1_noise_filter_type=t, c1_noise_filter_freq=25, c1_noise_filter_res=10,
                 c1_noise_atk_mode=0, c1_noise_attack=0, c1_noise_decay=50, c1_noise_decay_type=2)
        p = spectrum(render(s, seconds=1.0), freqs)
        # light smoothing over three neighbours: white noise is ragged
        p = [sum(p[max(0, i - 1):i + 2]) / len(p[max(0, i - 1):i + 2]) for i in range(len(p))]
        curves.append(p)
    ref = max(max(c) for c in curves)
    W, cols, pw, ph = 740, 4, 160, 92
    body = [text(0, 12, "NOISE THROUGH EACH FILTER TYPE, FREQ 25 (ABOUT 1.9 KHZ), RES 10", 12, DIM, weight=600),
            text(0, 28, "FREQUENCY IN HZ ACROSS, LEVEL UP (48 DB FROM BOTTOM TO TOP)", 12, DIM, weight=500)]
    lx = lambda f: math.log10(f / 40) / math.log10(17000 / 40)
    for t, p in enumerate(curves):
        cx, cy = (t % cols) * 185, 52 + (t // cols) * 140
        for f in (100, 1000, 10000):
            x = cx + pw * lx(f)
            body.append(line(x, cy, x, cy + ph, GRID))
            body.append(text(x, cy + ph + 14, {100: "100", 1000: "1K", 10000: "10K"}[f], 11, DIM, "middle"))
        body.append(line(cx, cy + ph, cx + pw, cy + ph, DIM))
        pts = []
        for f, v in zip(freqs, p):
            d = max(-48.0, 10 * math.log10(v / ref) if v > 0 else -48.0)
            pts.append((cx + pw * lx(f), cy + ph * (-d) / 48))
        body.append(path(pts, RED, 1.8))
        body.append(text(cx, cy - 4, names[t], 15, INK, weight=600))
    save("filter-types", svg(W, 52 + 140 + ph + 22, body))


def fig_click_types():
    rows = [("N1", "Noise 1", 0), ("P1", "Pulse 1", 9), ("PH1", "Pulse HP 1", 18), ("C1", "Chirp 1", 27)]
    ms = 6.0
    base = {"c1_mix": 0, "c1_click_level": 50, "c1_noise_atk_mode": 0, "c1_noise_attack": 50,
            "c1_noise_filter_freq": 0, "c1_noise_filter_type": 0}
    data = []
    for name, full, t in rows:
        x = render(dict(base, c1_click_type=t), seconds=0.05)
        data.append((name, full, x[:int(ms / 1000 * FS)]))
    top = max(max(abs(v) for v in seg) for _, _, seg in data)
    W, pw, ph = 740, 170, 90
    body = [text(0, 12, "THE FIRST 6 MS OF FOUR CLICK TYPES, LEVEL 50, VELOCITY 127", 12, DIM, weight=600)]
    for i, (name, full, seg) in enumerate(data):
        cx, cy = i * 188, 34
        mid = cy + ph / 2
        body.append(line(cx, mid, cx + pw, mid, RULE))
        pts = [(cx + pw * k / (len(seg) - 1), mid - (ph / 2) * v / top) for k, v in enumerate(seg)]
        body.append(path(pts, RED, 1.6))
        body.append(text(cx, cy + ph + 18, f"{name}", 15, INK, weight=600))
        body.append(text(cx + 36, cy + ph + 18, full, 13, DIM))
    save("click-types", svg(W, 34 + 90 + 26, body))


def fig_echo():
    hit = dict(TONE_ONLY, c1_tone_decay=8, c1_tone_pitch=134, c1_echo_amount=20, echo_sync=0, echo_tempo=90)
    rows = [("FEEDBACK 12", "Amount 20", dict(hit, c1_echo_feedback=12)),
            ("REP 4", "Amount 12", dict(hit, c1_echo_feedback=24, c1_echo_amount=12))]
    seconds, x0, pw, rowh = 3.0, 150, 560, 70
    renders = [(a, b, peaks(render(s, seconds=3.2), 0.004)) for a, b, s in rows]
    top = max(a for _, _, r in renders for _, a in r)
    body = [text(x0, 14, "ONE HIT, ECHO AT 120 BPM (SYNC OFF): A REPEAT EVERY 500 MS", 12, DIM, weight=600)]
    for i, (name, sub, pts) in enumerate(renders):
        y = 30 + i * rowh
        body.append(text(0, y + 26, name, 17, INK, weight=600))
        body.append(text(0, y + 44, sub, 13, DIM))
        body.append(line(x0, y + 56, x0 + pw, y + 56, RULE))
        p = [(x0 + pw * t / seconds, y + 56 - 52 * a / top) for t, a in pts if t <= seconds]
        body.append(path(p, RED, 1.4))
    y = 30 + len(rows) * rowh
    for k in range(7):
        t = k * 0.5
        x = x0 + pw * t / seconds
        body.append(line(x, y - 12, x, y - 8, DIM))
        body.append(text(x, y + 6, f"{t:g} s", 11, DIM, "middle"))
    save("echo", svg(740, y + 14, body))


def fig_velocity():
    curves = [("LIN", None), ("LOG 1", lambda x: math.log(1 + 5 * x) / math.log(6)),
              ("LOG 2", lambda x: math.log(1 + 40 * x) / math.log(41)),
              ("LOG 3", lambda x: math.log(1 + 450 * x) / math.log(451)),
              ("OFFSET 1", lambda x: 0.3 + 0.7 * x), ("OFFSET 2", lambda x: 0.6 + 0.4 * x)]

    def table(g):
        return [min(32767, round(32768 * g(min(i, 31) / 31))) for i in range(33)]

    def apply(t, v):
        i, f = v >> 10, (v & 1023) << 6
        return t[i] + (t[i + 1] - t[i]) * f // 65536

    x0, y0, w, h = 40, 24, 300, 200
    body = [text(x0, 12, "LEVEL THAT REACHES THE SOUND", 12, DIM, weight=600)]
    for k in (0, 32, 64, 96, 127):
        x = x0 + w * k / 127
        body.append(line(x, y0, x, y0 + h, GRID))
        body.append(text(x, y0 + h + 15, str(k), 11, DIM, "middle"))
    for f in (0.25, 0.5, 0.75, 1.0):
        y = y0 + h * (1 - f)
        body.append(line(x0, y, x0 + w, y, GRID))
        body.append(text(x0 - 6, y + 4, f"{int(f * 100)}%", 11, DIM, "end"))
    body.append(line(x0, y0 + h, x0 + w, y0 + h, DIM))
    body.append(text(x0 + w / 2, y0 + h + 32, "MIDI VELOCITY", 12, DIM, "middle", 600))
    styles = [(INK, None), (RED, None), (RED, "6 3"), (RED, "2 3"), (GREY, None), (GREY, "6 3")]
    for (name, g), (colour, dash) in zip(curves, styles):
        pts = []
        for vel in range(1, 128):
            v = vel * 256
            out = v if g is None else apply(table(g), v)
            pts.append((x0 + w * vel / 127, y0 + h * (1 - out / 32768)))
        body.append(path(pts, colour, 2, dash))
    for i, ((name, _), (colour, dash)) in enumerate(zip(curves, styles)):
        ly = y0 + 22 + i * 26
        body.append(path([(400, ly - 4), (440, ly - 4)], colour, 2, dash))
        body.append(text(452, ly, name, 14, INK, weight=600))
    save("velocity", svg(740, y0 + h + 40, body))


if __name__ == "__main__":
    os.makedirs(OUT, exist_ok=True)
    fig_tone_decay()
    fig_noise_modes()
    fig_filter_types()
    fig_click_types()
    fig_echo()
    fig_velocity()
