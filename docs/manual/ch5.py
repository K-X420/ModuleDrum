"""Extras, and the back of the book."""
import json
import re

from parts import BLUSH, NIGHT, ROSE, WINE, at, blocks, key, notes, opener, table, tip, title

KEYS = (5, 572, 1262, 113)


def build(b):
    opener(b, 4, 'hit14', 'Ideas from newer machines, added to an old one. They are off until you turn them on: PTN tab, XTRA. Off, the sequencer is the Machinedrum&rsquo;s.',
           [('Conditions', 'cond'), ('Timing and retrigs', 'time'), ('Trigless and sound locks', 'pool'), ('Tracks on their own', 'poly')])

    # conditions over eight rounds
    def row(name, on, text):
        c = ''.join(f'<div style="height:21px;border:1.5px solid;{"background:var(--ink)" if v == 1 else "background:var(--hot)" if v else ""}"></div>' for v in on)
        return f'<div style="display:grid;grid-template-columns:62px 340px 1fr;gap:16px;align-items:center;margin-bottom:6px"><b class="big" style="font-size:15px">{name}</b><div style="display:grid;grid-template-columns:repeat(8,1fr);gap:4px">{c}</div><span style="font-size:14px">{text}</span></div>'
    rows = (row('1:2', [1, 0] * 4, 'The first of every two rounds') + row('3:4', [0, 0, 1, 0] * 2, 'The third of every four') + row('1ST', [1] + [0] * 7, 'Only the first round')
            + row('!1ST', [0] + [1] * 7, 'Every round but the first') + row('50%', [2] * 8, 'Maybe. Rolled again each time') + row('FILL', [0, 0, 0, 1, 0, 0, 0, 1], f'While you hold {key("F")}'))
    b.page(title('Not every time', f'Press {key("C")} in GRID and a trig can have a condition: play only when it is true. One bar becomes eight.')
           + at(48, 148, 700, '<div style="display:grid;grid-template-columns:62px 340px 1fr;gap:16px;margin-bottom:6px" class="px"><span></span><span>Round 1 to 8</span><span></span></div>' + rows)
           + at(788, 148, 284, table([('<b>PRE</b>', 'The last condition on this track was true'), ('<b>NEI</b>', 'The last one on the track before was'), ('<b>!</b> in front', 'The opposite'), ('<b>ALWAYS</b>', 'Ignore the track&rsquo;s condition')], 74, 13.5, 6))
           + at(48, 366, 1024, b.fig('win-c', KEYS, WINE))
           + at(48, 486, 496, table([('Click', 'Give it the last one you used. Again: take it off'), ('Wheel', 'Change it'), (key('F'), 'Fill, while held'), (key('Shift', 'F'), 'Fill, until you press it again')], 118, 14, 4.6))
           + at(576, 486, 496, table([(key('Alt') + ' + wheel', 'What it decides: the sound and its locks, only the sound, or only the locks'), (key('Shift') + ' + wheel', 'A condition for the whole track, for trigs without their own')], 118, 14, 4.6))
           + at(48, 628, 1024, tip('A drummer in two steps.', 'Snare ghost notes at 33%, and a crash on step 1 at 1:8. Nobody will believe it is one bar.')),
           'pink', 'Extras / Conditions', mark='cond')

    def hits(n, steps, fade=0):
        """A retrig: n hits a step over some steps, fading."""
        w, total, d = 30, n * steps, ''
        for i in range(total):
            x = i / n * w
            f = i / max(1, total - 1)
            h = 52 * ((1 - .95 * f) if fade < 0 else (.05 + .95 * f) if fade > 0 else 1)
            d += f'M{x:.1f} {56 - h:.1f}h{max(1.3, w / n - 1.6):.1f}v{h:.1f}h-{max(1.3, w / n - 1.6):.1f}z'
        return f'<svg class="sound" viewBox="0 0 122 58"><path d="M0 57h122" stroke="var(--ink)" stroke-width="1.2"/><path fill="var(--ink)" d="{d}"/></svg>'
    rolls = ''.join(f'<div><div style="background:var(--hot);padding:11px 12px 9px">{hits(*a)}</div><p class="px" style="margin-top:6px">{t}</p></div>' for a, t in (((2, 1), '1/32'), ((3, 2), '1/48, 2 steps'), ((4, 2), '1/64, 2 steps'), ((8, 1), '1/128'), ((4, 4, -1), '1/64, 4 steps, V-60'), ((4, 4, 1), '1/64, 4 steps, V+60')))
    b.page(title('Early, late,<br>and again', 'Two windows for what happens between the steps.')
           + at(48, 176, 496, f'<div class="bar">Time &nbsp;{key("T")}</div><p style="margin:10px 0 12px">Push a trig off the grid, by 24ths of a step: up to 23 early or late. Late snares drag, early hats hurry.</p>')
           + at(576, 176, 496, f'<div class="bar">Retrig &nbsp;{key("R")}</div><p style="margin:10px 0 12px">One trig becomes a roll: 2 to 16 hits a step, for up to 8 steps, fading out or in.</p>')
           + at(48, 296, 496, b.fig('win-t', (5, 572, 1262, 113), WINE)) + at(576, 296, 496, b.fig('win-r', (5, 572, 1262, 113), WINE))
           + at(48, 362, 496, table([('Click', 'Nudge it. Again: back on the grid'), ('Wheel', 'Earlier, later'), (key('H'), 'Nudge the whole track at random'), (key('Shift', 'H'), 'More'), (key('Del'), 'Everything back on the grid')], 118, 14, 4.8))
           + at(576, 362, 496, table([('Click', 'A roll. Again: none'), ('Wheel', 'How fast'), (key('Shift') + ' + wheel', 'How long'), (key('Alt') + ' + wheel', 'Fade out (down) or in (up)')], 118, 14, 4.8))
           + at(48, 540, 1024, rolls, 'display:grid;grid-template-columns:repeat(6,1fr);gap:16px')
           + at(48, 664, 1024, tip('Trap hats', 'are three retrigs and a pitch lock. Footwork toms are the same thing, slower and lower.')),
           'pink', 'Extras / Timing and retrigs', mark='time')

    b.page(title('A trig without<br>a sound, a sound<br>without a track', '', 560)
           + at(660, 48, 412, '<p class="lead">Two more kinds of lock. One only moves knobs. The other swaps the whole drum for one step.</p>')
           + at(48, 232, 496, '<div class="bar">Trigless locks</div><p style="margin:11px 0 10px">Hold an <b>empty</b> step and turn a knob. The step gets a hollow box: it plays nothing, but the knob moves there, and stays until the track&rsquo;s next trig.</p>'
                + '<p>A long cymbal with its filter closing in three places. A bass note that bends after it starts. That is what they are for.</p>')
           + at(576, 232, 496, f'<div class="bar">Sound locks &nbsp;{key("P")}</div><p style="margin:11px 0 10px">MENU &rsaquo; SOUND POOL holds 64 sounds. STORE puts the selected track&rsquo;s sound in. Then press {key("P")} in GRID and click a trig: that one step plays the pool sound, with its machine, knobs and LFO.</p>'
                + '<p>The next trig without one is the track&rsquo;s own sound again.</p>')
           + at(48, 446, 496, b.fig('pool', (72, 94, 1190, 474), ROSE))
           + at(576, 446, 496, b.fig('win-p', (5, 572, 1262, 113), ROSE) + '<div style="height:16px"></div>'
                + table([('Click', 'The sound picked in the pool. Again: none'), ('Wheel', 'Through the pool'), ('PLAY ON T1', f'Hear it there. So does {key("Space")}')], 118, 14, 5))
           + at(576, 640, 496, tip('Sixteen tracks?', 'With a pool, one track can be a whole percussion section.')),
           'pink', 'Extras / Trigless and sound locks', mark='pool')

    def loop(n, total=32, d=0):
        out = ''
        for i in range(total):
            s = i % n
            s = s if d == 0 else n - 1 - s if d == 1 else (lambda q: q if q < n else 2 * n - 2 - q)(i % (2 * n - 2))
            lit = s % 4 == 0 or s == n - 1 and n % 4
            out += f'<div style="height:20px;border:1.2px solid;{"background:var(--ink)" if s == 0 else "background:var(--hot)" if lit else ""}"></div>'
        return f'<div style="display:grid;grid-template-columns:repeat({total},1fr);gap:2px">{out}</div>'
    rows = ''.join(f'<div style="display:grid;grid-template-columns:150px 1fr;gap:16px;align-items:center;margin-bottom:7px"><b class="big" style="font-size:14px">{t}</b>{g}</div>' for t, g in
                   (('LEN 16', loop(16)), ('LEN 12', loop(12)), ('LEN 7', loop(7)), ('LEN 12, REV', loop(12, d=1)), ('LEN 7, PING', loop(7, d=2))))
    b.page(title('Tracks on<br>their own time', 'Each track can have its own length, speed and direction. Black is where its step 1 comes round.')
           + at(48, 178, 1024, rows)
           + at(48, 330, 496, table([('<b class="knob">LEN</b>', 'How many steps before this track starts over'), ('<b class="knob">SPD</b>', 'Its speed, against the pattern&rsquo;s'), ('<b class="knob">DIR</b>', 'FWD, REV, PING back and forth, RND')], 50, 14, 5.4, f'In SEQ &nbsp;{key("Q")}, on each row')
                + f'<p style="font-size:14px;margin-top:10px">Drag or wheel them. Right-click puts one back. In GRID, {key("Ctrl", "Alt")} + click a step makes it the track&rsquo;s last.</p>')
           + at(576, 330, 496, table([('<b class="knob">WRAP</b>', 'When all tracks start over together: never, at the longest or shortest loop, or every so many steps'), ('<b class="knob">CHAIN</b>', 'When the next pattern may come in'), ('<b class="knob">TCND</b>', 'A condition for the whole track')], 58, 14, 5.4, 'On the XTR tab, for the pattern'))
           + at(48, 524, 1024, blocks([
               ('Never the same bar', '16 against 12 meets again after 3 bars. Add a 7 and it takes 21. That is a whole intro from three loops.'),
               ('Random that repeats', 'RND shuffles the steps the same way each time you start, so what you liked comes back.'),
               ('Use WRAP for sanity', 'Set it to 64 and everything lands together every four bars, whatever the tracks do in between.')])),
           'pink', 'Extras / Tracks on their own', mark='poly')

    back(b)


def back(b):
    b.page(title('MIDI', 'MENU &rsaquo; MIDI SETTINGS. To make music in a DAW, change nothing.')
           + at(48, 132, 640, b.fig('midi', (72, 94, 1190, 474), NIGHT))
           + at(724, 132, 348, table([('BASE CHANNEL', 'Where notes come in: 1'), ('PROGRAM CHANGE', 'Pick patterns from outside, or tell others'), ('MIDI OUT', 'The trigs as notes, the knobs as controllers'), ('CTRL IN', 'Follow the DAW&rsquo;s play button'), ('TEMPO OUT', 'Send a clock'), ('CTRL OUT', 'Send start and stop'), ('LOCAL', 'Off: the knobs only send, and the sound does what comes back')], 124, 13, 4.2))
           + at(48, 410, 1024, blocks([
               ('Teach it a note', f'Click a box under TRIG NOTES, then play the key you want. {key("Esc")} if you change your mind.'),
               ('Patterns on keys', 'Set FROM to a white key. From there up, the white keys are sixteen patterns. GATE plays while you hold, MOMENTARY returns to the one before, QUEUE waits its turn.'),
               ('Your machine&rsquo;s own map', 'FROM PROJECT takes the note map, channel and routing out of a Machinedrum backup in the library.'),
               ('Trigger from audio', 'INPUT TRIGS: the side-chain&rsquo;s left and right each play a track when they jump in level. Turn up SENS or VMIN first; at 0 they stay silent.'),
               ('Controllers', 'Tracks 1 to 4 answer on the base channel, 5 to 8 on the next, and so on. Within each four, the 24 knobs start at CC 16, 40, 72 and 96, levels at CC 8 to 11.'),
               ('Not every DAW sends clock', 'Some keep a plugin&rsquo;s MIDI clock to themselves. The app without a DAW sends it straight out.')], size=14.5)),
           'orange', 'Back / MIDI', mark='midi')

    b.page(title('When it<br>won&rsquo;t play', '')
           + at(48, 172, 496, '<div class="bar">No sound</div>' + table([('It asks for a file', f'It has no OS yet: {b.see("os")}'), ('SEQ OFF, bottom right', 'OUT tab, SEQ on'), ('It runs, but silent', 'The track is muted (M), or the pattern is empty: a minus after its name'), ('One track is silent', 'Its OUT is not MAIN, or FLTF is all the way up'), ('Works, then stops', 'A mute group: another track&rsquo;s MUTG points here'), ('INP is silent', 'Nothing reaches the side-chain, or it needs one trig to wake up')], 160, 13.5, 5.2))
           + at(576, 172, 496, '<div class="bar">Strange sound</div>' + table([('Clicks and dropouts', 'A bigger audio buffer in your DAW. The plugin runs a whole machine in there'), ('The echo gets louder', 'Delay FB is above 63'), ('Knobs jump by themselves', 'Locks, an LFO or a scene. Look for solid values'), ('A knob won&rsquo;t change the step', 'That step has a lock on it'), ('Two beats at once', 'Your clip and the pattern both play. Turn SEQ off, or empty the clip'), ('A sample is backwards', 'END is below STRT')], 160, 13.5, 5.2))
           + at(48, 476, 1024, '<div class="bar">Got the real one?</div>')
           + at(48, 520, 1024, blocks([
               ('Files go both ways', 'Export a .syx from the Library app and send it with Elektron&rsquo;s own transfer tool. The plugin does not talk to the machine directly yet.'),
               ('What stays behind', 'The extras, scenes and the sound pool. The machine has nowhere to put them.'),
               ('What it won&rsquo;t know', 'GND-SW, GND-PU, the extra oscillators and our five LFO shapes. Avoid those in kits that should travel.')], size=14.5))
           + at(48, 652, 1024, tip('Found a bug?', 'github.com/K-X420/ModuleDrum, under Issues. Say what you did, your DAW, and your system. It gets read.')),
           'orange', 'Back / When it won&rsquo;t play', mark='trouble')

    # every knob, from the plugin's own words
    src = (b.root / 'src/plugin/md/MdParamWords.h').read_text('utf-8')
    words = dict(re.findall(r'\{"([A-Z0-9]+)", "([^"]+)"\}', src))
    used = {k for m in json.loads((b.figs / 'machines.json').read_text('utf-8')) for k in m['knobs'] if k}
    words.update(HARD='A harder hit', HP='High-pass cutoff', STRT='A harder start. E12, ROM: cut in later', RATE='Clap rate', MTAL='More metal', SIZE='Size of the drum or cymbal', SHAP='Saw to triangle', WIDT='Pulse width', UNIS='Doubled, detuned',
                 PTC2='A second oscillator', PTC3='A third', PTC4='A fourth', POWR='TRX-S2 only. Try it', NTUN='TRX-S2 only. Try it', NTYP='TRX-S2 only. Try it', GRAB='When the cymbal is choked', HAMR='Softer mallet')
    words = {k: v for k, v in words.items() if k in used}
    missing = sorted(used - set(words))
    assert not missing, missing
    items = ''.join(f'<div class="word"><b class="knob">{k}</b><span>{v}</span></div>' for k, v in sorted(words.items()))
    b.page(title('Every knob', 'The SYNTHESIS pages of the drum machines, A to Z.')
           + at(48, 124, 1024, items, 'columns:5;column-gap:18px'), 'orange', 'Back / Every knob', mark='all')

    def keyrow(ks, t):
        return f'<div style="display:grid;grid-template-columns:138px 1fr;align-items:center;min-height:25.5px"><span>{key(*ks)}</span><span style="font-size:13.5px;line-height:1.2">{t}</span></div>'
    cols = [[
        ('orange', 'Views', [(['G'], 'Grid: the keys are steps'), (['Q'], 'All 16 tracks&rsquo; steps'), (['M'], 'Mixer'), (['N'], 'Scenes'), (['Esc'], 'Back out')]),
        ('green', 'A step, in grid', [(['Click'], 'On, off'), (['Drag'], 'Paint a run'), (['Shift', 'Click'], 'Hold it, to lock knobs'), (['Ctrl', 'Shift', 'Click'], 'Hold another'), (['Right-click'], 'Its menu'), (['&larr;', '&rarr;'], 'Page before, page after'), (['Shift', '&larr; / &rarr;'], 'Move the trigs a step'), (['Ctrl', 'Shift', '&larr; / &rarr;'], 'Squeeze, stretch')])], [
        ('green', 'Windows, in grid', [(['A', 'S', 'W'], 'Accent, slide, swing'), (['L'], 'Draw one knob&rsquo;s locks'), (['E'], 'Generate a rhythm')]),
        ('pink', 'With extras on', [(['C', 'T', 'R'], 'Condition, time, retrig'), (['P'], 'A sound from the pool'), (['F'], 'Fill, while held'), (['Ctrl', 'Alt', 'Click'], 'The track ends here')]),
        ('blue', 'Sounds', [(['Alt', 'Turn'], 'That knob, on every track'), (['U'], 'Mutate the sound'), (['&uarr;', '&darr;'], 'Kit or sound before, after'), (['Ctrl', 'Shift', 'C / V'], 'Copy, paste the machine'), (['Ctrl', 'Alt', '&larr; / &rarr;'], 'Swap with the next track')])], [
        ('orange', 'Copy and undo', [(['Ctrl', 'C / V'], 'Copy, paste the page'), (['Del'], 'Clear it'), (['Ctrl', 'D'], 'Double the pattern'), (['Ctrl', 'Shift', 'D'], 'Clone the pattern'), (['Ctrl', 'Z'], 'Undo an edit'), (['Ctrl', 'Alt', 'Z'], 'Undo a kit or sound'), (['Ctrl', 'R'], 'Reload the kit')]),
        ('yellow', 'The song page', [(['&uarr;', '&darr;'], 'Pick a row'), (['Enter'], 'Start there, or cue it'), (['Ctrl', '&darr;'], 'Insert a row'), (['Ctrl', '&uarr;'], 'Delete it'), (['Ctrl', 'C / V'], 'Copy, paste the row')])]]

    def block(c, n, rows):
        return f'<div class="{c}" style="margin-bottom:20px"><h2 style="border-top:7px solid var(--hot);padding:8px 0 6px">{n}</h2>{"".join(keyrow(a, t) for a, t in rows)}</div>'
    cells = ''.join('<div>' + ''.join(block(*g) for g in col) + '</div>' for col in cols)
    b.page(at(48, 44, 640, '<h1>The card</h1>')
           + at(560, 70, 512, '<p class="lead" style="text-align:right">Print this one.</p>')
           + at(48, 132, 1024, cells, 'display:grid;grid-template-columns:repeat(3,1fr);gap:30px'), 'orange', 'Back / The card', mark='card')

    b.page(at(48, 48, 700, '<h1 style="font-size:67px;letter-spacing:-.05em">Now go<br>make one.</h1>')
           + at(48, 300, 320, '<div class="bar">Made by</div><p style="margin-top:11px;font-size:14.5px"><b>KX</b> made ModuleDrum and this manual.</p><p style="margin-top:8px;font-size:14.5px">It is built on <b>Monomodule</b> by <b>Shnolk</b>: the engine&rsquo;s approach, the screen, the library. See monomodule.com.</p>')
           + at(400, 300, 320, '<div class="bar">Standing on</div><p style="margin-top:11px;font-size:14.5px"><b>dsp56300</b>, the emulated chip. <b>JUCE</b>, the plugin framework. <b>AsmJit</b>. The documentation of <b>MCL</b>, and <b>elektron-firmware-tool</b>.</p><p style="margin-top:8px;font-size:14.5px">Set in Archivo and Martian Mono.</p>')
           + at(752, 300, 320, '<div class="bar">Free</div><p style="margin-top:11px;font-size:14.5px">ModuleDrum is free software under the GNU Affero General Public License, version 3. Use it, study it, change it, pass it on with the same freedom.</p><p style="margin-top:8px;font-size:14.5px">github.com/K-X420/ModuleDrum</p>')
           + at(48, 560, 1024, '<p style="font-size:13px;line-height:1.5;border-top:1.5px solid;padding-top:13px">ModuleDrum is not affiliated with, endorsed by or sponsored by Elektron. &ldquo;Elektron&rdquo;, &ldquo;Machinedrum&rdquo; and &ldquo;Monomachine&rdquo; are trademarks of Elektron Music Machines MAQ AB, used here only to describe what the plugin emulates. It contains no Elektron software. Ableton and Live are trademarks of Ableton AG. Other names belong to their owners.</p>'
                '<p style="font-size:13px;line-height:1.5;margin-top:8px">The drums in this book are drawn from recordings of the plugin, and the screens are the plugin&rsquo;s own.</p>'),
           'orange full', 'ModuleDrum 1.6', mark='end')
