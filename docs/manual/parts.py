"""What the manual's pages are made of."""
import drums
from trace import svg  # noqa (docs/manual/trace.py)

CHAPTERS = [('orange', 'Start'), ('blue', 'Sounds'), ('green', 'Steps'), ('yellow', 'Songs'), ('pink', 'Extras')]


# the plugin's skins through the book, two or three a chapter
EMBER, FIRE = ('#ffe4d1', '#2b0f05'), ('#1a0a03', '#ff4d00')
NAVY, SKY, COBALT = ('#cfd8ff', '#0e1650'), ('#1a2fd0', '#dfe5ff'), ('#ffffff', '#2340ff')
PHOSPHOR, MINT, LEAF = ('#63ff9f', '#03190c'), ('#00502e', '#c9f5dc'), ('#02180c', '#00a862')
AMBER, SUN, STRAW = ('#ffc900', '#1c1400'), ('#1c1400', '#ffc900'), ('#5b4500', '#fff0bd')
ROSE, WINE, BLUSH = ('#2b0718', '#ff5fa8'), ('#ffc2dd', '#380a22'), ('#8c1250', '#ffe0ed')
NIGHT = ('#e4e6e3', '#131413')


class Book:
    """Built twice: the first time finds the page numbers the contents and the cross references need."""

    def __init__(self, figs, marks=None, total=48):
        self.figs, self.total, self.marks = figs, total, marks or {}
        self.out, self.found = [], {}

    def page(self, body, cls='', chapter='', mark=None, folio=True):
        n = len(self.out) + 1
        if mark:
            self.found[mark] = n
        f = f'<div class="folio px"><span>{chapter}</span><span>{n:02d}</span></div>' if folio else ''
        run = '<div class="run">' + ''.join(f'<i{" class=on" if i < max(1, round(n / self.total * 16)) else ""}></i>' for i in range(16)) + '</div>' if folio else ''
        self.out.append(f'<section class="page {cls}" id="p{n}">{run}{body}{f}</section>')

    def see(self, mark):
        n = self.marks.get(mark, 0)
        return f'<a href="#p{n}">page {n}</a>'

    def no(self, mark):
        return self.marks.get(mark, 0)

    def fig(self, name, crop=None, skin=None):
        """The plugin's screen, in a skin of its own (ink, paper), or in the page's colours."""
        s = svg(str(self.figs / (name + '.png')), crop)
        return s.replace('<svg ', f'<svg style="color:{skin[0]};background:{skin[1]}" ', 1) if skin else s

    def drum(self, name, how=drums.blocks, **kw):
        g, _ = drums.measure(self.figs / (name + '.f32'), **kw)
        return f'<svg class="sound" viewBox="0 0 160 160"><path fill="currentColor" d="{how(g)}"/></svg>'


def at(x, y, w, body, extra=''):
    return f'<div class="abs" style="left:{x}px;top:{y}px;width:{w}px;{extra}">{body}</div>'


def title(t, lead='', w=640, size=None):
    if len(t) <= 4:
        w = 230   # (a machine family: its lead is beside it)
    s = f' style="font-size:{size}px"' if size else ''
    return at(48, 44, w, f'<h1{s}>{t}</h1>') + (at(740, 48, 332, f'<p class="lead">{lead}</p>') if lead else '')


def key(*ks):
    return ' '.join(f'<kbd>{k}</kbd>' for k in ks)


def zone(k, n, x, y, w, h, low=False):
    """A part of a figure framed and numbered (x..h in the figure's pixels, k its scale)."""
    tag = f'<i class="tag{" low" if low else ""}">{n}</i>' if n else ''
    return f'<div class="zone" style="left:{x * k:.1f}px;top:{y * k:.1f}px;width:{w * k:.1f}px;height:{h * k:.1f}px">{tag}</div>'


def notes(items, gap=13, size=14):
    return ''.join(f'<div style="display:flex;gap:11px;margin-bottom:{gap}px"><i class="tag here">{i + 1}</i><div><h2 style="font-size:16.5px">{h}</h2><p style="font-size:{size}px;line-height:1.36">{t}</p></div></div>'
                   for i, (h, t) in enumerate(items))


def blocks(items, cols=3, gap=30, size=15, rule=True):
    """Short texts side by side, a heading on each."""
    top = 'border-top:1.5px solid;padding-top:11px' if rule else ''
    return (f'<div style="display:grid;grid-template-columns:repeat({cols},1fr);gap:22px {gap}px">'
            + ''.join(f'<div style="{top}"><h2>{h}</h2><p style="font-size:{size}px;margin-top:3px">{t}</p></div>' for h, t in items) + '</div>')


def table(rows, first=150, size=14, pad=6, head=None):
    """Two columns: a thing, what it is."""
    h = f'<div class="bar">{head}</div>' if head else ''
    return h + ''.join(f'<div class="row" style="grid-template-columns:{first}px 1fr;font-size:{size}px;padding:{pad}px 0"><span>{a}</span><span>{b}</span></div>' for a, b in rows)


def knobs(rows, size=13.5, first=58, pad=4.5, head=None):
    return table([(f'<b class="knob">{a}</b>', b) for a, b in rows], first, size, pad, head)


def tip(h, t):
    return f'<div class="tip"><b>{h}</b> {t}</div>'


def opener(book, i, drum, line, topics, how=drums.bars):
    cls, name = CHAPTERS[i]
    lst = ''.join(f'<a href="#p{book.no(m)}"><span>{t}</span><span>{book.no(m):02d}</span></a>' for t, m in topics)
    book.page(at(40, 30, 1040, f'<h1 style="font-size:128px;letter-spacing:-.055em">{name}</h1>')
              + at(48, 172, 330, f'<p class="lead">{line}</p>')
              + at(48, 0, 300, lst, 'top:auto;bottom:62px').replace('class="abs"', 'class="abs toc"')
              + at(430, 196, 520, book.drum(drum, how)),
              cls + ' full', f'{i + 1}', mark=name)


def machine_cells(book, machines, say, cols, pic=100, text_h=34):
    out = ''
    for m in machines:
        short = m['name'][4:]
        path = book.figs / f"m{m['id']}.f32"
        g, sec = drums.measure(path)
        out += (f'<div style="border-top:1.5px solid;padding-top:7px"><div style="display:flex;justify-content:space-between;align-items:baseline"><b class="big">{short}</b><span class="px">{sec * 1000:.0f} ms</span></div>'
                f'<div style="width:{pic}px;margin:7px 0 8px;color:var(--hot)"><svg class="sound" viewBox="0 0 160 160"><path fill="currentColor" d="{drums.blocks(g)}"/></svg></div>'
                f'<p style="font-size:12.5px;line-height:1.28;height:{text_h}px">{say[short]}</p><p class="px" style="font-size:8px;line-height:1.5;margin-top:4px">{" ".join(k for k in m["knobs"] if k)}</p></div>')
    return out
