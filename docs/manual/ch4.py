"""Songs."""
from parts import AMBER, STRAW, SUN, at, blocks, key, notes, opener, table, tip, title, zone

KEYS, BAR = (5, 572, 1262, 113), (345, 38, 920, 43)


def build(b):
    opener(b, 3, 'hit10', 'One good bar is a loop. This is how it becomes three minutes.',
           [('Patterns', 'patterns'), ('The song page', 'song'), ('Scenes', 'scenes'), ('In your DAW', 'daw')])

    bank = ''.join(f'<div style="border:1.5px solid;padding:7px 9px;{"background:var(--hot)" if n == "A" else ""}"><b class="big">{n}</b><p class="px" style="margin-top:4px">{n}01&ndash;{n}16</p></div>' for n in 'ABCDEFGH')
    b.page(title('128 patterns', 'Eight banks, A to H, sixteen in each. The PTN box has the one you hear. The arrows go to the next; a minus after the name means it is empty.')
           + at(48, 178, 1024, bank, 'display:grid;grid-template-columns:repeat(8,1fr);gap:12px')
           + at(48, 268, 496, table([('SEQ', 'At the end of the pattern. The machine&rsquo;s way'), ('START', 'Now, from its first step'), ('JUMP', 'Now, at the same place in the bar'), ('TEMP', 'Now, for one round, then back')], 72, 14.5, 6, 'CHNG: when does the next one come in?'))
           + at(576, 268, 496, table([(key('Shift') + ' + click &gt;', 'Adds the next pattern to a chain'), (key('Shift') + ' + click &lt;', 'Takes the last one off'), ('Pick any pattern', 'Ends the chain')], 130, 14.5, 6, 'Chains: a few in a row, round and round')
                + '<p style="font-size:14px;margin-top:9px">The box shows it: CHN A01&gt;A02&gt;A03.</p>')
           + at(48, 478, 1024, blocks([
               ('A variation in two keys', f'{key("Ctrl", "Shift", "D")} clones the pattern into the next slot, with its own copy of the kit, and lines it up to play. Now ruin the copy.'),
               ('Make room', 'MENU &rsaquo; INSERT EMPTY PATTERN BEFORE or AFTER. The others move up, and songs that use them follow.'),
               ('Patterns bring kits', 'Each pattern knows its kit (PTN tab, KIT). Change pattern and the sounds change too.'),
               ('Unless you are in CLASSIC', 'OUT tab, EXT. On CLASSIC patterns play without their kits and without their locks. Nothing is lost, only ignored.'),
               ('TEMP is a fill', 'Set CHNG to TEMP, keep a wild pattern next door, and click it once. One round of chaos, then home.'),
               ('Play them from a keyboard', f'White keys can be patterns: {b.see("midi")}.')], size=14.5)),
           'yellow', 'Songs / Patterns', mark='patterns')

    k = 700 / 1190
    pts = [(2, 0, 396, 31), (692, 0, 456, 31), (2, 85, 512, 28), (560, 58, 418, 190), (996, 30, 176, 218), (4, 371, 1182, 52)]
    txt = [('The song', 'The arrows go through all 32. Click the number for the list, the name to type a new one.'),
           ('Where you are', 'Bar and beat, then how long the whole song is.'),
           ('A row', 'One pattern. REP is how many times it plays. While it plays, it counts.'),
           ('Mutes', 'Filled squares are silent for this row. Build an arrangement out of one pattern.'),
           ('When', 'How many bars the row lasts, and when it first comes in.'),
           ('The map', 'The whole song, left to right. A bracket is a loop. Click a block to go there.')]
    kinds = [('A01', 'Play a pattern'), ('LOOP', 'Go back, so many times'), ('JUMP', 'A loop to a later row: skip on'), ('HALT', 'A loop to itself: stop here'), ('END', 'The end')]
    b.page(title('Write the song<br>in rows')
           + at(48, 170, 700, '<p class="lead" style="font-size:17.5px">It plays top to bottom. Set MODE to SONG on the OUT tab, then MENU &rsaquo; EDIT SONG.</p>')
           + at(48, 232, 700, b.fig('song', (72, 96, 1190, 471), AMBER) + ''.join(zone(k, i + 1, *box, low=i == 4) for i, box in enumerate(pts)).replace('class="zone"', 'class="zone lit"'))
           + at(788, 50, 286, '<div class="lit">' + notes(txt) + '</div>')
           + at(48, 540, 1024, ''.join(f'<div style="border-top:4px solid var(--hot);padding-top:8px"><b class="big" style="font-size:16px">{a}</b><p style="font-size:14px;line-height:1.3">{t}</p></div>' for a, t in kinds), 'display:grid;grid-template-columns:repeat(5,1fr);gap:16px')
           + at(48, 622, 1024, f'<p style="font-size:14px"><b>Drag or wheel</b> any value to change it. &ensp;{key("&uarr;", "&darr;")} pick a row &ensp;{key("Enter")} start from it, or play it next &ensp;{key("Ctrl", "&darr;")} insert &ensp;{key("Ctrl", "&uarr;")} delete</p>')
           + at(48, 662, 1024, tip('TEMPO', 'on a row changes the BPM, but only when the plugin runs on its own: SYNC off, and its own PLAY. Otherwise your DAW decides.')),
           'yellow', 'Songs / The song page', mark='song')

    b.page(title('Two of everything,<br>and a fader between', f'A scene is a set of knob positions, on any tracks. Put one on each side and morph. {key("N")} opens them.', w=690)
           + at(48, 186, 1024, b.fig('scenes', BAR, AMBER) + '<div style="height:10px"></div>' + b.fig('scenes', KEYS, AMBER))
           + at(48, 362, 560, '<ol style="font-size:15.5px;line-height:1.4"><li>Press ' + key('N') + '. The keys are now sixteen empty scenes.</li><li>Click key 2 to hold it. Turn knobs on as many tracks as you like, the master effects too. Only what you touch is in the scene.</li><li>' + key('Esc') + ' lets go. Everything goes back.</li><li>' + key('Shift') + ' + click key 2: it is on side B. Leave side A empty, and A is simply your normal sound.</li><li>Drag <b>XFADE</b>, where the page dots were.</li></ol>')
           + at(660, 362, 412, table([('Click', 'Hold a scene, hear it and edit it'), (key('Alt') + ' + click', 'Put it on side A'), (key('Shift') + ' + click', 'Put it on side B'), ('Double-click a knob', 'Take it out of the scene'), (key('Del'), 'Empty the scene'), ('Right-click', 'Copy, paste, clear')], 150, 14, 5))
           + at(48, 584, 1024, blocks([
               ('One fader, whole track', 'XFADE, SCENE A and SCENE B are automation parameters. Draw one line in your DAW and the entire kit opens up.'),
               ('The classic', 'Scene 2: every filter closed, reverb sends up, the kick&rsquo;s VOL at 0. There is your breakdown.'),
               ('Not on the machine', 'Scenes are ours, after a newer Elektron idea. They are saved with your project and in the library.')], size=14.5)),
           'yellow', 'Songs / Scenes', mark='scenes')

    b.page(title('At home<br>in your DAW', 'Patterns can leave as MIDI clips, and clips can come back as patterns.')
           + at(48, 182, 496, '<div class="bar">Out</div><ol style="margin-top:13px;font-size:15px"><li>Grab the <b>PTN</b> box and drag it onto a MIDI track. The whole pattern lands as a clip.</li><li>Grab the <b>track</b> box instead for just that track.</li><li>Accents arrive as louder notes, locks as controllers.</li></ol>')
           + at(576, 182, 496, '<div class="bar">In</div><ol style="margin-top:13px;font-size:15px"><li>Drop a <b>.mid</b> clip on the window. Its notes go to the tracks they are mapped to.</li><li>Drop it <b>on a track key</b> and every note goes to that track.</li><li>Notes at velocity 112 and up become accents.</li></ol>')
           + at(48, 378, 1024, b.fig('window', BAR, STRAW))
           + at(48, 444, 1024, blocks([
               ('Who runs the show?', 'With SEQ on, your DAW&rsquo;s play button plays the pattern. Loop, jump, start in the middle: it finds the right step.'),
               ('Just the sounds, please', 'OUT tab, SEQ off. Now ModuleDrum is a sound module and your clips play it.'),
               ('Play without Play', 'When the DAW is stopped, PLAY in the plugin runs it on its own clock, at its own BPM if SYNC is off.'),
               ('Automate any knob', 'Every track parameter is in the list, with its track number first. Scenes and their fader too.'),
               ('Separate tracks', f'Sixteen outputs if you want them: {b.see("routing")}.'),
               ('Freeze, bounce, export', 'Conditions like 50% are rolled again every time. If a take is perfect, record it as audio.')], size=14.5)),
           'yellow', 'Songs / In your DAW', mark='daw')
