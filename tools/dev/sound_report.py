#!/usr/bin/env python3
"""Measures impact sounds (WAV files) so two can be compared by numbers: BowlingPlus's pin sounds (PinAudio.h,
rendered by tests/pinaudio/run.py --render, on the branch research-pin-sounds: docs/PIN_SOUNDS.md) against the game's own recorded pin clips (read from the game by
tools/dev/audio_report.py in CI; only these numbers leave the machine, never the sound).

For each file: how long it rings (to -20 / -40 dB), where its energy sits (octave bands) and how fast each band dies
(dB per second), the spectrum's strongest peaks in the first 150 ms with how sharp each is (Q: a high Q is a long,
pure, metallic ring; wood is low), how bright it is over time (spectral centroid), how much of it is tonal (peaks)
against noise (spectral flatness), and how much it flutters (envelope wobble at 8-80 Hz in 1-5 kHz: two close modes
beating sound like a rattle).

  python3 tools/dev/sound_report.py a.wav [b.wav ...]"""
import os, struct, sys
import numpy as np


def load(path):
    """PCM (8/16/24/32-bit) or float WAV -> mono float array, sample rate"""
    b = open(path, 'rb').read()
    if b[:4] != b'RIFF' or b[8:12] != b'WAVE':
        raise ValueError('not a WAV')
    i, fmt, raw = 12, None, None
    while i + 8 <= len(b):
        cid, size = b[i:i + 4], struct.unpack('<I', b[i + 4:i + 8])[0]
        body = b[i + 8:i + 8 + size]
        if cid == b'fmt ':
            fmt = struct.unpack('<HHIIHH', body[:16])
            if fmt[0] == 0xFFFE and len(body) >= 26:   # extensible: the sub-format's first two bytes say PCM (1) or float (3)
                fmt = (struct.unpack('<H', body[24:26])[0],) + fmt[1:]
        elif cid == b'data':
            raw = body
        i += 8 + size + (size & 1)
    tag, ch, fs, _, _, bits = fmt
    sw = bits // 8
    raw = raw[:len(raw) - len(raw) % (sw * ch)]
    if tag == 3:
        x = np.frombuffer(raw, '<f4' if sw == 4 else '<f8').astype(np.float64)
    elif sw == 3:
        a = np.frombuffer(raw, 'u1').reshape(-1, 3).astype(np.int32)
        x = ((a[:, 0] | (a[:, 1] << 8) | (a[:, 2] << 16)) << 8 >> 8).astype(np.float64) / 8388608
    elif sw == 2:
        x = np.frombuffer(raw, '<i2').astype(np.float64) / 32768
    elif sw == 4:
        x = np.frombuffer(raw, '<i4').astype(np.float64) / 2147483648
    elif sw == 1:
        x = (np.frombuffer(raw, 'u1').astype(np.float64) - 128) / 128
    else:
        raise ValueError(f'{sw * 8}-bit WAV')
    x = x.reshape(-1, ch).mean(axis=1)
    return x, fs


def envelope_db(x, fs, win=0.005):
    h = max(1, int(win * fs))
    n = len(x) // h
    e = np.sqrt(np.mean(x[:n * h].reshape(n, h) ** 2, axis=1) + 1e-20)
    return 20 * np.log10(e), h / fs


def report(path, out=sys.stdout):
    x, fs = load(path)
    if not len(x) or np.max(np.abs(x)) == 0:
        out.write(f'{os.path.basename(path)}: silent\n'); return
    i0 = int(np.argmax(np.abs(x) > 0.05 * np.max(np.abs(x))))   # the hit's start
    x = x[max(0, i0 - int(0.002 * fs)):]
    env, dt = envelope_db(x, fs)
    pk = int(np.argmax(env)); top = env[pk]
    def until(db):
        below = np.where(env[pk:] < top - db)[0]
        return (below[0] * dt) if len(below) else float('nan')
    out.write(f'{os.path.basename(path)}: {len(x) / fs:.2f} s at {fs} Hz, peak {20 * np.log10(np.max(np.abs(x))):.1f} dBFS, '
              f'rings to -20 dB in {until(20) * 1000:.0f} ms, to -40 dB in {until(40) * 1000:.0f} ms\n')
    # octave bands: share of energy and decay rate
    spec = np.fft.rfft(x[:int(0.6 * fs)] * np.hanning(min(len(x), int(0.6 * fs))))
    f = np.fft.rfftfreq(min(len(x), int(0.6 * fs)), 1 / fs)
    p = np.abs(spec) ** 2
    bands = [(125, 250), (250, 500), (500, 1000), (1000, 2000), (2000, 4000), (4000, 8000), (8000, 16000)]
    tot = p.sum() + 1e-30
    line = '  energy by octave:'
    for lo, hi in bands:
        line += f' {lo // 1000 if lo >= 1000 else lo}{"k" if lo >= 1000 else ""}-{hi // 1000 if hi >= 1000 else hi}{"k" if hi >= 1000 else ""} {100 * p[(f >= lo) & (f < hi)].sum() / tot:4.1f}%'
    out.write(line + '\n')
    # decay per band: short-time energy in the band, slope from its peak down 30 dB (or to the end)
    hop, nfft = int(0.004 * fs), 1024
    frames = max(1, (len(x) - nfft) // hop)
    S = np.array([np.abs(np.fft.rfft(x[i * hop:i * hop + nfft] * np.hanning(nfft))) ** 2 for i in range(min(frames, int(1.5 * fs / hop)))])
    fb = np.fft.rfftfreq(nfft, 1 / fs)
    line = '  decay dB/s by octave:'
    for lo, hi in bands:
        e = 10 * np.log10(S[:, (fb >= lo) & (fb < hi)].sum(axis=1) + 1e-20)
        k = int(np.argmax(e)); seg = e[k:]
        end = np.where(seg < e[k] - 30)[0]
        seg = seg[:end[0]] if len(end) else seg
        if len(seg) < 3 or e[k] < 10 * np.log10(S.sum(axis=1).max() + 1e-20) - 40:
            line += f' {lo}:-'; continue
        t = np.arange(len(seg)) * hop / fs
        slope = np.polyfit(t, seg, 1)[0]
        line += f' {lo}:{slope:.0f}'
    out.write(line + '\n')
    # peaks in the first 150 ms (zero-padded for resolution): frequency, level, Q (from the -3 dB width)
    seg = x[:int(0.15 * fs)]
    N = 1 << 16
    P = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), N)) ** 2
    F = np.fft.rfftfreq(N, 1 / fs)
    Pdb = 10 * np.log10(P + 1e-30)
    m = (F > 60) & (F < 16000)
    cand = [i for i in range(2, len(P) - 2) if m[i] and P[i] > P[i - 1] and P[i] >= P[i + 1] and Pdb[i] > Pdb[m].max() - 30]
    cand.sort(key=lambda i: -P[i])
    peaks = []
    for i in cand:
        if any(abs(F[i] - F[j]) < max(40, 0.03 * F[i]) for j in peaks):
            continue
        peaks.append(i)
        if len(peaks) == 10:
            break
    line = '  peaks (Hz dB Q):'
    for i in sorted(peaks):
        half = Pdb[i] - 3
        a = i
        while a > 0 and Pdb[a] > half: a -= 1
        b = i
        while b < len(P) - 1 and Pdb[b] > half: b += 1
        bw = max(F[b] - F[a], 1e-9)
        line += f' {F[i]:.0f} {Pdb[i] - Pdb[m].max():.0f} {F[i] / bw:.0f};'
    out.write(line + '\n')
    # brightness over time, tonal vs noise
    def centroid(a, b):
        s = x[int(a * fs):int(b * fs)]
        if len(s) < 64: return float('nan')
        q = np.abs(np.fft.rfft(s * np.hanning(len(s)))) ** 2; ff = np.fft.rfftfreq(len(s), 1 / fs)
        return (q * ff).sum() / (q.sum() + 1e-30)
    def flatness(a, b):
        s = x[int(a * fs):int(b * fs)]
        if len(s) < 256: return float('nan')
        q = np.abs(np.fft.rfft(s * np.hanning(len(s)))) ** 2 + 1e-20
        q = q[(np.fft.rfftfreq(len(s), 1 / fs) > 200) & (np.fft.rfftfreq(len(s), 1 / fs) < 12000)]
        return np.exp(np.mean(np.log(q))) / np.mean(q)
    out.write(f'  centroid Hz: 0-10 ms {centroid(0, 0.01):.0f}, 10-50 ms {centroid(0.01, 0.05):.0f}, 50-150 ms {centroid(0.05, 0.15):.0f}, '
              f'150-400 ms {centroid(0.15, 0.4):.0f} | flatness (1 noise, 0 pure tones): 0-30 ms {flatness(0, 0.03):.2f}, 30-150 ms {flatness(0.03, 0.15):.2f}\n')
    # flutter: the 1-5 kHz band's envelope, its wobble at 8-80 Hz relative to its mean, over the first 300 ms
    X = np.fft.rfft(x[:int(0.4 * fs)])
    ff = np.fft.rfftfreq(len(x[:int(0.4 * fs)]), 1 / fs)
    X[(ff < 1000) | (ff > 5000)] = 0
    y = np.fft.irfft(X, len(x[:int(0.4 * fs)]))
    a = np.abs(y)
    h = int(0.002 * fs); n = len(a) // h
    ea = a[:n * h].reshape(n, h).mean(axis=1)
    ea = ea[:int(0.3 / 0.002)]
    if len(ea) > 20 and ea.max() > 0:
        le = np.log(ea + ea.max() * 1e-3)
        t = np.arange(len(le)); le = le - np.polyval(np.polyfit(t, le, 2), t)   # the decay taken out
        W = np.abs(np.fft.rfft(le * np.hanning(len(le)))); fw = np.fft.rfftfreq(len(le), 0.002)
        band = (fw >= 8) & (fw <= 80)
        out.write(f'  flutter (1-5 kHz envelope wobble 8-80 Hz): {W[band].max() / (np.abs(le).sum() / len(le) * len(le) / 4 + 1e-9):.2f} at {fw[band][np.argmax(W[band])]:.0f} Hz\n')


if __name__ == '__main__':
    for p in sys.argv[1:]:
        report(p)
