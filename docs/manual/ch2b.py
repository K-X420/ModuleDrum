"""Sounds: effects, routing, LFO, master, mixer, kits, tools."""
import math

from parts import COBALT, NAVY, SKY, at, blocks, key, knobs, table, tip, title


def shape(f):
    """An LFO shape as sixteen bars round a middle line."""
    d = ''
    for i in range(16):
        v = f((i + .5) / 16)
        y0, y1 = 40, 40 - v * 36
        d += f'M{i * 10} {min(y0, y1) - 1:.1f}h8.4v{abs(y1 - y0) + 2:.1f}h-8.4z'
    return f'<svg class="sound" viewBox="0 0 160 80"><path fill="currentColor" d="{d}"/></svg>'


RND = [.5, -.8, .2, .9, -.3, -.6, .7, -.1, .4, -.9, .1, .8, -.5, .3, -.2, .6]
SHAPES = [('TRI', lambda x: 4 * x if x < .25 else 2 - 4 * x if x < .75 else 4 * x - 4), ('SAW', lambda x: 1 - 4 * x if x < .5 else 3 - 4 * x), ('SQR', lambda x: 1 if x < .5 else -1),
          ('LIN', lambda x: 1 - x), ('EXP', lambda x: math.exp(-4.5 * x)), ('RND', lambda x: RND[int(x * 16)]), ('RLIN', lambda x: x), ('REXP', lambda x: 1 - math.exp(-4.5 * x)),
          ('SINE', lambda x: math.sin(2 * math.pi * x)), ('STEP', lambda x: -1 + 2 * int(x * 8) / 7), ('NTCH', lambda x: -1 + abs(x - .125) * 16 if x < .25 else 1)]


def build(b):
    fx = [('plain', 'As it is', 'TRX-SD'), ('amd', 'Tremolo', 'AMD 127<br>AMF 60'), ('eq', 'EQ', 'EQF 70<br>EQG +63'), ('lp', 'Low pass', 'FLTF 0<br>FLTW 45'), ('hp', 'High pass', 'FLTF 90'),
          ('bp', 'Band', 'FLTF 60<br>FLTW 12<br>FLTQ 60'), ('srr', 'Sample rate', 'SRR 105'), ('dist', 'Distortion', 'DIST 110')]
    cells = ''.join(f'<div style="border-top:1.5px solid;padding-top:7px"><h2 style="font-size:15px">{n}</h2><div style="margin:8px 0;color:var(--hot)">{b.drum("fx-" + h, seconds=.22)}</div><p class="px" style="font-size:8.5px">{t}</p></div>' for h, n, t in fx)
    b.page(title('One snare,<br>eight ways', 'Each track has its own effects. The same snare, recorded with the numbers underneath:')
           + at(48, 178, 1024, cells, 'display:grid;grid-template-columns:repeat(8,1fr);gap:16px')
           + at(48, 404, 496, knobs([('AMD', 'Tremolo depth'), ('AMF', 'Its speed. Fast enough, it becomes a tone'), ('EQF', 'The frequency to boost or cut'), ('EQG', 'How much. The middle is nothing')], head='EFFECTS, top row'))
           + at(576, 404, 496, knobs([('FLTF', 'Where the filter starts: turn up to lose the lows'), ('FLTW', 'How wide it is: turn down to lose the highs'), ('FLTQ', 'How much it rings at the edges'), ('SRR', 'A lower sample rate. Gravel')], head='EFFECTS, bottom row'))
           + at(48, 590, 1024, blocks([
               ('The filter is a window', 'FLTF is its left edge, FLTW its width. Wide open is 0 and 127. FLTF alone is a high pass. FLTW alone is a low pass. Both together, a band.'),
               ('Where is the distortion?', f'One page on: DIST sits on ROUTING, after these effects. See {b.see("routing")}.')], 2)),
           'blue', 'Sounds / Effects', mark='fx')

    b.page(title('Where the<br>sound goes', 'ROUTING is each track&rsquo;s way out, and two ways for tracks to play with each other.')
           + at(48, 178, 496, knobs([('DIST', 'Distortion, after the effects'), ('VOL', 'The track&rsquo;s volume, made to be locked and modulated'), ('PAN', 'Left to right'), ('DEL', 'How much goes to the delay'), ('REV', 'How much goes to the reverb'), ('OUT', 'MAIN, or a single output A to F'), ('TRGG', 'Trig group: play this track, and that one plays too'), ('MUTG', 'Mute group: play this track, and that one stops')], head='ROUTING', pad=5.4))
           + at(588, 178, 484, b.fig('window', (870, 96, 393, 232), COBALT))
           + at(48, 484, 1024, blocks([
               ('The oldest trick', 'On the closed hat, set MUTG to the open hat&rsquo;s track. The closed one now cuts the open one off, like a foot on the pedal.'),
               ('Layer a kick', 'Set the kick&rsquo;s TRGG to a GND-SN track. One trig, two sounds: the click from one, the weight from the other.'),
               ('VOL or LEV?', 'LEV, the tall bar, is for mixing. VOL is for playing: locks, accents and LFOs move it.'),
               ('Leave the mix', 'A track on OUT A to F skips the delay, the reverb, the EQ and the dynamics. PAN does nothing there.'),
               ('More outputs', 'MENU &rsaquo; PLUGIN OUTPUTS. HARDWARE is three pairs, like the machine. PER TRACK gives each track its own.'),
               ('In your DAW', 'The extra outputs have to be switched on there too. In Ableton Live, an audio track can take its input from ModuleDrum.')], size=14.5)),
           'blue', 'Sounds / Routing', mark='routing')

    cells = ''.join(f'<div><div style="color:var(--hot)">{shape(f)}</div><p class="px" style="margin-top:3px">{n}</p></div>' for n, f in SHAPES)
    b.page(title('Let something else<br>turn the knob', 'Each track has an LFO: a repeating movement. Point it at a knob and that knob moves by itself, in time.')
           + at(48, 182, 1024, cells, 'display:grid;grid-template-columns:repeat(11,1fr);gap:14px')
           + at(48, 270, 496, knobs([('TRK', 'The track it moves. Any of the 16'), ('PARAM', 'The knob it moves. Even another LFO&rsquo;s'), ('SHP1', 'Its shape. LIN and EXP fall once from each trig'), ('SHP2', 'A second shape, upside down'), ('MIX', 'From one shape to the other'), ('TYPE', 'FREE runs on. TRIG starts over at each trig. HOLD takes a value at each trig and keeps it'), ('SPD', 'Speed, tied to the tempo'), ('DEP', 'How far the knob moves')], head='LFO', pad=5))
           + at(588, 270, 484, b.fig('window', (72, 334, 393, 234), NAVY))
           + at(48, 594, 1024, blocks([
               ('Slower than slow', f'{key("Shift")} + wheel on SPD divides it, down to 1/128. Its label changes: S/2, S/4 and on.'),
               ('Human hats', 'HOLD, with RND, on VOL. Every hit lands at a different level.'),
               ('Five new shapes', 'RLIN, REXP, SINE, STEP and NTCH are ours. The first six are the machine&rsquo;s.')])),
           'blue', 'Sounds / LFO', mark='lfo')

    b.page(title('Four effects<br>for everybody', 'One delay, one reverb, one EQ, one compressor, at the end of the main mix. They belong to the kit.')
           + at(48, 178, 1024, '<div style="display:grid;grid-template-columns:repeat(2,1fr);gap:18px 32px">'
                + f'<div>{knobs([("TIME", "In 128ths of a note: 8 is a 16th, 24 a dotted 8th, 32 a beat"), ("MOD MFRQ", "Wobble: how deep, how fast"), ("FB", "Feedback. Above 63 it grows by itself"), ("FLTF FLTW", "The filter window, inside the loop"), ("MONO", "Low: ping-pong. Middle: mono. High: as it came"), ("LEV", "How loud it comes back")], 13, 86, 3.6, "DEL &nbsp;the delay")}</div>'
                + f'<div>{knobs([("DVOL", "Sends the delay into the reverb too"), ("PRED", "A gap before it starts"), ("DEC DAMP", "How long, and how soon the highs die"), ("HP LP", "Trims the lows, the highs"), ("GATE", "Cuts the tail. 127 leaves it alone"), ("LEV", "How loud it comes back")], 13, 86, 3.6, "REV &nbsp;the reverb")}</div>'
                + f'<div>{knobs([("LF LG", "The lows: where, how much"), ("HF HG", "The highs: where, how much"), ("PF PG PQ", "One band anywhere: where, how much, how narrow"), ("GAIN", "The level after it")], 13, 86, 3.6, "EQ")}</div>'
                + f'<div>{knobs([("ATCK REL", "How fast it grabs, how fast it lets go"), ("TRHD RTIO", "From what level, how hard"), ("KNEE HP", "A softer start. Ignore the bass"), ("OUTG MIX", "Make up the level. MIX at 127 is no compressor")], 13, 86, 3.6, "DYN &nbsp;the compressor")}</div></div>')
           + at(48, 622, 496, tip('Nothing happens?', 'The delay and reverb hear only what tracks send them. Turn up DEL or REV on the ROUTING page.'))
           + at(576, 622, 496, tip('The eighties.', 'Send the snare to the reverb, DEC long, GATE low. You have heard this record.')),
           'blue', 'Sounds / Master effects', mark='master')

    b.page(title('Sixteen faders', f'Press {key("M")}, or click MIX.')
           + at(48, 140, 700, b.fig('mixer', (72, 94, 1190, 474), COBALT))
           + at(788, 140, 284, table([('Drag a fader', 'The track&rsquo;s LEV'), ('The bar above it', 'Its PAN'), ('Double-click', 'Back to normal'), ('<b>M</b>', 'Mute'), ('<b>S</b>', 'Solo'), (key('Shift') + ' + M or S', 'Only this track'), ('Click a name', 'Select the track'), ('Hold ' + key('Alt'), 'See the mute groups'), (key('Alt') + ' + click M', 'Change one')], 130, 13.5, 5))
           + at(48, 462, 1024, blocks([
               ('Mute like an instrument', f'On the track keys, {key("Shift")} + click several Ms. Nothing happens until you let go of {key("Shift")}. Then they all flip together, when you say so.'),
               ('Mutes let things ring', 'A muted track stops getting trigs. Whatever is already sounding finishes on its own.'),
               ('Automate it', 'Levels, pans and mutes are in your DAW&rsquo;s automation list, named by track.')]))
           + at(48, 640, 1024, tip('A way to mix a kit:', 'pull everything down. Bring up the kick until it feels right, and leave it. Then one track at a time, only as loud as it needs to be.')),
           'blue', 'Sounds / Mixer', mark='mixer')

    b.page(title('Kits are sets<br>of sixteen', 'A kit is every sound, every effect and the master section. A sound is one track of it. The library keeps both, and never overwrites.')
           + at(48, 186, 640, b.fig('library', (72, 94, 1190, 474), SKY))
           + at(724, 186, 348, table([('The arrows', 'The kit or sound before, after'), (key('&uarr;', '&darr;'), 'The same, from the keyboard'), ('Click its name', 'The list'), ('The disk', 'Save under a new name'), ('The four squares', 'The library'), ('<b>L</b> on a key', 'Keep that track when a kit loads'), (key('Ctrl', 'R'), 'The saved kit again'), (key('Ctrl', 'Alt', 'Z'), 'The kit you had before')], 128, 13.5, 4.6))
           + at(48, 470, 1024, blocks([
               ('Got a Machinedrum backup?', 'Drop its .syx file on the window. Its kits, patterns and songs go into the library as a project. A kit brings its patterns along.'),
               ('Hear it first', 'The play symbol in the library auditions a sound, a kit or a pattern without loading it.'),
               ('Find it again', 'Type in the library to search. Right-click something in a list to mark a favourite.'),
               ('One sound from a kit', 'Drag a sound from the library onto any track key.'),
               ('Keep your patterns', 'MENU &rsaquo; SAVE PATTERNS + SONGS TO LIBRARY. Each save is a new version of the project.'),
               ('The Library app', 'The same library on its own: browse projects, rearrange kits, export a .syx for a real machine.')], size=14.5)),
           'blue', 'Sounds / Kits and library', mark='kits')

    b.page(title('Stuck?<br>Roll the dice', 'Tools for the moment a sound is fine, but only fine.')
           + at(48, 176, 1024, blocks([
               (f'Mutate &nbsp;{key("U")}', f'Moves every SYNTHESIS knob a fifth of the way to somewhere random. Press it again for another try from the same start. {key("Shift", "U")} takes the effects along.'),
               ('Randomise a page', 'Right-click a page&rsquo;s title. RANDOMISE goes all the way, NUDGE a few steps on each knob.'),
               ('Go back', f'{key("Ctrl", "Alt", "Z")}. That is why you can be brave with the other two.'),
               ('Copy a machine', f'{key("Ctrl", "Shift", "C")} and {key("Ctrl", "Shift", "V")}: the track&rsquo;s whole sound, onto another track. {key("Ctrl", "Shift", "Del")} clears it.'),
               ('Swap two tracks', f'{key("Ctrl", "Alt", "&larr;")} or {key("&rarr;")}. The sound moves with its steps, its locks, and everything that was aimed at it.'),
               ('Start clean', 'MENU &rsaquo; INIT KIT.')]))
           + at(48, 442, 1024, '<div class="bar">TONAL: pitch as notes</div>')
           + at(48, 490, 496, '<p class="lead" style="font-size:17px">A drum machine counts pitch from 0 to 127. MENU &rsaquo; TONAL shows the note each number really plays on that machine, so a tom can join the bass line. Click the value to pick from a list.</p>')
           + at(576, 490, 496, '<p>The notes were worked out from the machine&rsquo;s own pitch tables. A <b>+</b> means a quarter tone above.</p><p style="margin-top:8px">It works where there is a clear note: GND-SN and the pitched drums of TRX, EFM, E12 and P-I. It changes nothing in the sound, only what you read.</p>')
           + at(48, 640, 1024, tip('Try this.', 'TRX-XT, TONAL on, DEC up. Lock a different note on every step. That is a bass line with a drum&rsquo;s attack.')),
           'blue', 'Sounds / Sound tools', mark='tools')
