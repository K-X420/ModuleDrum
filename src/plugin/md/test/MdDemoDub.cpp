// md-plugintest MD_DEMO=dub <os.syx> <out.wav>: the second demo video, dub techno (120 BPM, 28 bars) played as a SONG:
// chords into the delay, a beat from GENERATE, swing and slides in the SEQ view, the mixer, the LFO shapes and the
// scenes. What happens on screen is done with real mouse and key events (MdHands.h), so it runs the same code a hand
// does. The switches are the SEQ demo's (MdDemoSeq.cpp): MD_REEL_ENCODE, MD_REEL_FRAMES, MD_REEL_EVERY, MD_REEL_SOLO,
// MD_REEL_SET, MD_REEL_UNTIL, MD_REEL_TALL; and MD_DUB_REOPEN: at the end the set is saved, opened in another instance and played
// again (two renders in <out>.a.wav and <out>.b.wav, to compare).
#include <cmath>
#include <cstdio>
#include <cstring>
#include <juce_audio_formats/juce_audio_formats.h>
#include "MdProcessor.h"
#include "MdEditor.h"
#include "MdHands.h"
#include "MdTests.h"
#include "MdDemoTall.h"
#include "one/Lcd.h"
#include "one/RomArt.h"
#include "Skin.h"
#if defined(_WIN32)
#define MD_POPEN(c) _popen(c, "wb")
#define MD_PCLOSE _pclose
#else
#define MD_POPEN(c) popen(c, "w")
#define MD_PCLOSE pclose
#endif

namespace mnm::plugin::md::test {

namespace {
namespace dd = mnm::mddump;
enum { PTCH = 0, DEC = 1, AMD = 8, AMF, EQF, EQG, FLTF, FLTW, FLTQ, SRR, DIST, VOL, PAN, DEL, REV, LSPD, LDEP, LMIX };
enum { KICK = 0, CHORD, PAD, BASS, HAT, OPEN, SHAKER, CLAP, RIM, CLAVE, CRACKLE, WASH, TOM, RIDE, PERC, STAB };
enum { RND = 5, RLIN = 6, REXP, SINE, STEP, NOTCH };

int ratio(int a, int b)
{
    for (int c = 1; c < dd::kConditions; ++c) { int x = 0, y = 0; if (dd::conditionRatio(c, x, y) && x == a && y == b) return c; }
    return 0;
}

struct Voice { int t, id, level; std::vector<std::pair<int, int>> p; std::vector<int> lfo; };   // lfo: dest track, param, shape 1, shape 2, type

dd::Kit demoKit(const dd::Kit& base, const MachineKnobInfo& ki)
{
    const std::vector<Voice> voices = {
        {KICK, 16, 64, {{PTCH, 34}, {DEC, 58}, {2, 40}, {3, 26}, {5, 6}, {VOL, 122}, {EQF, 24}, {EQG, 84}}, {}},
        {CHORD, 1, 102, {{PTCH, 32}, {DEC, 84}, {4, 70}, {5, 78}, {6, 84}, {7, 16}, {FLTF, 22}, {FLTW, 52}, {FLTQ, 40}, {DEL, 92}, {REV, 46}, {VOL, 124}, {LSPD, 2}, {LDEP, 26}}, {CHORD, FLTW, SINE, SINE, 0}},
        {PAD, 5, 64, {{PTCH, 32}, {DEC, 122}, {4, 40}, {5, 70}, {6, 78}, {7, 34}, {FLTF, 34}, {FLTW, 46}, {REV, 70}, {DEL, 24}, {PAN, 78}, {LSPD, 1}, {LDEP, 40}}, {PAD, 4, NOTCH, SINE, 0}},
        {BASS, 4, 70, {{PTCH, 0}, {DEC, 108}, {4, 100}, {EQF, 26}, {EQG, 104}, {FLTW, 90}, {VOL, 124}}, {}},
        {HAT, 22, 78, {{1, 24}, {PAN, 72}, {REV, 8}}, {}},
        {OPEN, 23, 74, {{1, 44}, {PAN, 58}, {REV, 16}, {LSPD, 4}, {LDEP, 16}}, {OPEN, 1, RLIN, RLIN, 1}},
        {SHAKER, 62, 50, {{1, 66}, {PAN, 88}}, {}},
        {CLAP, 19, 72, {{REV, 70}, {DEL, 20}, {VOL, 118}}, {}},
        {RIM, 20, 66, {{1, 30}, {PAN, 34}, {DEL, 84}, {REV, 30}}, {}},
        {CLAVE, 26, 56, {{PTCH, 50}, {1, 22}, {PAN, 98}, {DEL, 50}, {REV, 24}}, {}},
        {CRACKLE, 3, 40, {{FLTF, 70}, {PAN, 64}, {REV, 10}, {LSPD, 64}, {LDEP, 60}}, {CRACKLE, PAN, RND, RND, 0}},
        {WASH, 2, 40, {{0, 127}, {FLTF, 40}, {FLTW, 22}, {FLTQ, 30}, {REV, 60}, {LSPD, 1}, {LDEP, 30}}, {WASH, FLTF, SINE, SINE, 0}},
        {TOM, 34, 56, {{PTCH, 34}, {DEC, 50}, {REV, 44}, {DEL, 30}, {PAN, 50}}, {}},
        {RIDE, 57, 54, {{1, 70}, {PAN, 44}, {REV, 18}}, {}},
        {PERC, 27, 48, {{PTCH, 50}, {1, 40}, {PAN, 92}, {DEL, 56}}, {}},
        {STAB, 1, 88, {{PTCH, 48}, {DEC, 76}, {4, 70}, {5, 78}, {FLTF, 60}, {FLTW, 60}, {DEL, 100}, {REV, 80}, {PAN, 30}}, {}},
    };
    dd::Kit k = base;
    for (const auto& v : voices) {
        k.models[v.t] = uint32_t(v.id);
        for (int q = 0; q < 8; ++q) k.params[v.t][q] = ki.known[size_t(v.id)] ? ki.defaults[size_t(v.id)][size_t(q)] : uint8_t(64);
        for (int q = 8; q < 24; ++q) k.params[v.t][q] = base.params[0][q];
        k.params[v.t][PAN] = 64; k.params[v.t][DEL] = 0; k.params[v.t][REV] = 0; k.params[v.t][VOL] = 110; k.params[v.t][DIST] = 0;
        k.params[v.t][LDEP] = 0; k.params[v.t][LMIX] = 0;
        std::memset(k.lfos[v.t], 0, 36);
        k.lfos[v.t][0] = uint8_t(v.t);
        for (size_t i = 0; i < v.lfo.size() && i < 5; ++i) k.lfos[v.t][i] = uint8_t(v.lfo[i]);
        for (const auto& [q, val] : v.p) k.params[v.t][q] = uint8_t(val);
        k.levels[v.t] = uint8_t(v.level);
        k.trigGroups[v.t] = k.muteGroups[v.t] = kGroupOff;
    }
    k.muteGroups[HAT] = OPEN;
    k.delay[0] = 24; k.delay[1] = 12; k.delay[2] = 20; k.delay[3] = 56; k.delay[4] = 24; k.delay[5] = 70;   // TIME MOD MFRQ FB FLTF FLTW
    k.reverb[0] = 40; k.reverb[2] = 92; k.reverb[3] = 80;   // DVOL (the delay into the reverb), DEC, DAMP
    k.position = 0;
    return k;
}

void put(dd::Pattern& x, int t, int s) { x.trigs[t] |= 1ull << s; x.lockTrigs[t] &= ~(1ull << s); }
void wipe(dd::Pattern& x, int t) { for (int s = 0; s < 64; ++s) { x.trigs[t] &= ~(1ull << s); x.lockTrigs[t] &= ~(1ull << s); x.clearStepLocks(t, s); x.clearStepExtras(t, s); } }

dd::Pattern blank(int position, int length)
{
    dd::Pattern x;
    x.position = position; x.length = uint8_t(length); x.scale = uint8_t(length / 16 - 1); x.extended = length > 32; x.kit = 0;
    x.accentEditAll = x.slideEditAll = 0; x.swingEditAll = 1;
    x.swing = 0xAAAAAAAAAAAAAAAAull;
    x.swingAmount = uint32_t(7 * 16384 / 50);   // 57%
    x.accentAmount = 40;
    for (auto& row : x.locks) std::memset(row, 0xFF, sizeof(row));
    return x;
}

// the whole groove over `bars` bars: the song's rows mute what a part leaves out
void groove(dd::Pattern& x, int bars)
{
    for (int b = 0; b < bars; ++b) {
        const int o = 16 * b;
        for (int s : {0, 4, 8, 12}) put(x, KICK, o + s);
        for (int s : {3, 10}) put(x, CHORD, o + s);
        if (b % 4 == 2) { x.setLock(CHORD, PTCH, o + 10, 36); x.setLock(CHORD, 4, o + 10, 72); x.setLock(CHORD, 6, o + 10, 82); }   // to A flat
        if (b % 4 == 3) { put(x, CHORD, o + 14); x.setLock(CHORD, DEC, o + 14, 98); x.setLock(CHORD, DEL, o + 14, 127); }
        // the bass: off the kick, one note bent on a trigless lock, a slide into the next bar
        for (int s : {2, 6, 11}) { put(x, BASS, o + s); }
        x.setLock(BASS, PTCH, o + 11, 4);
        if (b % 2) { x.lockTrigs[BASS] |= 1ull << (o + 13); x.setLock(BASS, PTCH, o + 13, 8); put(x, BASS, o + 14); x.setLock(BASS, PTCH, o + 14, 12); x.slidePerTrack[BASS] |= 1ull << (o + 14); x.setLock(BASS, PTCH, o + 2, 0); }
        for (int s : {2, 6, 10, 14}) { put(x, OPEN, o + s); }
        for (int s = 0; s < 16; ++s) { put(x, SHAKER, o + s); if (s % 4 == 2) x.accentPerTrack[SHAKER] |= 1ull << (o + s); }
        for (int s : {4, 12}) put(x, CLAP, o + s);
        for (int s : {7, 15}) put(x, RIM, o + s);
        x.cond[RIM][o + 15] = uint8_t(14);   // 75%
        for (int s : {1, 5, 8, 11}) put(x, PERC, o + s);
    }
    put(x, WASH, 0); put(x, PAD, 0); if (bars > 2) put(x, PAD, 32);
    for (int s = 0; s < 16; ++s) put(x, CRACKLE, s);
    x.trackLen[CRACKLE] = 16; x.trackDir[CRACKLE] = dd::kDirRandom; x.trackSpeed[CRACKLE] = 1; x.trackCond[CRACKLE] = 6;   // 13%, at 2X
    x.trackLen[PERC] = 12; x.trackDir[PERC] = dd::kDirPingPong; x.trackCond[PERC] = 13;                                  // 67%
    for (int s : {1, 8}) x.soundLock[PERC][s] = uint8_t(s == 1 ? 1 : 2);
    // hats and the clave as GENERATE makes them
    auto euclid = [&](int t, int p1, int p2, int r2, int op) { dd::Pattern::Euclid e; e.pulses1 = uint8_t(p1); e.pulses2 = uint8_t(p2); e.rot2 = uint8_t(r2); e.op = uint8_t(op); x.euclid[t] = e; x.trigs[t] = dd::euclidSteps(e, x.length); };
    euclid(HAT, 7, 0, 0, 0);
    euclid(CLAVE, 5, 3, 0, 2);
    for (int s = 0; s < x.length; ++s) if (s % 4 == 2 && ((x.trigs[HAT] >> s) & 1)) x.accentPerTrack[HAT] |= 1ull << s;
}

void label(juce::Graphics& g, const juce::String& s, const mnm::uispec::Font& f, int scale, int x, int y)
{
    one::LcdCanvas c(one::LcdCanvas::textWidth(f, s.toRawUTF8()) + 2, f.h + 2);
    c.text(f, s.toRawUTF8(), 1, 1, true);
    c.draw(g, x, y, scale);
}

struct Section { double bar; const char* title; const char* line; juce::uint32 ink, paper; };
const Section kSections[] = {
    {0,  "DUB CHORDS",   "GND-SN: FOUR SINES INTO THE DELAY",            0xffbfe3d0, 0xff0f2a2a},
    {4,  "GENERATE",     "PRESS A NUMBER: THAT MANY HITS / XOR A SECOND", 0xff0f2a2a, 0xffe8b04a},
    {8,  "PAINT + SLIDE", "SWING / SLIDES / TRIGLESS LOCKS",              0xff102038, 0xff9cc9e8},
    {12, "MIX IT LIVE",  "FADERS / PANS / MUTES",                        0xfff0e6d8, 0xff7a2e2e},
    {16, "SWEEP",        "NEW LFO SHAPES / SCENE CROSSFADER",            0xffe6c8ff, 0xff241238},
    {20, "SONG MODE",    "A MAP / BARS / TIMES / NAMES",       0xff14261a, 0xff8fd18f},
    {24, "DEEP",         "EVERY SOUND FROM MODULEDRUM",                  0xffd7dde6, 0xff10141c},
};
constexpr int kSectionCount = int(sizeof(kSections) / sizeof(kSections[0]));
}

int mdDemoDub(TestEnv& env)
{
    const double rate = 44100.0, bpm = 120.0, B = 16.0;
    const int block = 245, fps = 30, blocksPerFrame = int(rate / fps) / block, bars = 28;
    struct Head : juce::AudioPlayHead {
        double ppq = 0, bpm = 120; bool playing = true;
        juce::Optional<PositionInfo> getPosition() const override { PositionInfo q; q.setPpqPosition(ppq); q.setBpm(bpm); q.setIsPlaying(playing); return q; }
    } head;
    auto pHeap = std::make_unique<MdProcessor>();
    auto& p = *pHeap;
    p.setFirmwarePath(juce::String(env.argv[1]), false);
    if (!p.engineReady()) { std::printf("no OS\n"); return 1; }
    p.setPlayHead(&head);
    p.setPlayConfigDetails(0, 2, rate, block);
    p.prepareToPlay(rate, block);

    auto kit = demoKit(p.captureMdKit(), p.knobInfo());
    if (const char* tune = std::getenv("MD_REEL_SET"))
        for (const auto& item : juce::StringArray::fromTokens(tune, ",", "")) {
            const auto v = juce::StringArray::fromTokens(item, ":", "");
            if (v.size() == 3 && v[0].getIntValue() >= 16) (v[0].getIntValue() == 16 ? kit.delay : kit.reverb)[v[1].getIntValue() & 7] = uint8_t(v[2].getIntValue());   // 16: the delay, 17: the reverb
            else if (v.size() == 3) { const int t = v[0].getIntValue() & 15, q = v[1].getIntValue(); (q == 24 ? kit.levels[t] : kit.params[t][juce::jlimit(0, 23, q)]) = uint8_t(v[2].getIntValue()); }
        }
    if (const char* solo = std::getenv("MD_REEL_SOLO")) for (int t = 0; t < 16; ++t) if (t != std::atoi(solo)) kit.levels[t] = 0;

    dd::Dump d;
    d.kits.push_back(kit);
    auto mask = [](std::initializer_list<int> on) { uint16_t m = 0xFFFF; for (int t : on) m &= uint16_t(~(1u << t)); return m; };   // everything muted but these
    {
        auto a1 = blank(0, 64); groove(a1, 4); d.patterns.push_back(a1);
        auto a2 = blank(1, 16); groove(a2, 1); for (int t : {KICK, HAT, CLAVE}) { wipe(a2, t); a2.euclid[t] = {}; } d.patterns.push_back(a2);   // (these three are made live)
        auto a3 = blank(2, 16); groove(a3, 1); for (int t : {CLAP, RIM, TOM, OPEN}) wipe(a3, t); d.patterns.push_back(a3);                        // (and these painted)
        auto a4 = blank(3, 64); groove(a4, 4); d.patterns.push_back(a4);
        auto a5 = blank(4, 64); groove(a5, 4); for (int s : {0, 22, 44}) { put(a5, STAB, s); a5.setLock(STAB, PTCH, s, s == 22 ? 52 : s == 44 ? 60 : 48); } d.patterns.push_back(a5);
        auto a6 = blank(5, 64); groove(a6, 4);
        for (int s : {2, 18, 34, 50, 6, 22, 38, 54, 10, 26, 42, 58, 14, 30, 46, 62}) put(a6, RIDE, s);
        for (int s : {29, 61}) { put(a6, TOM, s); a6.retrig[TOM][s] = dd::makeRetrig(1, 2); a6.retrigFade[TOM][s] = -40; }
        for (int s : {28, 60}) { put(a6, STAB, s); a6.cond[STAB][s] = uint8_t(ratio(1, 1) ? ratio(1, 1) : 0); }
        d.patterns.push_back(a6);
        auto song = dd::Song();
        song.position = 0; song.name = "DUB";
        auto row = [&](int ptn, int repeats, uint16_t mutes, int end) { dd::SongRow r; r.bytes[0] = uint8_t(ptn); r.bytes[2] = uint8_t(repeats); r.bytes[4] = uint8_t(mutes >> 8); r.bytes[5] = uint8_t(mutes); r.bytes[6] = r.bytes[7] = 0xFF; r.bytes[9] = uint8_t(end); song.rows.push_back(r); };
        row(0, 0, mask({CHORD, CRACKLE, WASH, PAD}), 64);
        row(1, 3, mask({CHORD, CRACKLE, WASH, KICK, HAT, CLAVE}), 16);
        row(2, 3, mask({CHORD, CRACKLE, WASH, KICK, HAT, CLAVE, BASS, CLAP, RIM, OPEN, TOM}), 16);
        row(3, 0, mask({CHORD, CRACKLE, WASH, KICK, HAT, CLAVE, BASS, CLAP, RIM, OPEN, SHAKER, PERC, PAD}), 64);
        row(4, 0, mask({CHORD, CRACKLE, WASH, PAD, STAB, RIM}), 64);
        row(5, 0, 0, 64);
        row(5, 0, uint16_t(1u << PAD), 64);
        dd::SongRow endRow; endRow.bytes[0] = 0xFF; song.rows.push_back(endRow);
        d.songs.push_back(song);
    }
    p.loadMdKit("dub", kit, "DUB");
    p.setPatternBank("dub", "DUB", d, 0);
    auto set = [&](const juce::String& id, float v) { if (auto* q = p.apvts.getParameter(id)) q->setValueNotifyingHost(q->convertTo0to1(v)); };
    set(seqId(), 1.0f); set(extrasId(), 1.0f); set(songId(), 0.0f); set(seqModeId(), 1.0f); set(patternId(), 0.0f);
    set(lfoDivId(PAD), 1.0f); set(lfoDivId(CHORD), 1.0f);
    set(tonalId(CHORD), 1.0f); set(tonalId(BASS), 1.0f);
    dd::PoolSound pool[2];
    for (int i = 0; i < 2; ++i) {
        auto& s = pool[i];
        s.slot = i; s.name = i ? "BLOCK" : "DROP"; s.model = i ? 26u : 1u; s.track = PERC; s.lfo[0] = PERC;
        for (int q = 0; q < 8; ++q) s.params[q] = p.knobInfo().defaults[size_t(s.model)][size_t(q)];
        for (int q = 8; q < 24; ++q) s.params[q] = kit.params[PERC][q];
        if (!i) { s.params[0] = 80; s.params[1] = 72; s.params[2] = 60; s.params[3] = 60; s.params[VOL] = 90; s.params[DEL] = 90; }
        p.setPoolSound(i, &s);
    }
    {   // scene 2: the chord opened right up, the delay at the edge of running away
        auto sc = [&](int t, int q, int v) { p.setSceneValue(1, MdProcessor::sceneSlotOf(t, q), v); };
        sc(CHORD, FLTW, 110); sc(CHORD, DEC, 96); sc(STAB, FLTW, 110); sc(PAD, FLTW, 90); sc(RIM, DEL, 120); sc(WASH, FLTW, 60);
        p.setSceneValue(1, MdProcessor::sceneFxSlotOf(1, 3), 66);
        set(sceneAId(), 1.0f); set(sceneBId(), 2.0f); set(xfadeId(), 0.0f);
    }
    p.syncMachineSideEffects();

    std::unique_ptr<juce::AudioProcessorEditor> edp(p.createEditor());
    auto* med = dynamic_cast<MdEditor*>(edp.get());
    med->setVisible(true);
    med->refresh();
    Hands hands(*med);
    auto& view = med->devSeqView();
    auto& mixer = med->devMixer();
    med->devToggleSeqView(); med->devToggleMixer(); med->devToggleMixer();   // (each opened once: they have their places)
    const int ew = med->getWidth(), eh = med->getHeight();

    // ---- the script, in steps: what the hand does, and where it is
    struct Act { double at; std::function<void()> go; };
    struct Where { double at; juce::Point<int> p; bool press; };
    struct Drag { double t0, t1; juce::Point<int> a, b; bool done = false; };
    std::vector<Act> acts;
    std::vector<Where> path;
    std::vector<Drag> drags;
    auto quiet = [&](double at, std::function<void()> fn) { acts.push_back({at, fn}); };
    auto click = [&](double at, juce::Point<int> q, int mods = Hands::Left) { acts.push_back({at, [&hands, q, mods] { hands.click(q, mods); }}); path.push_back({at, q, true}); };
    auto wheel = [&](double at, juce::Point<int> q, int dir, int n, double each, int mods = 0) { for (int i = 0; i < n; ++i) acts.push_back({at + i * each, [&hands, q, dir, mods] { hands.wheel(q, dir, mods); }}); path.push_back({at, q, true}); path.push_back({at + n * each, q, false}); };
    auto drag = [&](double t0, double t1, juce::Point<int> a, juce::Point<int> b) { drags.push_back({t0, t1, a, b}); acts.push_back({t0, [&hands, a] { hands.down(a); }}); path.push_back({t0, a, true}); path.push_back({t1, b, false}); };
    auto key = [&](double at, int code, int mods = 0) { acts.push_back({at, [&hands, code, mods] { hands.key(code, mods); }}); };
    auto at = [&](juce::Component& c, juce::Point<int> q) { return med->getLocalPoint(&c, q); };
    auto knob = [&](one::KnobPage& pg, int k) { return at(pg, pg.devCellPoint(k)); };
    auto cell = [&](int t, int s) { return at(view, view.devCellPoint(t, s)); };
    auto tab = [&](int i) { return at(view, view.devTabPoint(i)); };
    auto fader = [&](int t, int v) { return at(mixer, mixer.devFaderPoint(t, v)); };
    auto pan = [&](int t, int v) { return at(mixer, mixer.devPanPoint(t, v)); };
    auto button = [&](int t, bool solo) { return at(mixer, mixer.devButtonPoint(t, solo)); };

    // 0-3 the chord's knobs: the filter opened with the mouse, the delay up, the pitch as a note
    quiet(0, [&] { med->devSelectTrack(CHORD); });
    { const auto f = knob(med->devFxPage(), 5), q = knob(med->devFxPage(), 6), dl = knob(med->devRoutingPage(), 3);
      drag(10, 30, f, f.translated(0, -30)); drag(36, 44, q, q.translated(0, -14)); drag(48, 58, dl, dl.translated(0, -20)); }
    // 4-7 GENERATE: kick 4, hats 7, clave 5 XOR 3
    quiet(4 * B - 1, [&] { set(patternId(), 1.0f); });
    key(4 * B, 'G'); click(4 * B + 1, hands.trackKey(KICK), Hands::Left | Hands::Ctrl); key(4 * B + 2, 'E');
    click(4 * B + 4, hands.trackKey(3));
    click(5 * B + 2, hands.trackKey(HAT), Hands::Left | Hands::Ctrl); click(5 * B + 6, hands.trackKey(6));
    click(6 * B + 2, hands.trackKey(CLAVE), Hands::Left | Hands::Ctrl); click(6 * B + 6, hands.trackKey(4)); click(6 * B + 12, hands.trackKey(2), Hands::Left | Hands::Alt | Hands::Shift);
    key(7 * B + 2, 'B'); key(7 * B + 6, 'B');   // OR, AND, XOR
    wheel(7 * B + 9, hands.trackKey(8), 1, 2, 2);
    // 8-11 the SEQ view: the clap, the rim, the open hats, a tom roll; the slides
    quiet(8 * B - 1, [&] { set(patternId(), 2.0f); });
    key(8 * B, 'E'); key(8 * B + 0.5, 'G'); key(8 * B + 1, 'Q'); click(8 * B + 2, tab(MdSeqView::Trigs));
    click(8 * B + 5, cell(CLAP, 4)); click(8 * B + 8, cell(CLAP, 12));
    click(8 * B + 12, cell(OPEN, 2)); click(8 * B + 14, cell(OPEN, 6)); click(9 * B, cell(OPEN, 10)); click(9 * B + 2, cell(OPEN, 14));
    click(9 * B + 6, cell(RIM, 7)); click(9 * B + 8, cell(RIM, 15));
    click(9 * B + 12, cell(TOM, 13)); click(9 * B + 15, tab(MdSeqView::Retrig)); click(10 * B + 2, cell(TOM, 13)); wheel(10 * B + 4, cell(TOM, 13), -1, 2, 1.5); wheel(10 * B + 7, cell(TOM, 13), 1, 1, 1, Hands::Shift);
    click(10 * B + 11, tab(MdSeqView::Slide)); click(10 * B + 14, cell(BASS, 11));
    click(11 * B + 2, tab(MdSeqView::Lock)); quiet(11 * B + 1, [&] { med->devLaneParam(PTCH); }); drag(11 * B + 6, 11 * B + 12, cell(BASS, 11), cell(BASS, 11).translated(0, -26));
    // 12-15 the mixer
    quiet(12 * B - 1, [&] { set(patternId(), 3.0f); });
    key(12 * B, 'Q'); key(12 * B + 0.5, 'M');
    click(12 * B + 12, button(KICK, false)); click(13 * B + 12, button(KICK, false));
    drag(13 * B + 15, 14 * B + 4, pan(CLAVE, 98), pan(CLAVE, 20)); drag(14 * B + 6, 14 * B + 13, fader(SHAKER, 50), fader(SHAKER, 66));
    click(15 * B, button(CHORD, true)); click(15 * B + 8, button(CHORD, true)); drag(15 * B + 10, 15 * B + 15, fader(HAT, 78), fader(HAT, 68));
    // 16-19 the LFO shapes on the chord (SHP1 wheeled through them, SPD divided), then the crossfader
    quiet(16 * B - 1, [&] { set(patternId(), 4.0f); });
    key(16 * B, 'M'); quiet(16 * B + 0.5, [&] { med->devSelectTrack(CHORD); });
    { const auto s1 = knob(med->devLfoPage(), 2), spd = knob(med->devLfoPage(), 5), dep = knob(med->devLfoPage(), 6);
      wheel(16 * B + 4, s1, 1, 1, 1); wheel(16 * B + 12, s1, 1, 1, 1); wheel(17 * B + 4, spd, 1, 14, 0.5); wheel(17 * B + 14, spd, -1, 2, 2, Hands::Shift); drag(18 * B + 4, 18 * B + 12, dep, dep.translated(0, -16)); }
    key(18 * B + 14, 'N');
    // 20-23 the song, its rows
    quiet(20 * B - 1, [&] { set(patternId(), 5.0f); });
    key(20 * B, 'N'); quiet(20 * B + 0.5, [&] { med->devOpenSong(0); });
    med->devOpenSong(0);   // (opened once: the map has its places)
    auto& songEd = med->devSongEditor();
    for (int i = 0; i < 7; ++i) click(20 * B + 6 + 4 * i, at(songEd, songEd.devMapPoint(i)));   // along the map, a row at a time
    click(22 * B + 8, at(songEd, songEd.titleRect(MdSongEditor::SongName).withWidth(40).getCentre() * MdSongEditor::kS));   // its name, typed on
    { int i = 0; for (const char c : std::string(" TECHNO")) { acts.push_back({22 * B + 11 + 1.2 * i++, [&songEd, c] { songEd.keyPressed(juce::KeyPress(c, Hands::Mod(), juce::juce_wchar(c))); }}); } }
    quiet(23 * B + 5, [&] { songEd.keyPressed(juce::KeyPress(juce::KeyPress::returnKey)); });
    songEd.setVisible(false);
    // 24-27 the SEQ view again, the tabs; the drums let go at the end
    quiet(25 * B + 8, [&] { songEd.setVisible(false); if (!view.isVisible()) med->devToggleSeqView(); view.setTab(MdSeqView::Trigs); med->devSelectTrack(KICK); });
    quiet(26 * B + 4, [&] { view.setTab(MdSeqView::Lock); med->devLaneParam(PTCH); med->devSelectTrack(BASS); });
    quiet(27 * B, [&] { view.setTab(MdSeqView::Trigs); med->devSelectTrack(CHORD); });
    std::stable_sort(acts.begin(), acts.end(), [](const Act& a, const Act& b) { return a.at < b.at; });
    std::stable_sort(path.begin(), path.end(), [](const Where& a, const Where& b) { return a.at < b.at; });

    {   // half a second stopped first: the levels glide in
        juce::AudioBuffer<float> pre(2, block);
        head.playing = false;
        for (int i = 0; i < int(0.5 * rate / block); ++i) { juce::MidiBuffer midi; pre.clear(); p.processBlock(pre, midi); p.syncMachineSideEffects(); }
    }
    if (view.isVisible()) med->devToggleSeqView();
    if (med->devMixerOpen()) med->devToggleMixer();
    const char* command = std::getenv("MD_REEL_ENCODE");
    const juce::File frames = std::getenv("MD_REEL_FRAMES") ? juce::File(juce::String(std::getenv("MD_REEL_FRAMES"))) : juce::File();
    const int every = std::getenv("MD_REEL_EVERY") ? juce::jmax(1, std::atoi(std::getenv("MD_REEL_EVERY"))) : 1;
    const double until = std::getenv("MD_REEL_UNTIL") ? std::atof(std::getenv("MD_REEL_UNTIL")) : 1e9;
    if (frames != juce::File()) frames.createDirectory();
    FILE* pipe = command ? MD_POPEN(command) : nullptr;
    if (command && !pipe) { std::printf("cannot start the encoder\n"); return 1; }
    const bool upright = std::getenv("MD_REEL_TALL") != nullptr;
    const int FW = upright ? TallFrame::W : 2880, FH = upright ? TallFrame::H : 1620;
    std::vector<uint8_t> line(size_t(FW) * 3);

    TallFrame tall;
    tall.shots = {{0, 640, 0}, {18 * B, 640, 0}, {18 * B + 14, 990, 232}, {20 * B - 1, 990, 232}, {20 * B, 340, 0}, {23 * B + 8, 340, 0}, {24 * B + 4, 930, 0}, {25 * B + 7, 930, 0}, {25 * B + 8, 340, 0}, {26 * B, 340, 0}, {27 * B + 8, 930, 0}};
    tall.home = float(view.getY()) + float(view.getHeight()) / 2;

    std::vector<float> L, R;
    juce::AudioBuffer<float> buf(2, block);
    size_t next = 0;
    int shown = -1, frameNo = 0, blockNo = 0, last = -2;
    const double endStep = bars * B;
    const int tailBlocks = int(5.0 * rate / block);
    int tail = 0;
    juce::String order;
    while (double(L.size()) / rate < until) {
        const double now = head.ppq * 4.0;
        const bool playing = now < endStep - 1e-6;
        if (!playing && ++tail > tailBlocks) break;
        head.playing = playing;
        while (next < acts.size() && acts[next].at <= now + 1e-9) acts[next++].go();
        for (auto& g : drags) {   // a drag under way: the mouse moves with every block
            if (g.done || now < g.t0) continue;
            const double u = juce::jlimit(0.0, 1.0, (now - g.t0) / (g.t1 - g.t0));
            const auto q = g.a + ((g.b - g.a).toDouble() * u).roundToInt();
            hands.drag(q);
            if (u >= 1.0) { hands.up(q); g.done = true; }
        }
        if (now >= 16 * B && now < 20 * B) {   // the crossfader: over to scene 2 through the sweep, back at its end
            const double k = (now - 16 * B) / B;
            set(xfadeId(), float(k < 1.0 ? 0.0 : k < 3.5 ? 127.0 * (k - 1.0) / 2.5 : 127.0 * (4.0 - k) * 2.0));
        } else if (now >= 20 * B && now < 20 * B + 1) set(xfadeId(), 0.0f);
        juce::MidiBuffer midi;
        buf.clear();
        p.processBlock(buf, midi);
        if (playing) head.ppq += double(block) / rate * bpm / 60.0;
        p.syncMachineSideEffects();
        if (playing && p.seqSongRow() != last) { last = p.seqSongRow(); order << " " << juce::String(last + 1) << ":A" << juce::String(p.seqPattern() + 1).paddedLeft('0', 2) << "@" << juce::String(now / B, 2); }
        L.insert(L.end(), buf.getReadPointer(0), buf.getReadPointer(0) + block);
        R.insert(R.end(), buf.getReadPointer(1), buf.getReadPointer(1) + block);
        if (++blockNo % blocksPerFrame != 0) continue;
        const int no = frameNo++;
        const bool show = pipe || (frames != juce::File() && no % every == 0);
        int sec = 0;
        while (sec + 1 < kSectionCount && now >= kSections[sec + 1].bar * B - 1e-6) ++sec;
        const auto& S = kSections[sec];
        if (sec != shown) { med->devSkin(mnm::plugin::skin::presetSkin(mnm::plugin::skin::Preset::Custom, juce::Colour(S.ink), juce::Colour(S.paper))); shown = sec; }
        med->refresh();   // (the editor's own timer, 30 times a second, with or without the picture)
        juce::Point<float> q;   // the pointer, and where it goes
        double pressed = 1e9;
        size_t k = 0;
        while (k < path.size() && path[k].at <= now) ++k;
        const bool idle = (k == 0 ? path.front().at - now : k < path.size() ? std::min(now - path[k - 1].at, path[k].at - now) : now - path[k - 1].at) > 6.0;
        if (!idle) {   // the pointer (gone while the hand rests)
            q = path[std::min(k, path.size() - 1)].p.toFloat();
            if (k > 0) {
                const auto& a = path[k - 1];
                q = a.p.toFloat();
                if (a.press) pressed = now - a.at;
                if (k < path.size()) {
                    const auto& b = path[k];
                    bool dragging = false;
                    for (const auto& dr : drags) dragging = dragging || (now >= dr.t0 && now <= dr.t1);
                    const double travel = dragging ? b.at - a.at : std::min(b.at - a.at, 4.0);
                    double u = travel > 0 ? juce::jlimit(0.0, 1.0, (now - (b.at - travel)) / travel) : 1.0;
                    if (!dragging) u = u * u * (3.0 - 2.0 * u);
                    q = a.p.toFloat() + (b.p - a.p).toFloat() * float(u);
                }
            }
        }
        tall.look(now, !idle, q, ew, eh);
        if (!show) continue;
        const auto snap = med->createComponentSnapshot(med->getLocalBounds(), true, 2.0f);
        juce::Image frame(juce::Image::RGB, FW, FH, true, juce::SoftwareImageType());
        if (upright) tall.draw(frame, snap, playing ? S.title : "MODULEDRUM", playing ? S.line : "FREE / OPEN SOURCE / MODULEDRUM.COM", juce::Colour(S.ink), juce::Colour(S.paper), now / B, bars, !idle, q, pressed);
        else {
            juce::Graphics g(frame);
            const juce::Colour ink(S.ink), paper(S.paper);
            g.fillAll(paper);
            const int ox = (FW - 2 * ew) / 2, oy = 24, capY = oy + 2 * eh + 18;
            g.drawImageAt(snap, ox, oy);
            if (playing) {
                label(g, S.title, mnm::uispec::kFontBold8, 11, ox, capY);
                label(g, S.line, mnm::uispec::kFontTiny3x5, 7, ox + (one::LcdCanvas::textWidth(mnm::uispec::kFontBold8, S.title) + 8) * 11, capY + 27);
                for (int b = 0; b < bars; ++b) {
                    const juce::Rectangle<int> r(FW - ox - 14 * 22 + (b % 14) * 22, capY + 18 + (b / 14) * 34, 17, 26);
                    g.setColour(ink);
                    if (now / B >= b) g.fillRect(r); else g.drawRect(r, 3);
                }
            } else {
                label(g, "MODULEDRUM", mnm::uispec::kFontBold8, 11, ox, capY);
                label(g, "FREE / OPEN SOURCE / MODULEDRUM.COM", mnm::uispec::kFontTiny3x5, 7, ox + 11 * 80, capY + 27);
            }
            if (!idle) TallFrame::pointer(g, float(ox) + q.x * 2.0f, float(oy) + q.y * 2.0f, 1.0f, pressed, ink, paper);
        }
        if (pipe) {
            const juce::Image::BitmapData bits(frame, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < FH; ++y) {
                for (int x = 0; x < FW; ++x) std::memcpy(&line[size_t(x) * 3], bits.getPixelPointer(x, y), 3);
                if (std::fwrite(line.data(), 1, line.size(), pipe) != line.size()) { std::printf("the encoder stopped\n"); MD_PCLOSE(pipe); return 1; }
            }
        } else {
            juce::PNGImageFormat png;
            const auto f = frames.getChildFile(juce::String::formatted("frame_%05d.png", no));
            f.deleteFile();
            if (auto st = std::unique_ptr<juce::FileOutputStream>(f.createOutputStream())) png.writeImageToStream(frame, *st);
        }
    }
    if (pipe) MD_PCLOSE(pipe);

    auto write = [&](const juce::String& path2, const std::vector<float>& l, const std::vector<float>& r2, bool normalise) {
        juce::AudioBuffer<float> all(2, int(l.size()));
        all.copyFrom(0, 0, l.data(), int(l.size())); all.copyFrom(1, 0, r2.data(), int(r2.size()));
        const float peak = all.getMagnitude(0, all.getNumSamples());
        if (normalise && peak > 0) all.applyGain(0.89f / peak);
        juce::File out(path2);
        out.deleteFile();
        juce::WavAudioFormat wav;
        auto stream = std::unique_ptr<juce::FileOutputStream>(out.createOutputStream());
        if (stream) if (auto w = std::unique_ptr<juce::AudioFormatWriter>(wav.createWriterFor(stream.get(), rate, 2, 24, {}, 0))) { stream.release(); w->writeFromAudioSampleBuffer(all, 0, all.getNumSamples()); }
        return peak;
    };
    const float peak = write(juce::String(env.argv[2]), L, R, std::getenv("MD_REEL_SOLO") == nullptr);
    std::printf("DUB DEMO: %.1f s, %d frames, peak before %.3f, rows%s -> %s\n", double(L.size()) / rate, frameNo, double(peak), order.toRawUTF8(), env.argv[2]);
    {   // what the hand left behind: did it land where the script meant it to
        auto bits = [&](int slot, int t) { const auto x = p.bankPattern(slot); juce::String s; for (int i = 0; x && i < x->length; ++i) s << (((x->trigs[t] >> i) & 1) ? "x" : "."); return s; };
        const auto a3 = p.bankPattern(2);
        std::printf("  A02 kick %s hat %s clave %s (op %d rot2 %d)\n", bits(1, KICK).toRawUTF8(), bits(1, HAT).toRawUTF8(), bits(1, CLAVE).toRawUTF8(), int(p.bankPattern(1)->euclid[CLAVE].op), int(p.bankPattern(1)->euclid[CLAVE].rot2));
        std::printf("  A03 clap %s open %s rim %s tom %s retrig %d slide %d bass lock %d\n", bits(2, CLAP).toRawUTF8(), bits(2, OPEN).toRawUTF8(), bits(2, RIM).toRawUTF8(), bits(2, TOM).toRawUTF8(), int(a3->retrig[TOM][13]),
                    int((a3->slidePerTrack[BASS] >> 11) & 1), a3->lockRow(BASS, PTCH) >= 0 ? int(a3->locks[a3->lockRow(BASS, PTCH)][11]) : -1);
        auto val = [&](const juce::String& id) { return juce::roundToInt(p.apvts.getRawParameterValue(id)->load()); };
        std::printf("  chord FLTW %d FLTQ %d DEL %d, LFO shape %d speed %d div %d depth %d; mixer: kick mute %d, clave pan %d, shaker level %d, hat level %d\n",
                    val(fxId(CHORD, 5)), val(fxId(CHORD, 6)), val(delId(CHORD)), val(lfoId(CHORD, 2)), val(lfoId(CHORD, 5)), val(lfoDivId(CHORD)), val(lfoId(CHORD, 6)), val(muteId(KICK)), val(panId(CLAVE)), val(levelId(SHAKER)), val(levelId(HAT)));
    }
    if (std::getenv("MD_DUB_REOPEN")) {   // the set as it is now, and the same set saved and opened: the same song from each?
        juce::MemoryBlock state;
        p.getStateInformation(state);
        for (int pass = 0; pass < 2; ++pass) {
            auto qHeap = std::make_unique<MdProcessor>();
            auto& q = *qHeap;
            Head h2;
            q.setFirmwarePath(juce::String(env.argv[1]), false);
            q.setPlayHead(&h2);
            q.setPlayConfigDetails(0, 2, rate, block);
            q.prepareToPlay(rate, block);
            if (pass == 0) {   // the same data given directly, as this demo gave it: the kit, the bank, the parameters
                dd::Dump d2;
                d2.kits.push_back(p.captureMdKit()); d2.kits[0].position = 0;
                for (int s = 0; s < 6; ++s) d2.patterns.push_back(*p.bankPattern(s));
                d2.songs = d.songs;
                q.loadMdKit("dub", d2.kits[0], "DUB");
                q.setPatternBank("dub", "DUB", d2, 0);
                for (auto* a : p.getParameters()) if (auto* w = dynamic_cast<juce::AudioProcessorParameterWithID*>(a)) if (auto* b = q.apvts.getParameter(w->paramID)) b->setValueNotifyingHost(w->getValue());
                for (int i = 0; i < 2; ++i) q.setPoolSound(i, &pool[i]);
                for (int s = 0; s < 16; ++s) for (int i = 0; i < 16 * 24 + 32; ++i) if (p.sceneValue(s, i) >= 0) q.setSceneValue(s, i, p.sceneValue(s, i));
            } else q.setStateInformation(state.getData(), int(state.getSize()));
            q.syncMachineSideEffects();
            juce::AudioBuffer<float> b(2, block);
            h2.playing = false;
            for (int i = 0; i < int(0.5 * rate / block); ++i) { juce::MidiBuffer m; b.clear(); q.processBlock(b, m); q.syncMachineSideEffects(); }
            h2.playing = true;
            std::vector<float> l, r;
            while (h2.ppq * 4.0 < endStep) { juce::MidiBuffer m; b.clear(); q.processBlock(b, m); h2.ppq += double(block) / rate * bpm / 60.0; q.syncMachineSideEffects(); l.insert(l.end(), b.getReadPointer(0), b.getReadPointer(0) + block); r.insert(r.end(), b.getReadPointer(1), b.getReadPointer(1) + block); }
            write(juce::String(env.argv[2]) + (pass ? ".b.wav" : ".a.wav"), l, r, false);
        }
    }
    return 0;
}

} // namespace mnm::plugin::md::test
