"""A drum's picture, drawn from its sound: sixteen slices of time from left to right, sixteen bands of pitch from low to
high. The hits are md-plugintest's (MD_MANUAL): mono 32-bit float, 48 kHz."""
import numpy as np

RATE, N = 48000, 16


def measure(path, seconds=None, quiet=34.0, floor=42.0, top=15000):
    """The loudness (0..1) of each band and slice, and how long it lasts. seconds: that long, else until it has died away."""
    x = np.fromfile(path, '<f4').astype(float)
    env = np.sqrt(np.convolve(x * x, np.ones(480) / 480, 'same'))
    loud = np.nonzero(env > env.max() * 10 ** (-quiet / 20))[0]
    a, b = loud[0], loud[-1] + 1
    if seconds:
        b = min(len(x), a + int(seconds * RATE))
    size, step = 8192, (b - a) / N
    edges, f = np.geomspace(38, top, N + 1), np.fft.rfftfreq(size, 1 / RATE)
    win = int(np.clip(step * 1.6, 700, 3000))
    g = np.zeros((N, N))
    for i in range(N):
        mid = int(a + (i + .5) * step)
        seg = x[max(0, mid - win // 2):mid + win // 2]
        spec = np.abs(np.fft.rfft(seg * np.hanning(len(seg)), size)) ** 2
        for k in range(N):
            lo, hi = edges[k], edges[k + 1]
            m = (f >= lo) & (f < hi)
            g[k, i] = spec[m].sum() if m.any() else np.interp((lo * hi) ** .5, f, spec) * (hi - lo) / (f[1] - f[0])
    return np.clip(1 + 10 * np.log10(g / g.max() + 1e-12) / floor, 0, 1), (b - a) / RATE


def blocks(g, size=160):
    """Every band and slice a square, as big as it is loud."""
    c, d = size / N, ''
    for k in range(N):
        for i in range(N):
            s = round(g[k, i] ** .8 * 8) / 8 * c
            if s > 0:
                d += f'M{i * c + (c - s) / 2:.2f} {size - (k + 1) * c + (c - s) / 2:.2f}h{s:.2f}v{s:.2f}h-{s:.2f}z'
    return d


def bars(g, size=160, on=.33):
    """Every slice one bar, from its lowest band to its highest, as wide as it is loud."""
    c, d = size / N, ''
    for i in range(N):
        k = np.nonzero(g[:, i] > on)[0]
        if len(k):
            w = max(.15, g[:, i].max() ** .8) * c
            w = c + .25 if w > .9 * c else w   # (no hairlines between full ones)
            d += f'M{i * c + (c - w) / 2:.2f} {size - (k[-1] + 1) * c:.2f}h{w:.2f}v{(k[-1] + 1 - k[0]) * c:.2f}h-{w:.2f}z'
    return d


def picture(path, how=bars, seconds=None):
    return f'<svg class="sound" viewBox="0 0 160 160"><path fill="currentColor" d="{how(measure(path, seconds)[0])}"/></svg>'
