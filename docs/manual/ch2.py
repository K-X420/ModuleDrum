"""Sounds: the machines."""
import json

from parts import NAVY, SKY, at, blocks, key, knobs, machine_cells, opener, table, tip, title

TRX = {'BD': 'Round, deep, the one everybody knows.', 'SD': 'Two tones and a rattle.', 'XT': 'A tom that can be any tom.', 'CP': 'Many hands, a small room.', 'RS': 'Short and woody.',
       'CB': 'You know what this is for.', 'CH': 'Tight metal.', 'OH': 'The same metal, let go.', 'CY': 'The long one.', 'MA': 'Dry beans.', 'CL': 'One note, very clean.', 'XC': 'Skin under a palm.',
       'B2': 'The second kick: harder, dirtier.', 'S2': 'In the OS, never on its menu.'}
EFM = {'BD': 'A kick with an edge. MOD adds the bite.', 'SD': 'Noise and a tone in one box.', 'XT': 'From log drum to laser.', 'CP': 'Claps you can count: CLPS sets how many.', 'RS': 'Turn up SNAR and it is a snare.',
       'CB': 'Metal. FB makes it angry.', 'HH': 'A hat with a tremolo inside.', 'CY': 'Long and cold.'}
E12 = {'BD': 'SNAP and SPLN shape the hit.', 'SD': 'RING lets the shell sing.', 'HT': 'High tom.', 'LT': 'Low tom.', 'CP': 'Clap.', 'RS': 'RATL loosens it.', 'CB': 'Cowbell.', 'CH': 'Closed hat.',
       'OH': 'STOP chokes it.', 'RC': 'BELL brings the bell in.', 'CC': 'The crash.', 'BR': 'REAL: more brush.', 'TA': 'Tambourine.', 'TR': 'Triangle.', 'SH': 'SLEW shakes it back.', 'BC': 'BC: bongo to conga.'}
PI = {'BD': 'A beater, a skin, a shell. HAMR up is a softer mallet.', 'SD': 'RVOL and RDEC are the wires underneath.', 'MT': 'Tune it, size it, hit it off centre with POS.', 'ML': 'A struck piece of metal.', 'MA': 'GRNS is how many beans.',
      'RS': 'A stick across the edge.', 'RC': 'GRAB chokes the ride.', 'CC': 'GRAB chokes the crash, too.', 'HH': 'Two cymbals. CLOS is when the foot comes down.'}


def family_page(b, name, lead, cells, style, foot=''):
    b.page(title(name) + at(300, 50, 772, f'<p class="lead">{lead}</p>') + at(48, 152, 1024, cells, 'display:grid;' + style) + (at(48, 660, 1024, foot) if foot else ''),
           'blue', 'Sounds / Machines', mark=name)


def build(b):
    ms = json.loads((b.figs / 'machines.json').read_text('utf-8'))

    def family(f):
        return [m for m in ms if m['name'].startswith(f)]

    opener(b, 1, 'hit02', 'A track plays one machine. There are 137 of them, in ten families, and you can use sixteen at once.',
           [('The machines', 'machines'), ('Samples', 'rom'), ('Recording into it', 'ram'), ('Effects', 'fx'), ('Routing', 'routing'), ('LFO', 'lfo'), ('Master effects', 'master'), ('Mixer', 'mixer'), ('Kits and library', 'kits'), ('Sound tools', 'tools')])

    b.page(title('Pick a machine', 'Click the logo, top left. Ten columns, ten families. Click a name and the track becomes it.')
           + at(48, 152, 700, b.fig('machines', (72, 94, 1190, 474), SKY))
           + at(784, 152, 288, table([('<b>GND</b>', 'Plain waves and noise'), ('<b>TRX</b>', 'Analogue-style drums'), ('<b>EFM</b>', 'FM drums'), ('<b>E12</b>', 'Crunchy sampled drums'), ('<b>P-I</b>', 'Drums modelled from physics'),
                                      ('<b>INP</b>', 'Your audio, as a drum'), ('<b>ROM</b>', 'Your samples, 48 slots'), ('<b>RAM</b>', 'Record and play back'), ('<b>MID</b>', 'Plays other synths by MIDI'), ('<b>CTR</b>', 'Turns other tracks&rsquo; knobs')], 52, 13.5, 4.2))
           + at(48, 478, 1024, blocks([
               ('Why two columns say UW', 'They are ROM and RAM. The badges come out of your OS file, which is why they look like the real machine&rsquo;s.'),
               ('Up to eight knobs', 'Each machine brings its own SYNTHESIS page. EFFECTS, ROUTING and LFO stay the same whichever drum you pick.'),
               ('Hear it', f'Click a track key to play it. {key("Ctrl")} + click picks the track without a sound.')]))
           + at(48, 636, 1024, tip('Mix families.', 'A kit has room for sixteen different ideas of what a drum is.')),
           'blue', 'Sounds / Machines', mark='machines')

    family_page(b, 'TRX', 'The analogue one. Fourteen drums in the spirit of the classic rhythm boxes. If you don&rsquo;t know where to start, start here: the default kit does.',
                machine_cells(b, family('TRX'), TRX, 7), 'grid-template-columns:repeat(7,1fr);gap:20px 18px',
                '<p style="border-top:1.5px solid;padding-top:10px;font-size:14px"><b>How to read a drum.</b> Left to right is time, bottom to top is pitch, big is loud. The number is how long it rings at its default settings. Under it, its knobs.</p>')
    family_page(b, 'EFM', 'The metallic one. Every drum is a tone with a second tone bending it. MOD is how hard it bends, MFRQ how fast, MDEC for how long. Learn those three and you know the family.',
                machine_cells(b, family('EFM'), EFM, 4, 128), 'grid-template-columns:repeat(4,1fr);gap:22px 30px')
    family_page(b, 'E12', 'The sampled one. Sixteen drums with 12-bit grain. They share six knobs: PTCH, DEC, STRT (cut into the front), RTRG and RTIM (a built-in roll), BEND (swoop into the note).',
                machine_cells(b, family('E12'), E12, 8, 92, 32).replace('STRT RTRG RTIM BEND', '+ six').replace('PTCH DEC ', ''), 'grid-template-columns:repeat(8,1fr);gap:22px 16px',
                tip('Instant fill:', 'on any E12 machine, turn up RTRG and RTIM. One trig is now a roll, in time with the song.'))
    family_page(b, 'P-I', 'The physical one. There are no waves to choose: these are drums, described. Size, skin, where the stick lands, how hard. Small moves are another drum. Big ones are a drum that can&rsquo;t exist.',
                machine_cells(b, family('P-I'), PI, 5, 112, 50), 'grid-template-columns:repeat(5,1fr);gap:22px 26px')

    gnd = [('m1', 'SN', 'A sine wave. With RAMP and RDEC it falls like a kick.'), ('m2', 'NS', 'White noise and a DEC knob. Shape it on the EFFECTS page.'), ('m3', 'IM', 'One click. The shortest drum there is.'),
           ('m4', 'SW', 'Saw to triangle: SHAP.'), ('m5', 'PU', 'Square to thin pulse: WIDT.')]
    cells = ''.join(f'<div style="border-top:1.5px solid;padding-top:7px"><b class="big">{n}</b><div style="width:108px;margin:8px 0;color:var(--hot)">{b.drum(h)}</div><p style="font-size:13px;line-height:1.32">{t}</p></div>' for h, n, t in gnd)
    trio = ''.join(f'<div style="display:grid;grid-template-columns:104px 1fr;gap:16px;align-items:center"><div style="color:var(--hot)">{b.drum("fx-" + h, seconds=.6, top=2400)}</div><p style="font-size:14px;line-height:1.36"><b>{n}</b><br>{t}</p></div>' for h, n, t in
                   [('sn1', 'One sine', 'GND-SN as it comes.'), ('sn2', 'Three', 'PTC2 and PTC3 add notes above it. Chords from a drum machine.'), ('sn3', 'Detuned', 'UNIS doubles every tone, a little apart.')])
    b.page(title('GND') + at(300, 50, 772, '<p class="lead">The plain one. Bare waves with a pitch, a decay and a fall. Dull alone, perfect as bass, sub, stabs and the body under another drum.</p>')
           + at(48, 152, 1024, cells, 'display:grid;grid-template-columns:repeat(5,1fr);gap:26px')
           + at(48, 404, 1024, '<div class="bar">Four oscillators in one track</div>')
           + at(48, 452, 1024, trio, 'display:grid;grid-template-columns:repeat(3,1fr);gap:30px')
           + at(48, 596, 1024, blocks([('Ours, not Elektron&rsquo;s', 'SW, PU and the extra oscillators are new. With them at zero, GND-SN is the original, to the bit.'),
                                       ('Play it in tune', f'MENU &rsaquo; TONAL shows the pitch knob as notes. More on {b.see("tools")}.')], 2)),
           'blue', 'Sounds / Machines', mark='GND')

    b.page(title('Your own samples', 'Drop an audio file on a track key. That is the whole procedure.')
           + at(48, 150, 640, b.fig('samples', (72, 94, 1190, 474), NAVY))
           + at(724, 150, 348, knobs([('PTCH', 'Two octaves up or down'), ('DEC', 'Fade. At 127 a loop never stops'), ('HOLD', 'How long before it fades'), ('BRR', 'Fewer bits, more dirt'), ('STRT', 'Where it starts'), ('END', 'Where it ends. Below STRT: backwards'), ('RTRG', 'How many repeats'), ('RTIM', 'Time between them')], head='ROM: the knobs'))
           + at(48, 434, 1024, blocks([
               ('48 slots', f'MENU &rsaquo; SAMPLES. {key("Enter")} renames, {key("Del")} clears. A dropped file takes the first free slot. On a ROM track it replaces that track&rsquo;s sample.'),
               ('About 32 seconds in all', 'The memory is the real machine&rsquo;s, shared by every slot. MEMORY in the title shows how much is used. Short is in style.'),
               ('Loops like slots 25 to 48', 'There STRT and END move evenly, so it is easy to land on a beat. In 1 to 24 they are finer near the start.'),
               ('Freeze a track', 'RESAMPLE renders the selected track&rsquo;s sound into the selected slot. Pitch it, reverse it, do it again.'),
               ('Chop it', f'Put trigs on a ROM track and lock STRT on each ({b.see("locks")}). One break, any order.'),
               ('Several at once', 'Drop a handful of files: the first goes to the track under the mouse, the rest fill the free slots.')])),
           'blue', 'Sounds / Samples', mark='rom')

    b.page(title('Record yourself<br>playing', 'RAM machines sample the beat while it runs, then play it back over itself. One machine records, another plays.')
           + at(48, 196, 560, '<ol style="font-size:16px;line-height:1.4"><li>Make a one-bar beat. Leave tracks 15 and 16 free.</li><li>Set track 15 to <b>RAM-R1</b>, the recorder. MLEV at 0 takes the main mix as it is, ILEV all the way down leaves the input out. LEN 64 is one bar.</li>'
                '<li>Put one trig on its step 1. Press play and let it pass once. Then <b>take the trig off</b>, or it records again every bar.</li><li>Set track 16 to <b>RAM-P1</b>, the player. Give it a trig on step 5. Your bar comes back late, on top of itself.</li><li>Lock STRT and PTCH on a few more trigs. Now it is yours.</li></ol>')
           + at(660, 196, 412, knobs([('MLEV', 'How much of the main mix goes in'), ('MBAL', 'Its left and right, recorded in mono'), ('ILEV', 'How much of the plugin&rsquo;s input'), ('IBAL', 'Its left and right'), ('CUE1', 'Hear what comes in. Mind the feedback'), ('CUE2', 'Hear what would be recorded'), ('LEN', 'Length: 64 a bar, 127 two'), ('RATE', 'Lower is rougher, and saves memory')], head='RAM-R: the recorder'))
           + at(48, 560, 1024, blocks([
               ('Four of each', 'R1 to R4 record. P1 to P4 play the one with the same number, with the same knobs as ROM 25 to 48.'),
               ('It forgets', 'A recording is not a sample yet. To keep one: MENU &rsaquo; SAMPLES, pick a slot, click <b>RAM1 &gt;</b>.'),
               ('Outside sound', 'ILEV listens to the plugin&rsquo;s side-chain input. Route a synth there and cut it up in time.')])),
           'blue', 'Sounds / Recording into it', mark='ram')

    b.page(title('The odd ones', 'Three families that make no drum of their own. They listen, they send, they turn knobs.')
           + at(48, 152, 320, knobs([('GA GB', 'A gate on the left (A) or right (B) input. Only loud things get through'), ('FA FB', 'The input opens a filter as it gets louder'), ('EA EB', 'The input played by trigs, with its own envelopes: a held chord becomes a stab')], first=62, head='INP &nbsp;the outside, as a drum')
                + '<p style="margin-top:14px;font-size:14px">They hear the plugin&rsquo;s <b>side-chain</b> input. GA, GB, FA and FB need one trig to wake up, then they stay open.</p>')
           + at(400, 152, 320, knobs([('NOTE', 'The note each trig sends'), ('N2 N3', 'Two more, counted from it: a chord'), ('LEN', 'How long it holds'), ('VEL', 'How hard'), ('PB MW', 'Bend, mod wheel'), ('AT', 'Aftertouch'), ('CC1-6', 'Six controllers: D picks the number, V the value'), ('PCHG', 'A program change')], first=62, head='MID &nbsp;a track for other synths')
                + '<p style="margin-top:14px;font-size:14px">MID-01 sends on channel 1, and so on up to 16. Lock NOTE on each step and you have a bass sequencer.</p>')
           + at(752, 152, 320, knobs([('AL', 'Turns one knob on all 16 tracks'), ('8P', 'Eight knobs from any tracks, on one page'), ('RE', 'The master delay'), ('GB', 'The master reverb'), ('EQ', 'The master EQ'), ('DX', 'The master dynamics')], first=62, head='CTR &nbsp;hands on the knobs')
                + '<p style="margin-top:14px;font-size:14px">A trig on a CTR track makes no sound, but its locks count. This is how the reverb opens on one snare and closes on the next.</p>')
           + at(48, 624, 1024, tip('Try this.', 'Put CTR-RE on a spare track. One trig on step 13 with FB locked high, one on step 1 with it low. Now only the end of each bar echoes.')),
           'blue', 'Sounds / Machines', mark='odd')
