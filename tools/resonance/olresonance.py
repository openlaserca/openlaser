#!/usr/bin/env python3
"""
olresonance.py - OpenLaser resonance measurement helper

Part of OpenLaser. GPLv3-or-later (see LICENSE).

Measures the X/Y resonances of a laser machine with a FYSETC Portable Input
Shaper (running the OpenLaser streamer firmware, tools/pis_firmware) and
prints settings to paste into LightBurn's console. It never talks to the
laser controller: LightBurn stays connected and runs the sweep files.

Usage (Python 3 + pyserial; numpy optional, makes the analysis faster):

  python olresonance.py run                guided: sweep files, record X and Y, analyse
  python olresonance.py sweep  --axis X    write the sweep G-code only
  python olresonance.py record --out x.csv record until Enter (or --seconds)
  python olresonance.py analyze x.csv --axis X

Method (after Klipper's resonance tester / shaper_calibrate, re-implemented):
the head is shaken back and forth with a frequency rising slowly from fmin to
fmax; the accelerometer records the response; a Welch power spectral density
(PSD) of the whole recording shows the resonance peaks; input shapers
(ZV, MZV, EI) are evaluated against the PSD to find the best type and
frequency; a suggested maximum acceleration is derived.

Safety: the sweep files contain no laser commands except M5/S0 at the start,
so the laser stays off. Run them with the laser PSU's power at zero anyway.
"""

import argparse
import cmath
import contextlib
import io
import math
import os
import struct
import sys
import time

SAMPLE_RATE = 3200.0          # ADXL345 output data rate set by the streamer
G_PER_LSB = 1.0 / 256.0       # full resolution: 3.9 mg/LSB
MM_S2_PER_G = 9806.65
DAMPING = 0.1                 # typical damping ratio used for shaper evaluation
TEST_DAMPINGS = (0.075, 0.1, 0.15)
SHAPER_VIBRATION_REDUCTION = 20.0
TARGET_SMOOTHING = 0.12       # same as Klipper's default
SCV = 5.0                     # square corner velocity used in smoothing estimate (mm/s)
MIN_SWEEP_RMS_G = 0.05        # below this in 5-110 Hz there was no real sweep motion
WEAK_SWEEP_RMS_G = 0.15       # below this: signal weak, sensor probably not rigidly fixed
SWEEP_FMAX = 100.0            # highest frequency the generated sweeps reach

try:
    import numpy as np        # optional
except ImportError:
    np = None


# ---------------------------------------------------------------- sweep G-code

def make_sweep(axis, accel, max_rate_mm_min, steps_per_mm, fmin=5.0, fmax=100.0,
               hz_per_sec=1.0):
    """Back-and-forth moves of rising frequency on one axis.

    Each half cycle is a move of length L from standstill to standstill (the
    planner stops at every reversal), accelerated at `accel`, so one full
    cycle lasts 1/f when L = accel / (16 f^2). Peak speed accel / (4 f) must
    stay below the axis max rate, which raises fmin if needed. Step
    resolution (two steps minimum per move) caps fmax.
    """
    vmax = max_rate_mm_min / 60.0
    f_lo = max(fmin, accel / (4.0 * vmax) * 1.05)
    l_min = 2.0 / steps_per_mm
    f_hi = min(fmax, math.sqrt(accel / (16.0 * l_min)))
    lines = [
        "; OpenLaser resonance sweep, axis %s" % axis,
        "; accel %.0f mm/s^2 (must equal $12%d), %.1f-%.1f Hz, %.2f Hz/s" %
        (accel, 0 if axis == "X" else 1, f_lo, f_hi, hz_per_sec),
        "; LASER OFF: no S words, M5 first. Start with the head where it can move",
        ";   %.1f mm in the +%s direction (it returns to the start)." % (accel / (16.0 * f_lo * f_lo), axis),
        "M5", "G21", "G91",
    ]
    f = f_lo
    t = 0.0
    while f <= f_hi:
        L = accel / (16.0 * f * f)
        v = accel / (4.0 * f)
        F = min(max_rate_mm_min, math.ceil(v * 60.0 * 1.3))
        lines.append("G1 %s%.4f F%d" % (axis, L, F))
        lines.append("G1 %s%.4f" % (axis, -L))
        dt = 1.0 / f
        t += dt
        f += hz_per_sec * dt
    lines += ["G90", "M5", "; end of sweep (%.0f s)" % t]
    return lines, f_lo, f_hi, t


# ------------------------------------------------------------------ recording

def find_sensor_port():
    from serial.tools import list_ports
    for p in list_ports.comports():
        if p.vid == 0x2E8A:
            return p.device
    return None


def record(port, out_path, seconds=None, stop_on_enter=True, stop_event=None,
           progress=None):
    """Stream the sensor to a CSV file: t_s,x_g,y_g,z_g.

    Stops after `seconds`, when `stop_event` is set (GUI), or on Enter (CLI).
    `progress(elapsed_s, samples)` is called about twice a second. Returns a
    dict with samples, seconds, rate, gaps, fifo_full. Raises RuntimeError if
    the sensor does not answer as an OpenLaser streamer."""
    import serial
    import threading
    s = serial.Serial(port, 115200, timeout=0.05)
    s.reset_input_buffer()
    s.write(b"x")
    time.sleep(0.1)
    s.reset_input_buffer()
    s.write(b"i")
    time.sleep(0.2)
    info = s.read(200).decode("ascii", "replace").strip()
    if "OLPIS" not in info:
        s.close()
        raise RuntimeError("Sensor did not answer as OLPIS (got %r). Is the OpenLaser "
                           "streamer firmware installed?" % info)
    if "ERROR" in info:
        s.close()
        raise RuntimeError("Sensor reports: " + info)
    if progress is None:
        print("Sensor:", info)

    stop = stop_event or threading.Event()
    if stop_on_enter and seconds is None and stop_event is None:
        threading.Thread(target=lambda: (input(), stop.set()), daemon=True).start()

    s.write(b"s")
    buf = b""
    n_samples = 0
    lost_flags = 0
    gaps = 0
    last_seq = None
    t0 = time.time()
    last_report = t0
    with open(out_path, "w") as f:
        f.write("t_s,x_g,y_g,z_g\n")
        while not stop.is_set():
            if seconds is not None and time.time() - t0 >= seconds:
                break
            buf += s.read(4096)
            while True:
                i = buf.find(b"\xA5\x5A")
                if i < 0:
                    buf = buf[-1:]
                    break
                if len(buf) < i + 10:
                    buf = buf[i:]
                    break
                seq, count, flags, t_us = struct.unpack_from("<HBBI", buf, i + 2)
                need = i + 10 + count * 6
                if count > 33 or len(buf) < need:
                    if count > 33:
                        buf = buf[i + 2:]
                        continue
                    buf = buf[i:]
                    break
                if last_seq is not None and seq != ((last_seq + 1) & 0xFFFF):
                    gaps += 1
                last_seq = seq
                if flags & 1:
                    lost_flags += 1
                # samples were taken at 3200 Hz ending at t_us
                for k in range(count):
                    x, y, z = struct.unpack_from("<hhh", buf, i + 10 + 6 * k)
                    ts = t_us * 1e-6 - (count - 1 - k) / SAMPLE_RATE
                    f.write("%.6f,%.5f,%.5f,%.5f\n" % (ts, x * G_PER_LSB, y * G_PER_LSB,
                                                       z * G_PER_LSB))
                n_samples += count
                buf = buf[need:]
            now = time.time()
            el = now - t0
            if now - last_report < 0.5:
                continue
            last_report = now
            if progress is not None:
                progress(el, n_samples)
            else:
                sys.stdout.write("\r  recording %5.1f s, %7d samples (%.0f/s)  " %
                                 (el, n_samples, n_samples / max(el, 1e-3)))
                sys.stdout.flush()
    s.write(b"x")
    s.close()
    el = time.time() - t0
    stats = dict(samples=n_samples, seconds=el, rate=n_samples / max(el, 1e-3),
                 gaps=gaps, fifo_full=lost_flags)
    if progress is None:
        print("\n  done: %d samples in %.1f s (%.0f/s), frame gaps %d, FIFO-full frames %d"
              % (n_samples, el, stats["rate"], gaps, lost_flags))
        if gaps or lost_flags:
            print("  WARNING: some samples may be missing; results are still usable if few.")
    return stats


# ------------------------------------------------------------------- analysis

def load_csv(path):
    """Returns (x, y, z, fs). fs is the sample rate measured from the
    timestamps: the ADXL345's own clock is typically 1-2 % off 3200 Hz, which
    would shift every reported frequency by the same amount."""
    ts, xs, ys, zs = [], [], [], []
    with open(path) as f:
        next(f)
        for line in f:
            p = line.split(",")
            ts.append(float(p[0]))
            xs.append(float(p[1]))
            ys.append(float(p[2]))
            zs.append(float(p[3]))
    fs = SAMPLE_RATE
    if len(ts) > 1000 and ts[-1] > ts[0]:
        fs = (len(ts) - 1) / (ts[-1] - ts[0])
    return xs, ys, zs, fs


def _fft(a):
    """Iterative radix-2 FFT (pure Python fallback)."""
    n = len(a)
    j = 0
    a = list(a)
    for i in range(1, n):
        bit = n >> 1
        while j & bit:
            j ^= bit
            bit >>= 1
        j |= bit
        if i < j:
            a[i], a[j] = a[j], a[i]
    size = 2
    while size <= n:
        w = cmath.exp(-2j * math.pi / size)
        half = size // 2
        for start in range(0, n, size):
            wk = 1.0
            for k in range(half):
                u = a[start + k]
                v = a[start + k + half] * wk
                a[start + k] = u + v
                a[start + k + half] = u - v
                wk *= w
        size <<= 1
    return a


def welch_psd(sig, fs=SAMPLE_RATE, nfft=1024):
    """One-sided Welch PSD (Hann window, 50 % overlap). Returns (freqs, psd)."""
    step = nfft // 2
    if np is not None:
        x = np.asarray(sig, dtype=float)
        win = np.hanning(nfft)
        scale = 1.0 / (fs * (win ** 2).sum())
        acc = np.zeros(nfft // 2 + 1)
        cnt = 0
        for s0 in range(0, len(x) - nfft + 1, step):
            seg = x[s0:s0 + nfft]
            seg = (seg - seg.mean()) * win
            acc += np.abs(np.fft.rfft(seg)) ** 2
            cnt += 1
        psd = acc * scale / max(cnt, 1)
        psd[1:-1] *= 2.0
        freqs = np.fft.rfftfreq(nfft, 1.0 / fs)
        return list(freqs), list(psd)
    win = [0.5 - 0.5 * math.cos(2 * math.pi * i / (nfft - 1)) for i in range(nfft)]
    scale = 1.0 / (fs * sum(w * w for w in win))
    acc = [0.0] * (nfft // 2 + 1)
    cnt = 0
    for s0 in range(0, len(sig) - nfft + 1, step):
        seg = sig[s0:s0 + nfft]
        m = sum(seg) / nfft
        spec = _fft([(v - m) * w for v, w in zip(seg, win)])
        for k in range(nfft // 2 + 1):
            acc[k] += abs(spec[k]) ** 2
        cnt += 1
    psd = [v * scale / max(cnt, 1) for v in acc]
    for k in range(1, nfft // 2):
        psd[k] *= 2.0
    freqs = [k * fs / nfft for k in range(nfft // 2 + 1)]
    return freqs, psd


# Input shapers (amplitudes A, times T), standard definitions.
def shaper_zv(f, z=DAMPING):
    df = math.sqrt(1.0 - z * z)
    K = math.exp(-z * math.pi / df)
    td = 1.0 / (f * df)
    return [1.0, K], [0.0, 0.5 * td]


def shaper_mzv(f, z=DAMPING):
    df = math.sqrt(1.0 - z * z)
    K = math.exp(-0.75 * z * math.pi / df)
    td = 1.0 / (f * df)
    a1 = 1.0 - 1.0 / math.sqrt(2.0)
    a2 = (math.sqrt(2.0) - 1.0) * K
    a3 = a1 * K * K
    return [a1, a2, a3], [0.0, 0.375 * td, 0.75 * td]


def shaper_ei(f, z=DAMPING, v_tol=0.05):
    df = math.sqrt(1.0 - z * z)
    K = math.exp(-z * math.pi / df)
    td = 1.0 / (f * df)
    a1 = 0.25 * (1.0 + v_tol)
    a2 = 0.5 * (1.0 - v_tol) * K
    a3 = a1 * K * K
    return [a1, a2, a3], [0.0, 0.5 * td, td]


SHAPERS = (("ZV", shaper_zv), ("MZV", shaper_mzv), ("EI", shaper_ei))


def shaper_response(A, T, f, z):
    """Residual vibration ratio of a shaper at frequency f with damping z."""
    w = 2.0 * math.pi * f
    wd = w * math.sqrt(1.0 - z * z)
    tn = T[-1]
    S = C = 0.0
    for a, t in zip(A, T):
        e = a * math.exp(-z * w * (tn - t))
        S += e * math.sin(wd * t)
        C += e * math.cos(wd * t)
    return math.sqrt(S * S + C * C) / sum(A)


def remaining_vibrations(A, T, freqs, psd):
    thr = max(psd) / SHAPER_VIBRATION_REDUCTION
    total = sum(max(p - thr, 0.0) for p in psd)
    if total <= 0:
        return 0.0
    worst = 0.0
    for z in TEST_DAMPINGS:
        rem = sum(max(shaper_response(A, T, f, z) * p - thr, 0.0)
                  for f, p in zip(freqs, psd))
        worst = max(worst, rem / total)
    return worst


def shaper_smoothing(A, T, accel):
    half = 0.5 * accel
    inv = 1.0 / sum(A)
    ts = sum(a * t for a, t in zip(A, T)) * inv
    o90 = o180 = 0.0
    for a, t in zip(A, T):
        if t >= ts:
            o90 += a * (SCV + half * (t - ts)) * (t - ts)
            o180 += a * half * (t - ts) ** 2
    return max(o90 * inv * math.sqrt(2.0), o180 * inv)


def max_accel_for_smoothing(A, T, target=TARGET_SMOOTHING):
    lo, hi = 1.0, 1e6
    for _ in range(60):
        mid = 0.5 * (lo + hi)
        if shaper_smoothing(A, T, mid) <= target:
            lo = mid
        else:
            hi = mid
    return lo


def fit_shapers(freqs, psd, fmin=10.0, fmax=SWEEP_FMAX):
    # Only the swept band carries real information; beyond it is noise.
    band = [(f, p) for f, p in zip(freqs, psd) if 5.0 <= f <= fmax * 1.1]
    bf = [f for f, _ in band]
    bp = [p for _, p in band]
    results = []
    for name, fn in SHAPERS:
        best = None
        f = fmin
        while f <= fmax:
            A, T = fn(f)
            vib = remaining_vibrations(A, T, bf, bp)
            sm = shaper_smoothing(A, T, 5000.0)
            score = sm * (vib ** 1.5 + vib * 0.2 + 0.01)
            if best is None or score < best[0]:
                best = (score, f, vib, sm, max_accel_for_smoothing(A, T))
            f += 0.2
        at_edge = best[1] <= fmin + 1.0 or best[1] >= fmax - 1.0
        results.append((name,) + best[1:] + (at_edge,))
    return results  # (name, freq, vibrations, smoothing@5000, max_accel, at_edge)


def find_peaks(freqs, psd, fmin=5.0, fmax=150.0, count=3):
    pts = [(f, p) for f, p in zip(freqs, psd) if fmin <= f <= fmax]
    peaks = []
    df = freqs[1] - freqs[0]
    for i in range(1, len(pts) - 1):
        if pts[i][1] > pts[i - 1][1] and pts[i][1] >= pts[i + 1][1]:
            # parabolic interpolation on log power: sub-bin peak frequency
            a, b, c = (math.log(max(pts[i + k][1], 1e-30)) for k in (-1, 0, 1))
            den = a - 2.0 * b + c
            off = 0.5 * (a - c) / den if den != 0 else 0.0
            peaks.append((pts[i][0] + max(-0.5, min(0.5, off)) * df, pts[i][1]))
    peaks.sort(key=lambda fp: -fp[1])
    if not peaks:
        return []
    top = peaks[0][1]
    return [fp for fp in peaks if fp[1] >= top * 0.25][:count]


def principal_direction(xyz):
    """Unit vector of the dominant motion direction (top eigenvector of the
    3x3 covariance, by power iteration). The sensor's mounting orientation
    therefore does not matter."""
    n = len(xyz[0])
    step = max(1, n // 20000)
    m = [sum(c[::step]) / len(c[::step]) for c in xyz]
    C = [[0.0] * 3 for _ in range(3)]
    for i in range(0, n, step):
        v = [xyz[k][i] - m[k] for k in range(3)]
        for a in range(3):
            for b in range(3):
                C[a][b] += v[a] * v[b]
    vec = [1.0, 1.0, 1.0]
    for _ in range(50):
        w = [sum(C[a][b] * vec[b] for b in range(3)) for a in range(3)]
        norm = math.sqrt(sum(x * x for x in w)) or 1.0
        vec = [x / norm for x in w]
    lam = sum(vec[a] * sum(C[a][b] * vec[b] for b in range(3)) for a in range(3))
    tr = C[0][0] + C[1][1] + C[2][2]
    return vec, (lam / tr if tr > 0 else 0.0)


def gain_tracking(sig, fs, accel, nwin=2048, fmin=4.0, fmax=115.0):
    """Follow the sweep: in each short window find the frequency being driven
    (the strongest component in fmin..fmax) and the measured acceleration
    amplitude at it, divided by the commanded fundamental. The sweep's
    square-wave acceleration (+-a) has a fundamental of 4a/pi, so gain 1 means
    the head follows the motor exactly; above 1 the machine resonates.
    Returns a list of (drive_hz, gain)."""
    hop = nwin // 2
    if np is not None:
        win = np.hanning(nwin)
        wsum = float(win.sum())
        x = np.asarray(sig, dtype=float)
    else:
        win = [0.5 - 0.5 * math.cos(2 * math.pi * i / (nwin - 1)) for i in range(nwin)]
        wsum = sum(win)
    kmin = int(math.ceil(fmin * nwin / fs))
    kmax = int(fmax * nwin / fs)
    out = []
    for s0 in range(0, len(sig) - nwin, hop):
        if np is not None:
            seg = x[s0:s0 + nwin]
            mag = [float(v) for v in np.abs(np.fft.rfft((seg - seg.mean()) * win))]
        else:
            seg = sig[s0:s0 + nwin]
            mean = sum(seg) / nwin
            spec = _fft([(v - mean) * w for v, w in zip(seg, win)])
            mag = [abs(spec[k]) for k in range(nwin // 2 + 1)]
        k = max(range(kmin, kmax + 1), key=lambda j: mag[j])
        a, b, c = mag[k - 1], mag[k], mag[k + 1]
        den = a - 2 * b + c
        off = 0.5 * (a - c) / den if den != 0 else 0.0
        f = (k + max(-0.5, min(0.5, off))) * fs / nwin
        out.append((f, b * 2.0 / wsum))
    if not out:
        return []
    top = max(a for _, a in out)
    expected = 4.0 * accel / math.pi
    return [(f, a / expected) for f, a in out if a > 0.15 * top]


def bin_gain(track, width=2.5):
    bins = {}
    for f, g in track:
        bins.setdefault(int(f // width), []).append(g)
    return [((b + 0.5) * width, sum(v) / len(v), len(v)) for b, v in sorted(bins.items())]


def analyze(path, axis, ring_tol_mm=0.05, accel=None):
    """Analyse a sweep recording. `accel` is the acceleration ($120/$121) the
    sweep ran with; it is needed for the gain (response / command)."""
    if accel is None:
        accel = 6000.0 if axis == "X" else 3000.0
    xs, ys, zs, fs = load_csv(path)
    n = len(xs)
    if n < 4096:
        raise RuntimeError("%s: only %d samples, too short to analyse." % (path, n))
    print("\n== %s axis: %s (%d samples, %.1f s, sweep accel %.0f mm/s^2)" %
          (axis, path, n, n / fs, accel))
    xyz = [[g * MM_S2_PER_G for g in v] for v in (xs, ys, zs)]

    # Sanity check: real sweep motion between 5 and 110 Hz.
    psd_sum = None
    for c in xyz:
        freqs, p = welch_psd(c, fs)
        psd_sum = p if psd_sum is None else [a + b for a, b in zip(psd_sum, p)]
    df = freqs[1] - freqs[0]
    band_rms_g = math.sqrt(sum(p for f, p in zip(freqs, psd_sum) if 5.0 <= f <= 110.0) * df) \
        / MM_S2_PER_G
    print("  motion in the 5-110 Hz band: %.3f g RMS" % band_rms_g)
    if band_rms_g < MIN_SWEEP_RMS_G:
        print("  NO SWEEP MOTION DETECTED (below %.2f g): was the sweep file running, and is "
              "the sensor fixed to the head? No settings suggested." % MIN_SWEEP_RMS_G)
        return None
    weak = band_rms_g < WEAK_SWEEP_RMS_G
    if weak:
        print("  WARNING: weak signal (below %.2f g). The sensor is probably not fixed "
              "rigidly to the moving part: results are unreliable." % WEAK_SWEEP_RMS_G)

    # Gain along the motion direction, following the sweep.
    d, share = principal_direction(xyz)
    sig = [d[0] * a + d[1] * b + d[2] * c for a, b, c in zip(*xyz)]
    track = gain_tracking(sig, fs, accel)
    bins = [b for b in bin_gain(track) if b[2] >= 2]
    if len(bins) < 4:
        print("  could not follow the sweep (too few windows); no settings suggested")
        return None
    f_lo, f_hi = bins[0][0], bins[-1][0]
    print("  sweep followed from %.0f to %.0f Hz; gain = head motion / commanded motion:" %
          (f_lo, f_hi))
    gmax = max(g for _, g, _ in bins)
    print("\n".join("    %5.1f Hz  gain %4.2f  %s" % (f, g, "#" * int(round(20 * g / gmax)))
                    for f, g, _ in bins))

    # Main resonance: highest gain (refined by a weighted centroid of its
    # neighbours). If the gain is still near its maximum at the end of the
    # followed range, the resonance is at or above that frequency.
    i = max(range(len(bins)), key=lambda j: bins[j][1])
    peak_gain = bins[i][1]
    # Broad peaks (e.g. 81-99 Hz on the real X axis) need a robust centre:
    # gain-weighted centroid of all bins within 80 % of the peak gain.
    nb = [b for b in bins if b[1] >= 0.8 * peak_gain]
    f_res = sum(f * g for f, g, _ in nb) / sum(g for _, g, _ in nb)
    rising = i >= len(bins) - 2 and bins[-1][1] >= 0.85 * peak_gain
    flat = peak_gain < 1.3
    if flat:
        print("  no significant resonance below %.0f Hz (gain stays below 1.3)" % f_hi)
        f_res, lower_bound = f_hi, True
    elif rising:
        print("  main resonance AT OR ABOVE %.0f Hz (gain still rising at the end of the "
              "sweep, peak gain %.1f)" % (f_hi, peak_gain))
        f_res, lower_bound = max(f_res, f_hi), True
    else:
        print("  main resonance %.1f Hz (peak gain %.1f)" % (f_res, peak_gain))
        lower_bound = False

    w0 = 2.0 * math.pi * f_res
    a_ring = ring_tol_mm * w0 * w0
    # Never suggest more than one test step (+33 %) above the acceleration the
    # sweep ran with: the motor's torque limit is not measured here.
    step = round(accel * 1.33 / 100.0) * 100
    if a_ring <= accel:
        suggest = a_ring
        note = ("ringing reaches %.2f mm already at ~%.0f mm/s^2: lower to that "
                "(input shaping would allow more)." % (ring_tol_mm, a_ring))
    elif a_ring > step:
        suggest = step
        note = ("ringing is not the limit (it stays below %.2f mm up to ~%s%.0f mm/s^2); "
                "motor torque is. Next test step: %.0f. Raise stepwise with a test engraving "
                "each time; stop when the start position drifts (skipped steps) and back "
                "off ~20 %%." % (ring_tol_mm, ">" if lower_bound else "", a_ring, step))
    else:
        suggest = a_ring
        note = ("ringing stays below %.2f mm up to ~%.0f mm/s^2 (without input shaping); "
                "confirm with a test engraving." % (ring_tol_mm, a_ring))
    print("  -> " + note)

    gf = [f for f, _, _ in bins]
    gp = [g * g for _, g, _ in bins]
    fits = fit_shapers(gf, gp, fmin=max(10.0, f_lo), fmax=f_hi)
    if lower_bound:
        fits = [r[:5] + (True,) for r in fits]
    print("  input shaper candidates (for when the firmware supports shaping)%s:" %
          (": unreliable, resonance outside the swept range" if lower_bound else ""))
    for name, f, vib, sm, amax, edge in fits:
        print("    %-4s %6.1f Hz  remaining vibrations %5.1f %%  smoothing %.3f  "
              "max accel %6.0f%s" % (name, f, vib * 100.0, sm, amax,
                                     "  (unreliable)" if edge else ""))
    ok_fits = [r for r in fits if not r[5]] or fits
    best = min(ok_fits, key=lambda r: r[3] * (r[2] ** 1.5 + r[2] * 0.2 + 0.01))
    # Damping ratio from the half-power width of the gain peak (Q = f0 / width).
    # Rough, but enough for the speed-range estimate. Unknown when the peak was
    # not inside the sweep: assume 0.10.
    if lower_bound:
        zeta = 0.10
    else:
        half = peak_gain / math.sqrt(2.0)
        above = [f for f, g, _ in bins if g >= half]
        width = max(above) - min(above) + 2.5
        zeta = max(0.03, min(0.4, width / (2.0 * f_res)))
    print("  damping ratio ~%.2f%s" % (zeta, " (assumed)" if lower_bound else
                                         " (from the peak width)"))
    return dict(axis=axis, f0=f_res, lower_bound=lower_bound, peak_gain=peak_gain,
                gain_bins=bins, accel_no_shaper=suggest, accel_ring=a_ring, note=note,
                accel_used=accel, best_shaper=best, fits=fits, weak=weak,
                band_rms_g=band_rms_g, damping=zeta)


# ------------------------------------------------------------ speed range (raster)
def _step_move_residual(d, a, f0, zeta):
    """Ringing amplitude (mm) right after a short bang-bang move of length d
    (accelerate +a, then decelerate -a) on a single resonance f0/zeta. Worst
    case over f0 +-10 % (the measured frequency is not exact)."""
    t1 = math.sqrt(d / a)
    worst = 0.0
    for k in range(11):
        w = 2.0 * math.pi * f0 * (0.9 + 0.02 * k)
        wd = w * math.sqrt(1.0 - zeta * zeta)
        # three acceleration steps: +a at 0, -2a at t1, +a at 2 t1
        re = im = 0.0
        for c, t in ((1.0, 0.0), (-2.0, t1), (1.0, 2.0 * t1)):
            e = c * math.exp(-zeta * w * (2.0 * t1 - t))
            re += e * math.cos(wd * t)
            im += e * math.sin(wd * t)
        worst = max(worst, (a / (w * w)) * math.hypot(re, im))
    return worst


def speed_range(rx, ry, accel_x, accel_y, vmin=150.0, vmax=400.0, overscan=20.0,
                line_mm=0.1, tol=0.01, nspeeds=6):
    """Raster engraving model (X scans, Y steps one line interval at each X
    reversal). For each speed: the ringing left when the head reaches the
    engraved area, and the shortest overscan that brings it below `tol` mm.

    X: the reversal is an acceleration pulse of length 2v/a (worst-case phase:
    amplitude a/w^2 (1 + e^-zeta w T)); it then decays while the head
    accelerates and cruises through the overscan. Y: the line step rings and
    decays over the same time. rx/ry are analyze() results (either may be None).
    Returns (rows, text)."""
    speeds = [vmin + (vmax - vmin) * i / max(1, nspeeds - 1) for i in range(nspeeds)]
    rows = []
    for v in speeds:
        d_acc = v * v / (2.0 * accel_x)
        cruise = overscan - d_acc
        t_acc = v / accel_x
        row = dict(speed=v, accel_dist=d_acc, short=cruise < 0, x=None, y=None)
        need_t = 0.0
        if rx is not None:
            w, z = 2.0 * math.pi * rx["f0"], rx["damping"]
            T = 2.0 * v / accel_x
            amp = accel_x / (w * w) * min(1.0 + math.exp(-z * w * T), w * T)
            row["x"] = amp * math.exp(-z * w * max(0.0, cruise) / v)
            if amp > tol:
                need_t = max(need_t, math.log(amp / tol) / (z * w))
        if ry is not None:
            w, z = 2.0 * math.pi * ry["f0"], ry["damping"]
            r0 = _step_move_residual(line_mm, accel_y, ry["f0"], z)
            row["y"] = r0 * math.exp(-z * w * (t_acc + max(0.0, cruise) / v))
            if r0 > tol:
                need_t = max(need_t, math.log(r0 / tol) / (z * w) - t_acc)
        row["min_overscan"] = math.ceil(d_acc + v * max(0.0, need_t))
        rows.append(row)

    def mm(x):
        return "   -   " if x is None else "%7.3f" % x
    out = ["Raster speed range: $120=%.0f, $121=%.0f, overscan %.1f mm, line interval "
           "%.2f mm, allowed ripple %.3f mm" % (accel_x, accel_y, overscan, line_mm, tol),
           "  speed   accel dist   X ripple   Y ripple   min overscan",
           "  mm/s       mm          mm         mm          mm"]
    for r in rows:
        out.append("  %5.0f   %8.1f    %s    %s     %5d%s" % (
            r["speed"], r["accel_dist"], mm(r["x"]), mm(r["y"]), r["min_overscan"],
            "   OVERSCAN TOO SHORT: still accelerating in the image" if r["short"] else
            "   ripple above allowed" if max(r["x"] or 0, r["y"] or 0) > tol else ""))
    worst = max(r["min_overscan"] for r in rows)
    out.append("  -> overscan of at least %d mm covers %.0f-%.0f mm/s at these settings "
               "(LightBurn: Overscanning, in the layer's settings)." % (worst, vmin, vmax))
    out.append("  Model: one resonance per axis, damping estimated from the sweep. "
               "Confirm with a test engraving at the lowest and highest speed.")
    return rows, "\n".join(out)


def paste_lines(results):
    """The lines to paste into LightBurn's console ($120/$121)."""
    out = []
    for r in results:
        if r is None:
            continue
        idx = 0 if r["axis"] == "X" else 1
        out.append("$12%d=%d" % (idx, int(round(r["accel_no_shaper"] / 100.0) * 100)))
    return out


def print_paste(results, current_accels):
    rs = [r for r in results if r is not None]
    print("\n================ paste into LightBurn's console ================")
    for r, line in zip(rs, paste_lines(rs)):
        cur = current_accels.get(r["axis"], r.get("accel_used"))
        rec = int(line.split("=")[1])
        print(line + ("   (now %d: %s)" % (cur, "raise" if rec > cur else "lower"
                                          if rec < cur else "keep") if cur else ""))
    print("================================================================")
    for r in rs:
        if r.get("weak"):
            print("NOTE %s: weak signal - fix the sensor rigidly and measure again before "
                  "trusting these numbers." % r["axis"])
        print("%s: %s" % (r["axis"], r["note"]))
        name, f, vib, sm, amax = r["best_shaper"][:5]
        if not r.get("lower_bound"):
            print("Recommended shaper for %s (future firmware): %s at %.1f Hz "
                  "(max accel with shaping ~%.0f)" % (r["axis"], name, f, amax))


# ------------------------------------------------------------------ CLI / guide

def cmd_sweep(a):
    lines, f_lo, f_hi, t = make_sweep(a.axis, a.accel, a.max_rate, a.steps_per_mm,
                                      a.fmin, a.fmax, a.hz_per_sec)
    out = a.out or "sweep-%s.gc" % a.axis.lower()
    with open(out, "w") as f:
        f.write("\n".join(lines) + "\n")
    print("wrote %s: %d moves, %.1f-%.1f Hz, about %.0f s" % (out, len(lines) - 9, f_lo,
                                                             f_hi, t))


def cmd_record(a):
    port = a.port or find_sensor_port()
    if not port:
        raise SystemExit("No sensor found (USB VID 2E8A). Use --port COMx.")
    print("Recording from %s -> %s. %s" % (port, a.out, "Press Enter to stop."
                                           if a.seconds is None else ""))
    record(port, a.out, a.seconds)


def cmd_analyze(a):
    r = analyze(a.file, a.axis, a.ring_tol, a.accel)
    print_paste([r], {})


def cmd_speedrange(a):
    rx = ry = None
    with contextlib.redirect_stdout(io.StringIO()):
        if a.x:
            rx = analyze(a.x, "X", 0.05, a.accel_x)
        if a.y:
            ry = analyze(a.y, "Y", 0.05, a.accel_y)
    if rx is None and ry is None:
        raise SystemExit("Give at least one usable recording (--x and/or --y).")
    for acc in [a.accel_x] + ([a.try_accel_x] if a.try_accel_x else []):
        print(speed_range(rx, ry, acc, a.accel_y, a.vmin, a.vmax, a.overscan,
                          a.line_interval, a.tol)[1] + "\n")


def cmd_run(a):
    port = a.port or find_sensor_port()
    if not port:
        raise SystemExit("No sensor found (USB VID 2E8A). Plug in the PIS or use --port.")
    print(__doc__.split("Usage")[0].strip())
    print("\nSensor port: %s" % port)
    results = []
    for axis, accel, rate in (("X", a.accel_x, a.max_rate_x), ("Y", a.accel_y, a.max_rate_y)):
        lines, f_lo, f_hi, t = make_sweep(axis, accel, rate, a.steps_per_mm, a.fmin, a.fmax,
                                          a.hz_per_sec)
        gc = os.path.abspath("sweep-%s.gc" % axis.lower())
        with open(gc, "w") as f:
            f.write("\n".join(lines) + "\n")
        csv = os.path.abspath("resonance-%s.csv" % axis.lower())
        print("\n--- %s axis -----------------------------------------------------" % axis)
        print("1. Fix the sensor firmly on the laser head (cable not pulling).")
        print("2. Laser PSU power at zero. Head where it can move %.0f mm in +%s."
              % (accel / (16.0 * f_lo * f_lo) + 1, axis))
        print("3. LightBurn: $12%d must be %d. Next you run %s with File > Run GCode."
              % (0 if axis == "X" else 1, accel, gc))
        input("Press Enter to start recording, then start the file in LightBurn ...")
        print("Recording. Run the file now. Press Enter when the head has stopped "
              "(~%.0f s)." % t)
        record(port, csv)
        results.append(analyze(csv, axis, a.ring_tol, accel))
    print_paste(results, {"X": a.accel_x, "Y": a.accel_y})


def main():
    p = argparse.ArgumentParser(description="OpenLaser resonance helper (FYSETC PIS)")
    sub = p.add_subparsers(dest="cmd", required=True)

    def common_sweep(sp):
        sp.add_argument("--steps-per-mm", type=float, default=78.0, help="$100/$101")
        sp.add_argument("--fmin", type=float, default=5.0)
        sp.add_argument("--fmax", type=float, default=100.0)
        sp.add_argument("--hz-per-sec", type=float, default=1.0)

    sp = sub.add_parser("sweep")
    sp.add_argument("--axis", choices=("X", "Y"), required=True)
    sp.add_argument("--accel", type=float, default=6000.0, help="current $120/$121")
    sp.add_argument("--max-rate", type=float, default=30000.0, help="$110/$111 mm/min")
    sp.add_argument("--out")
    common_sweep(sp)
    sp.set_defaults(func=cmd_sweep)

    sp = sub.add_parser("record")
    sp.add_argument("--port")
    sp.add_argument("--out", required=True)
    sp.add_argument("--seconds", type=float)
    sp.set_defaults(func=cmd_record)

    sp = sub.add_parser("analyze")
    sp.add_argument("file")
    sp.add_argument("--axis", choices=("X", "Y"), required=True)
    sp.add_argument("--ring-tol", type=float, default=0.05, help="allowed ringing mm")
    sp.add_argument("--accel", type=float, help="acceleration the sweep ran with "
                    "($120/$121); default 6000 for X, 3000 for Y")
    sp.set_defaults(func=cmd_analyze)

    sp = sub.add_parser("speedrange", help="raster ripple and minimum overscan per speed")
    sp.add_argument("--x", help="X recording (csv)")
    sp.add_argument("--y", help="Y recording (csv)")
    sp.add_argument("--accel-x", type=float, default=6000.0, help="current $120")
    sp.add_argument("--accel-y", type=float, default=3000.0, help="current $121")
    sp.add_argument("--try-accel-x", type=float, help="also show this $120")
    sp.add_argument("--vmin", type=float, default=150.0, help="mm/s")
    sp.add_argument("--vmax", type=float, default=400.0, help="mm/s")
    sp.add_argument("--overscan", type=float, default=20.0, help="mm")
    sp.add_argument("--line-interval", type=float, default=0.1, help="mm")
    sp.add_argument("--tol", type=float, default=0.01, help="allowed ripple in the image, mm")
    sp.set_defaults(func=cmd_speedrange)

    sp = sub.add_parser("run")
    sp.add_argument("--port")
    sp.add_argument("--accel-x", type=float, default=6000.0, help="current $120")
    sp.add_argument("--accel-y", type=float, default=3000.0, help="current $121")
    sp.add_argument("--max-rate-x", type=float, default=30000.0, help="$110")
    sp.add_argument("--max-rate-y", type=float, default=6000.0, help="$111")
    sp.add_argument("--ring-tol", type=float, default=0.05)
    common_sweep(sp)
    sp.set_defaults(func=cmd_run)

    a = p.parse_args()
    try:
        a.func(a)
    except RuntimeError as e:
        raise SystemExit(str(e))


if __name__ == "__main__":
    main()
