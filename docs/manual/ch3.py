"""Steps."""
import drums
from parts import LEAF, MINT, PHOSPHOR, at, blocks, key, notes, opener, table, tip, title, zone

KEYS, BAR = (5, 572, 1262, 113), (345, 38, 920, 43)


def cells(on, n=16, h=24, gap=3, label=False, fill='var(--ink)'):
    """A row of steps: 0 empty, 1 a trig, 0..1 how full."""
    return (f'<div style="display:grid;grid-template-columns:repeat({n},1fr);gap:{gap}px">' + ''.join(
        f'<div style="height:{h}px;border:1.5px solid var(--ink);background:linear-gradient(to top,{fill} {round(100 * v)}%,transparent {round(100 * v)}%)"></div>' for v in on) + '</div>')


def build(b):
    opener(b, 2, 'hit07', 'A pattern is up to 64 steps for each of 16 tracks. Each step can have its own sound. That last part is the whole point.',
           [('Grid', 'grid'), ('Parameter locks', 'locks'), ('The lock lane', 'lane'), ('Accent, slide, swing', 'marks'), ('All 16 tracks', 'seq'), ('Generate', 'gen'), ('Length and speed', 'length'), ('Recording live', 'rec')])

    b.page(title('Grid: the keys<br>become steps', f'Press {key("G")}. You are looking at one track, sixteen steps at a time. A step that plays is called a trig.')
           + at(48, 182, 1024, b.fig('grid', BAR, PHOSPHOR) + '<div style="height:10px"></div>' + b.fig('grid', KEYS, PHOSPHOR))
           + at(48, 354, 496, table([('Click', 'A trig on, or off'), ('Drag', 'Paint or erase a run'), (key('Shift') + ' + click', f'Hold the step, to give it its own sound ({b.see("locks")})'), ('Right-click', 'The step&rsquo;s menu'), (key('Ctrl') + ' + click', 'Go to the track with that number'), (key('Alt') + ' + click', 'Mute the track with that number'), ('&lt; T1 BD &gt;', 'The track before, after')], 132, 14, 5))
           + at(576, 354, 496, table([('The dots', 'Pages of 16 steps. Click one to see it'), (key('&larr;', '&rarr;'), 'Page before, after'), ('X2 ' + key('Ctrl', 'D'), 'Twice as long, the steps repeated'), ('DEL', 'Remove this page'), (key('Shift', '&larr;') + ' ' + key('&rarr;'), 'Move the track&rsquo;s trigs a step'), (key('Ctrl', 'Shift', '&larr;'), 'Squeeze them to half the spacing'), (key('Ctrl', 'Shift', '&rarr;'), 'Stretch them to double')], 132, 14, 5))
           + at(48, 612, 1024, blocks([
               ('Copy without a menu', f'On a page dot, the track box or the pattern box: {key("Shift")} + click copies, {key("Ctrl")} + click pastes, {key("Alt")} + click clears.'),
               ('From the keyboard', f'{key("Ctrl", "C")} {key("Ctrl", "V")} {key("Del")} do the same to the page you see, all 16 tracks of it.')], 2, size=14.5)),
           'green', 'Steps / Grid', mark='grid')

    # parameter locks: the same kick, recorded with each step's locks
    locks = {0: (1, None, None), 4: (2, 100, 40), 8: (3, 52, 118), 10: (4, 112, None), 14: (5, None, 14)}
    strip = ''
    for i in range(16):
        if i not in locks:
            strip += f'<div><div style="height:126px"></div><div style="height:30px;border:1.5px solid;border-left-width:{1.5 if i == 0 else 0}px"></div><p class="px" style="margin:7px 0 0 5px">{i + 1}</p></div>'
            continue
        n, pitch, dec = locks[i]
        what = ''.join(f'<br>{k} {v}' for k, v in (('PTCH', pitch), ('DEC', dec)) if v is not None)
        g, _ = drums.measure(b.figs / f'lock{n}.f32', .42, top=1400)
        strip += (f'<div><div style="height:126px;width:128px;padding-bottom:5px;position:relative"><svg class="sound" viewBox="0 0 160 152"><path fill="currentColor" d="{drums.blocks(g)}"/></svg></div>'
                  f'<div style="height:30px;background:var(--ink)"></div><p class="px" style="margin:7px 0 0 5px"><b>{i + 1}</b>{what}</p></div>')
    b.page(at(48, 48, 700, '<h1 style="font-size:70px">One step.<br>Its own sound.</h1>')
           + at(744, 56, 328, '<p class="lead">A parameter lock is a knob that moves for one step only, then goes back. One drum track can play a bass line.</p>')
           + at(48, 226, 1024, strip, 'display:grid;grid-template-columns:repeat(16,64px)')
           + at(48, 462, 1024,
                f'<div><h2>1&ensp;Hold a step</h2><p>In GRID, {key("Shift")} + click it. A thick frame means you have it.</p></div>'
                '<div><h2>2&ensp;Turn anything</h2><p>Every knob you touch is locked to that step. Its value turns solid.</p></div>'
                f'<div><h2>3&ensp;Let go</h2><p>{key("Esc")}, or {key("Shift")} + click it again. The knobs jump back. The step remembers.</p></div>',
                'display:grid;grid-template-columns:repeat(3,1fr);gap:34px;border-top:1.5px solid;padding-top:14px')
           + at(48, 572, 496, b.fig('lock', (68, 91, 800, 143), PHOSPHOR))
           + at(576, 572, 496, f'<p style="font-size:14.5px"><b>Changed your mind?</b> With the step held, double-click a knob to clear its lock, or press {key("Del")} to clear them all. Click a knob without turning it to lock the value it has.</p><p style="margin-top:7px;font-size:14.5px"><b>About the picture.</b> One bass drum, TRX-BD, recorded five times with the locks written under it. Higher blocks are a higher note. A longer run rings longer.</p>'),
           'green full', 'Steps / Parameter locks', mark='locks')

    b.page(title('Draw the knob', f'Press {key("L")} in GRID. The keys turn into a graph of one knob&rsquo;s locks: the last knob you touched.')
           + at(48, 148, 1024, b.fig('win-l', KEYS, PHOSPHOR))
           + at(48, 262, 1024, blocks([('Drag', 'Draw across the trigs.'), (key('Shift') + ' + drag', 'A straight ramp, from where you start to where you stop.'), (key('Alt') + ' + click', 'Clear one.'), ('Wheel', f'Nudge one. With {key("Shift")}, by 8.')], 4, 24, 14.5))
           + at(48, 378, 1024, '<div class="bar">Hold several steps at once</div>')
           + at(48, 420, 496, table([(key('Ctrl', 'Shift') + ' + click', 'Add a step to the ones you hold'), (key('Shift') + ' + drag', 'Hold a run of them'), ('Turn a knob', 'Locks it on every one'), (key('Del'), 'Clears all their locks')], 150, 14, 5.5))
           + at(576, 420, 496, table([(key('Ctrl', 'C'), 'Copy them, locks and all'), (key('Ctrl', 'X'), 'Cut'), (key('Ctrl', 'V'), 'Paste from the step you hold now'), (key('Ctrl', 'D'), 'Repeat the figure right after itself. Press it again to walk along the page')], 90, 14, 5.5))
           + at(48, 600, 1024, blocks([
               ('64 rows', 'A pattern can lock 64 different knobs, on as many steps as you like. One row is one knob on one track. Opening the lane tells you how many are used.'),
               ('The machine can play them all', 'Every knob on SYNTHESIS, EFFECTS and ROUTING can be locked, and the LFO&rsquo;s SPD, DEP and MIX.')], 2, size=14.5)),
           'green', 'Steps / The lock lane', mark='lane')

    # accent, slide, swing
    acc = cells([1 if i in (0, 4, 8, 12) else .45 if i % 2 == 0 else 0 for i in range(16)], h=64)
    slide = '<svg class="sound" viewBox="0 0 320 64"><path fill="var(--ink)" d="' + ''.join(f'M{i * 20} {64 - v:.1f}h18v{v:.1f}h-18z' for i, v in enumerate([14] * 4 + [14 + 44 * k / 8 for k in range(8)] + [58] * 4)) + '"/></svg>'
    swing = '<svg class="sound" viewBox="0 0 320 64">' + ''.join(f'<path d="M{i * 20}.5 0v64" stroke="var(--ink)" stroke-width=".8" stroke-dasharray="2 3"/><path fill="var(--ink)" d="M{i * 20 + (6 if i % 2 else 0)} 16h10v48h-10z"/>' for i in range(16)) + '</svg>'
    three = ''.join(f'<div><div style="background:var(--hot);padding:16px 16px 14px">{pic}</div><h2 style="margin:14px 0 4px;font-size:22px">{n} &nbsp;{key(k)}</h2><p style="font-size:15px">{t}</p></div>' for n, k, pic, t in (
        ('Accent', 'A', acc, 'These steps play harder. How much harder is ACC on the PTN tab, for the whole pattern.'),
        ('Slide', 'S', slide, 'The knobs locked on this step glide to the next trig&rsquo;s values instead of jumping. It needs a lock to have something to slide.'),
        ('Swing', 'W', swing, 'These steps arrive late. Every second one is marked to begin with. SWNG on the PTN tab sets how late: 50% is straight.')))
    b.page(title('Three ways<br>to lean', 'In GRID, press the letter and the keys show that mark. Click or drag to paint it. Press the letter again to go back.')
           + at(48, 186, 1024, three, 'display:grid;grid-template-columns:repeat(3,1fr);gap:30px')
           + at(48, 466, 1024, b.fig('win-a', KEYS, LEAF))
           + at(48, 584, 1024, blocks([
               ('Everyone, or only this track', f'Marks belong to all 16 tracks at once, like on the machine. {key("Shift", "A")}, {key("Shift", "S")} or {key("Shift", "W")} gives each track its own.'),
               ('An accent is louder, no more', 'If you want it brighter or longer too, hold the same steps and lock a knob. Accent and locks stack.'),
               ('Try swing at 58%', 'Then nudge it one step at a time. The right number is different for every tempo.')], size=14.5)),
           'green', 'Steps / Accent, slide, swing', mark='marks')

    k = 700 / 1190
    b.page(title('See all sixteen', f'Press {key("Q")}, or SEQ. Every track is a row. Paint a whole beat without changing view.')
           + at(48, 152, 700, b.fig('seq', (72, 94, 1190, 474), PHOSPHOR) + ''.join(zone(k, i + 1, *z, low=i > 0) for i, z in enumerate([(276, 1, 506, 29), (2, 30, 148, 438), (156, 30, 190, 438), (352, 30, 836, 438)])).replace('class="zone"', 'class="zone lit"'))
           + at(788, 152, 284, '<div class="lit">' + notes([
               ('What you are editing', 'The tabs. TRIG paints steps. ACC, SLD, SWG the marks. LOCK one knob&rsquo;s values. The rest are extras.'),
               ('The track', 'Click to hear and select it.'),
               ('Mute, solo, and its own time', f'LEN, SPD and DIR: {b.see("poly")}.'),
               ('The steps', 'Drag to paint, also down across tracks. Right-drag erases.')], 12) + '</div>')
           + at(48, 462, 700, b.fig('seq-lock', (72, 94, 1190, 106), PHOSPHOR))
           + at(788, 462, 284, '<p style="font-size:14px"><b>On LOCK</b> and the extras&rsquo; tabs, click a trig to give it a value, drag up or down to change it, right-click to take it off. The arrows at the right pick the knob.</p>')
           + at(48, 580, 1024, blocks([
               ('It is the same pattern', 'GRID and SEQ are two looks at one thing. Edit in either.'),
               ('One drag, one undo', f'{key("Ctrl", "Z")} takes back the whole stroke.'),
               ('It follows along', 'While the pattern plays, the page with the playhead comes by itself, until you pick one.')], size=14.5)),
           'green', 'Steps / All 16 tracks', mark='seq')

    def euclid(n, rot=0):
        return [1 if ((i - rot) * n) % 16 < n else 0 for i in range(16)]
    rows = ''.join(f'<div style="display:grid;grid-template-columns:34px 1fr 150px;gap:14px;align-items:center;margin-bottom:7px"><b class="big">{n}</b>{cells(euclid(n), h=22)}<span style="font-size:13.5px">{t}</span></div>' for n, t in
                   ((3, 'Slow and heavy'), (4, 'Four on the floor'), (5, 'Off balance, good'), (7, 'Busy'), (9, 'Hats'), (11, 'Nearly a roll')))
    b.page(title('Ask for five hits', f'Press {key("E")} in GRID. The keys are now numbers. Click 5 and you get five hits, spread as evenly as sixteen steps allow.')
           + at(48, 152, 640, rows)
           + at(724, 152, 348, table([('Click N', 'N hits, evenly spread'), (key('Shift') + ' + click', 'N hits, anywhere. Again: anywhere else'), (key('Alt') + ' + click', 'Every Nth step'), ('Wheel', 'Turn the rhythm round'), (key('Alt', 'Shift') + ' + click', 'A second rhythm on top'), (key('B'), 'How the two combine: OR, AND, XOR, 1&minus;2'), (key('Shift') + ' + wheel', 'Turn the second round')], 138, 13.5, 5))
           + at(48, 420, 1024, b.fig('win-e', KEYS, PHOSPHOR))
           + at(48, 536, 1024, blocks([
               ('Your locks survive', 'A step that was there before keeps its locks. Try a dozen rhythms: they are all one undo.'),
               ('It remembers the recipe', f'Come back later, press {key("E")}, and go on from the same numbers.'),
               ('Odd lengths, odd rhythms', f'Give the track its own length ({b.see("poly")}) and the hits spread over that instead.')]))
           + at(48, 664, 1024, tip('Try this.', 'Cowbell 5. Rim 7, turned by two. Maracas 11. You have not programmed anything yet and it already walks.')),
           'green', 'Steps / Generate', mark='gen')

    b.page(title('How long,<br>how fast', 'The PTN tab, bottom right. These belong to the pattern, not to the kit.')
           + at(48, 182, 484, b.fig('tab-ptn', (870, 334, 393, 234), MINT))
           + at(576, 182, 496, table([('<b class="knob">LEN</b>', 'Length, 1 to 64 steps'), ('<b class="knob">SPD</b>', 'Speed against the tempo. 1X is sixteenths'), ('<b class="knob">SWNG</b>', 'Swing, 50 to 80%'), ('<b class="knob">ACC</b>', 'How hard an accent hits'), ('<b class="knob">KIT</b>', 'The kit this pattern brings with it'), ('<b class="knob">CHNG</b>', f'What happens when you change pattern: {b.see("patterns")}'), ('<b class="knob">PAGE</b>', 'The page GRID shows'), ('<b class="knob">XTRA</b>', f'The extras, on or off: {b.see("Extras")}')], 58, 14, 5.6, 'PTN'))
           + at(48, 484, 1024, '<div style="display:grid;grid-template-columns:repeat(8,1fr);gap:12px">' + ''.join(f'<div style="border-top:1.5px solid;padding-top:6px"><b class="big">{n}</b><p style="font-size:12.5px;line-height:1.3">{t}</p></div>' for n, t in (('1/8X', 'half notes'), ('1/4X', 'quarters'), ('1/2X', 'eighths'), ('3/4X', 'eighth triplets'), ('1X', 'sixteenths'), ('3/2X', 'sixteenth triplets'), ('2X', 'thirty-seconds'), ('3X', '32nd triplets'))) + '</div>')
           + at(48, 586, 1024, blocks([
               ('One step is&hellip;', 'The row above is what a step lasts at each speed. 2X, 3/4X and 3/2X are the machine&rsquo;s. The slow ones and 3X are ours.'),
               ('Slower is longer', '16 steps at 1/2X is two bars. At 1/8X it is eight. Good for pads and long changes.'),
               ('Accents from your keyboard', 'OUT tab, VEL on ACCENT: hard notes play accented, and ACNT sets how much. On VOLUME, velocity is just loudness.')], size=14.5)),
           'green', 'Steps / Length and speed', mark='length')

    b.page(title('Play it in', 'Press REC, start the pattern, and play. What you do lands on the step that is playing, and stays there.')
           + at(48, 148, 496, b.fig('window', (345, 38, 216, 43), LEAF))
           + at(588, 148, 484, '<ol style="font-size:16px"><li>Click <b>REC</b>, then play. The dot blinks while it records.</li><li>Click track keys, or play them from a keyboard.</li><li>Turn knobs. Each turn becomes a lock on the next trig of that track.</li><li>Click REC again to stop recording. The pattern keeps going.</li></ol>')
           + at(48, 336, 1024, '<div class="bar">The keyboard</div>')
           + at(48, 382, 1024, '<div style="display:grid;grid-template-columns:repeat(16,1fr);gap:4px">' + ''.join(f'<div style="border:1.5px solid;height:74px;padding:6px 7px"><b class="big" style="font-size:15px">{n}</b><p class="px" style="margin-top:16px">T{i + 1}</p></div>' for i, n in enumerate('C1 D1 E1 F1 G1 A1 B1 C2 D2 E2 F2 G2 A2 B2 C3 D3'.split())) + '</div>')
           + at(48, 490, 1024, blocks([
               ('White keys only', f'From C1 up, on MIDI channel 1. Change any of them on {b.see("midi")}.'),
               ('Take it back', f'{key("Ctrl", "Z")} removes everything from that run of recording.'),
               ('Only in pattern mode', 'REC works while a pattern loops, not while a song plays.'),
               ('It snaps to the grid', 'If you want it loose, nudge the trigs afterwards: ' + b.see('time') + '.'),
               ('No velocity on a step', 'The machine keeps no velocity per trig. Lock VOL instead, or use accents.'),
               ('Or use your DAW', f'Record MIDI there and play the tracks like any drum rack. Both work at once: {b.see("daw")}.')])),
           'green', 'Steps / Recording live', mark='rec')
