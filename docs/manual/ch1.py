"""Cover, contents, Start."""
import drums
from parts import CHAPTERS, EMBER, FIRE, at, blocks, key, notes, opener, table, tip, title, zone


def build(b):
    # cover: the default kit, one hit each; the tiles themselves are a beat (orange the kick's steps, black the snare's)
    kick, snare = {0, 3, 6, 10, 13}, {4, 12}
    tiles = ''
    for i in range(16):
        bg, fg = ('var(--orange)', 'var(--ink)') if i in kick else ('var(--ink)', 'var(--paper)') if i in snare else ('none', 'var(--ink)')
        tiles += (f'<div style="position:relative;background:{bg};color:{fg};border-left:1.5px solid var(--ink);border-top:{0 if i < 4 else 1.5}px solid var(--ink);padding:24px 14px 4px 14px">'
                  f'<span class="px abs" style="left:8px;top:6px">{i + 1:02d}</span>{b.drum(f"hit{i + 1:02d}", drums.bars)}</div>')
    b.page(at(360, 0, 760, tiles, 'height:760px;display:grid;grid-template-columns:repeat(4,190px);grid-template-rows:repeat(4,190px)')
           + at(32, 32, 310, '<h1 style="font-size:67px;letter-spacing:-.05em">Module<br>Drum</h1>')
           + at(34, 180, 290, '<p class="lead">Manual</p>')
           + at(34, 722, 280, '<p class="px">Version 1.6</p>'), folio=False)

    # contents
    topics = [
        ('hit01', [('Install', 'install'), ('The OS file', 'os'), ('The window', 'window'), ('Your first beat', 'beat'), ('Knobs and keys', 'knobs')]),
        ('hit02', [('The machines', 'machines'), ('Samples', 'rom'), ('Recording into it', 'ram'), ('Effects', 'fx'), ('Routing', 'routing'), ('LFO', 'lfo'), ('Master effects', 'master'), ('Mixer', 'mixer'), ('Kits and library', 'kits'), ('Sound tools', 'tools')]),
        ('hit07', [('Grid', 'grid'), ('Parameter locks', 'locks'), ('The lock lane', 'lane'), ('Accent, slide, swing', 'marks'), ('All 16 tracks', 'seq'), ('Generate', 'gen'), ('Length and speed', 'length'), ('Recording live', 'rec')]),
        ('hit10', [('Patterns', 'patterns'), ('The song page', 'song'), ('Scenes', 'scenes'), ('In your DAW', 'daw')]),
        ('hit14', [('Conditions', 'cond'), ('Timing and retrigs', 'time'), ('Trigless and sound locks', 'pool'), ('Tracks on their own', 'poly')])]
    cols = ''
    for i, (h, xs) in enumerate(topics):
        c, n = CHAPTERS[i]
        lst = ''.join(f'<a href="#p{b.no(m)}"><span>{t}</span><span>{b.no(m):02d}</span></a>' for t, m in xs)
        cols += (f'<div class="{c}"><div style="background:var(--hot);color:var(--on);padding:24px 34px 12px;position:relative"><span class="px abs" style="left:10px;top:8px">{i + 1}</span>{b.drum(h)}</div>'
                 f'<h2 style="font-size:24px;font-stretch:125%;font-weight:800;margin:13px 0 8px">{n}</h2><div class="toc small">{lst}</div></div>')
    back = ''.join(f'<a href="#p{b.no(m)}"><span>{t}</span><span>{b.no(m):02d}</span></a>' for t, m in [('MIDI', 'midi'), ('When it won&rsquo;t play', 'trouble'), ('Every knob', 'all'), ('The card', 'card')])
    b.page(at(48, 44, 900, '<h1>What&rsquo;s in here</h1>')
           + at(48, 118, 1024, cols, 'display:grid;grid-template-columns:repeat(5,1fr);gap:20px')
           + at(48, 648, 1024, f'<div class="toc small" style="display:grid;grid-template-columns:repeat(4,1fr);gap:20px">{back}</div>')
           + at(48, 688, 1024, '<p style="font-size:14px"><b>In a hurry?</b> Read chapter 1, then print the card, page ' + str(b.no('card')) + '. The rest can wait until you wonder about it.</p>'),
           chapter='ModuleDrum')

    opener(b, 0, 'hit01', 'Install it, hand it one file, make a beat. Ten minutes, most of them downloading.',
           [('Install', 'install'), ('The OS file', 'os'), ('The window', 'window'), ('Your first beat', 'beat'), ('Knobs and keys', 'knobs')])

    b.page(title('Put it where your<br>DAW can find it', 'An installer for each system, at moduledrum.com.')
           + at(48, 190, 1024, '<div style="display:grid;grid-template-columns:repeat(3,1fr);gap:30px">'
                '<div><div class="bar">Windows</div><ol style="margin-top:14px"><li>Run <b>ModuleDrum-Windows-Setup.exe</b>.</li><li>Windows warned you? <b>More info</b> &rsaquo; <b>Run anyway</b>.</li><li>Rescan plugins in your DAW.</li></ol><p class="px">Windows 10 or later, 64 bit</p></div>'
                '<div><div class="bar">Mac</div><ol style="margin-top:14px"><li>Double-click <b>ModuleDrum-macOS.pkg</b>.</li><li>macOS blocked it? System Settings &rsaquo; Privacy &amp; Security &rsaquo; <b>Open Anyway</b>.</li><li>Restart your DAW and rescan.</li></ol><p class="px">macOS 12 or later, Apple or Intel</p></div>'
                '<div><div class="bar">Linux</div><ol style="margin-top:14px"><li>Unpack <b>ModuleDrum-Linux-x64.tar.gz</b>.</li><li>Run <code>sh install.sh</code> in it.</li><li>Rescan plugins in your DAW.</li></ol><p class="px">64 bit</p></div></div>')
           + at(48, 500, 1024, blocks([
               ('What you get', 'ModuleDrum as a VST3, on a Mac also as an Audio Unit, and as an app that runs without a DAW. The installer also brings the Library app and the Monomodule plugins ModuleDrum grew out of; leave them out if you like.'),
               ('In Ableton Live', 'Settings &rsaquo; Plug-ins. Turn on <b>Use VST3 Plug-in System Folders</b>, on a Mac also <b>Use Audio Units v2</b>, then <b>Rescan</b>.'),
               ('Had Monomodule MD?', 'That was its old name. Your sets should open as before, and the installer takes the old plugin out, so your DAW won&rsquo;t see two.')])),
           'orange', 'Start / Install', mark='install')

    b.page(title('It needs<br>one more file', 'ModuleDrum is the machine without its program. The program belongs to Elektron, and they give it away.')
           + at(48, 200, 600, '<div class="bar" style="font-size:20px;padding:9px 13px 10px">Elektron_SPS1-1UW_OS1.63.syx</div>'
                '<ol style="margin-top:24px;font-size:19px;line-height:1.35"><li style="padding-bottom:20px">On <b>elektron.se</b>, find the support downloads for the <b>Machinedrum</b>. Get <b>OS 1.63</b> for the <b>UW</b>.</li><li style="padding-bottom:20px">Unzip it. Keep the .syx file somewhere it can stay.</li><li style="padding-bottom:20px">Open ModuleDrum and click <b>SELECT OS FILE</b>. Choose it.</li><li>That&rsquo;s it, for good.</li></ol>')
           + at(716, 200, 356, '<div style="background:var(--hot);padding:26px 30px">' + b.drum('m28', drums.bars) + '</div>')
           + at(48, 590, 1024, blocks([
               ('Why?', 'Nothing here imitates the Machinedrum. The plugin runs the machine&rsquo;s own program on emulated chips. No program, no sound.'),
               ('Keep the file', 'ModuleDrum reads it each time it starts and never copies it. Moved it? MENU &rsaquo; SELECT MACHINEDRUM OS FILE.'),
               ('The letters look different?', 'With the Monomachine&rsquo;s OS 1.32B file set up in Monomodule, the screen uses that machine&rsquo;s own lettering. Without it, ours.')])),
           'orange', 'Start / The OS file', mark='os')

    # the window
    spots = [((73, 6, 268, 82), 'The machine', 'What the selected track plays. Click it to pick another.'),
             ((349, 6, 482, 34), 'Kit and sound', 'A kit is all 16 sounds. Next to it, the selected track&rsquo;s own sound.'),
             ((836, 4, 426, 37), 'Tempo and menu', 'SYNC follows your DAW. MENU holds settings, songs and samples.'),
             ((349, 42, 574, 34), 'The transport', 'Play, record, choose a track and a pattern.'),
             ((1011, 42, 146, 34), 'Three views', 'GRID, SEQ and MIX: one track&rsquo;s steps, all tracks&rsquo; steps, the levels.'),
             ((73, 96, 1189, 232), 'The sound', 'Synthesis, effects, routing and an LFO. All 32 knobs belong to the selected track.'),
             ((472, 334, 391, 234), 'The master effects', 'Reverb, delay, EQ and dynamics, shared by every track.'),
             ((871, 334, 391, 234), 'Output and pattern', 'Volume, then the pattern&rsquo;s length, speed and swing on PTN.'),
             ((8, 575, 1254, 112), 'The sixteen keys', 'Tracks to play. In GRID, the same keys are steps.')]
    k = 700 / 1270
    dots = ''.join(zone(k, i + 1, *box, low=i == 4) for i, (box, _, _) in enumerate(spots)) + zone(k, 6, 73, 334, 391, 234)
    b.page(title('One window.<br>Everything is on it.')
           + at(48, 224, 700, b.fig('window', (0, 0, 1270, 689), EMBER) + dots)
           + at(788, 52, 286, notes([(n, t) for _, n, t in spots], 11))
           + at(48, 632, 700, tip('LEV,', 'the tall bar on the left, is the selected track&rsquo;s level, with its meter beside it. Lost? Rest the mouse on anything and it says what it does.')),
           'orange', 'Start / The window', mark='window')

    # the first beat
    keys = (5, 572, 1262, 113), FIRE
    steps = [('Turn the keys into steps', f'Press {key("G")}, or click GRID. The sixteen keys are now the sixteen steps of track 1, the bass drum.', b.fig('grid', (345, 38, 920, 43), FIRE), 520),
             ('Four on the floor', 'Click 1, 5, 9 and 13. Wrong one? Click it again.', b.fig('grid', *keys), 520),
             ('Press play', 'Start your DAW. Or, if it is stopped, click PLAY and ModuleDrum runs on its own clock.', b.fig('song', (345, 38, 216, 43), FIRE), 206),
             ('Add a snare', 'Click the arrow right of the track name to go to track 2. Give it 5 and 13.', b.fig('grid-sd', *keys), 520),
             ('And a hat', 'Five more clicks of the arrow: track 7. Put it on 3, 7, 11 and 15.', b.fig('grid-ch', *keys), 520)]
    rows = ''.join(f'<div style="display:grid;grid-template-columns:64px 388px 520px;gap:18px;align-items:center;height:96px;border-top:1.5px solid var(--ink)"><div class="num" style="color:var(--hot)">{i + 1}</div><div><h2>{h}</h2><p style="font-size:15px;line-height:1.35">{t}</p></div><div style="width:{w}px">{f}</div></div>'
                   for i, (h, t, f, w) in enumerate(steps))
    b.page(at(48, 48, 640, '<h1>Your first beat</h1>')
           + at(700, 78, 372, '<p class="lead" style="text-align:right">You need five minutes and no plan.</p>')
           + at(48, 150, 1024, rows)
           + at(48, 646, 1024, f'<p style="font-size:15px;border-top:1.5px solid var(--ink);padding-top:14px"><b>Now go wrong on purpose.</b> Drag across the keys to paint a whole run of steps. {key("Ctrl", "Z")} takes back anything you regret.</p>'),
           'orange', 'Start / Your first beat', mark='beat')

    # knobs and keys
    knob = b.fig('window', (74, 130, 389, 98), EMBER)
    skins = ''.join(f'<div style="background:{p};color:{i};border:1.5px solid var(--ink);padding:7px">{b.fig("window", (0, 0, 1270, 689))}</div>' for i, p in (('#131413', '#fff'), ('#fff', '#131413'), ('#ffb000', '#1d1200'), ('#1d2bff', '#f3e9ff')))
    b.page(title('Every knob works<br>the same way', 'They all go from 0 to 127, like the real machine&rsquo;s. Some show names or notes instead of numbers.')
           + at(48, 176, 500, table([
               ('Drag up, down', 'Turn it.'), ('Wheel', 'Turn it in small steps.'), ('Double-click', 'Back to where it started.'),
               ('Click the number', 'Type a value. On a list, pick from it.'), (key('Alt') + ' + turn', 'Turn the same knob on every track at once.'),
               ('Right-click a page&rsquo;s title', 'Copy, paste, clear, randomise or nudge all eight knobs.')], 170))
           + at(590, 176, 482, knob)
           + at(590, 304, 482, tip('It remembers.', 'Everything is saved with your DAW&rsquo;s project. Kits and sounds you want elsewhere go in the library, ' + b.see('kits') + '.')
                + '<div style="height:10px"></div>' + tip('On a Mac,', 'use &#8984; where a <b>click</b> says Ctrl. With letters and arrows, Ctrl works as printed.'))
           + at(48, 424, 1024, blocks([
               ('Undo has two halves', f'{key("Ctrl", "Z")} takes back steps, songs and scenes. {key("Ctrl", "Alt", "Z")} brings back the kit or sound you just replaced. {key("Ctrl", "Shift", "Z")} redoes.'),
               ('Make it bigger', 'Drag the bottom right corner, from half size to double. It opens that way next time.'),
               ('Change its colours', 'MENU &rsaquo; SKIN. Two ready-made, one faint, and CUSTOM: any ink on any paper.')]))
           + at(48, 576, 1024, skins, 'display:grid;grid-template-columns:repeat(4,1fr);gap:20px'),
           'orange', 'Start / Knobs and keys', mark='knobs')
