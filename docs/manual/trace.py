"""A black-on-white PNG as one SVG path (the outlines of its ink): sharp at any size, in any colour.
Needs pymupdf (to read the PNG) and numpy."""
import sys
import numpy as np
import pymupdf


def ink(png):
    p = pymupdf.Pixmap(pymupdf.csGRAY, pymupdf.Pixmap(png))
    if p.alpha:
        p = pymupdf.Pixmap(p, 0)
    return np.frombuffer(p.samples, np.uint8).reshape(p.height, p.stride)[:, :p.width] < 128


def outline(m):
    """Boundary loops of the mask, corners only, ink kept on the left."""
    h, w = m.shape
    g = np.zeros((h + 2, w + 2), bool)
    g[1:-1, 1:-1] = m
    nxt = {}
    def add(a, b):
        nxt.setdefault(a, []).append(b)
    for y, x in zip(*np.nonzero(g[1:, :] != g[:-1, :])):      # horizontal edges under row y
        below = g[y + 1, x]
        add((x - 1, y), (x, y)) if below else add((x, y), (x - 1, y))
    for y, x in zip(*np.nonzero(g[:, 1:] != g[:, :-1])):      # vertical edges right of column x
        right = g[y, x + 1]
        add((x, y), (x, y - 1)) if right else add((x, y - 1), (x, y))
    out = []
    while nxt:
        start, ends = next(iter(nxt.items()))
        loop, at = [start], start
        while True:
            ends = nxt[at]
            b = ends.pop()
            if not ends:
                del nxt[at]
            if len(loop) > 1 and ((loop[-2][0] == loop[-1][0] == b[0]) or (loop[-2][1] == loop[-1][1] == b[1])):
                loop[-1] = b
            else:
                loop.append(b)
            at = b
            if at == start:
                break
        s, (px, py) = f'M{loop[0][0]} {loop[0][1]}', loop[0]
        for x, y in loop[1:-1]:
            s += f'h{x - px}' if y == py else f'v{y - py}'
            px, py = x, y
        out.append(s + 'z')
    return ''.join(out)


def svg(png, crop=None, cls='lcd'):
    """crop: x, y, w, h in the picture's pixels."""
    m = ink(png)
    x, y, w, h = crop or (0, 0, m.shape[1], m.shape[0])
    return (f'<svg class="{cls}" viewBox="0 0 {w} {h}" xmlns="http://www.w3.org/2000/svg">'
            f'<path fill="currentColor" fill-rule="evenodd" d="{outline(m[y:y + h, x:x + w])}"/></svg>')


if __name__ == '__main__':
    print(svg(sys.argv[1]))
