// md-plugintest MD_DEMO=seq <os.syx> <out.wav>: the SEQ view's demo video: a footwork track (160 BPM, 32 bars) painted
// into the 16 tracks' steps while it plays, then opened up: directions, lengths and speeds, locks, conditions, retrigs,
// sound locks, the GND machines, the LFO shapes and the scenes' crossfader. Written in code, rendered by the plugin.
//   MD_REEL_ENCODE=<command>  30 frames a second of 2880x1620 bgr24 go to this command's standard input (an encoder)
//   MD_REEL_FRAMES=<folder>   or PNGs, every MD_REEL_EVERY-th frame (a look at it)
//   MD_REEL_TALL=1           1080x1920 for a phone (MdDemoTall.h)
//   MD_REEL_SOLO=<track>      only that track sounds (balancing), MD_REEL_SET=<track:param:value,..>;  MD_REEL_UNTIL=<seconds>
// The audio is only normalised (24 bit): mastered outside. The notes are F, A flat, B and D, which GND-SN's pitch knob
// (about three quarters of a semitone a value) puts in tune with each other: 4 values = a minor third.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <juce_audio_formats/juce_audio_formats.h>
#include "MdProcessor.h"
#include "MdEditor.h"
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
// the tracks
enum { KICK = 0, SNARE, CLAP, TOM, CLAVE, SHAKER, HAT, OPEN, BASS, CHORD, ARP, PERC, CRASH, RISER, RIM, RIDE };
// the LFO shapes past the MD's six
enum { RLIN = 6, REXP, SINE, STEP, NOTCH };

int ratio(int a, int b)
{
    for (int c = 1; c < dd::kConditions; ++c) { int x = 0, y = 0; if (dd::conditionRatio(c, x, y) && x == a && y == b) return c; }
    return 0;
}
int percent(int pct)
{
    for (int c = 1; c < dd::kCondFill; ++c) if (dd::conditionPercent(c) == pct) return c;
    return 0;
}

struct Voice { int t, id, level; std::vector<std::pair<int, int>> p; std::vector<int> lfo; };   // lfo: dest track, param, shape, type

dd::Kit demoKit(const dd::Kit& base, const MachineKnobInfo& ki)
{
    const std::vector<Voice> voices = {
        {KICK, 16, 60, {{PTCH, 40}, {DEC, 60}, {2, 44}, {3, 30}, {5, 10}, {7, 40}, {VOL, 122}}, {}},
        {SNARE, 29, 72, {{PTCH, 70}, {DEC, 44}, {2, 70}, {3, 64}, {PAN, 72}, {REV, 24}, {VOL, 124}}, {}},
        {CLAP, 52, 68, {{DEC, 74}, {REV, 34}, {VOL, 124}}, {}},
        {TOM, 18, 48, {{PTCH, 60}, {DEC, 44}, {PAN, 44}, {REV, 16}}, {}},
        {CLAVE, 26, 66, {{PTCH, 70}, {DEC, 24}, {PAN, 96}, {DEL, 34}}, {}},
        {SHAKER, 62, 50, {{DEC, 74}, {PAN, 80}}, {}},
        {HAT, 55, 60, {{DEC, 50}, {PAN, 58}, {LSPD, 6}, {LDEP, 22}}, {HAT, DEC, NOTCH, 0}},
        {OPEN, 56, 66, {{DEC, 64}, {PAN, 74}}, {}},
        {BASS, 4, 80, {{PTCH, 0}, {DEC, 118}, {2, 0}, {3, 0}, {4, 64}, {EQF, 28}, {EQG, 118}, {FLTW, 104}, {VOL, 124}, {LSPD, 32}, {LDEP, 22}}, {BASS, FLTW, SINE, 1}},
        {CHORD, 1, 112, {{PTCH, 32}, {DEC, 88}, {4, 70}, {5, 78}, {6, 84}, {7, 10}, {DEL, 40}, {REV, 36}, {PAN, 54}, {EQF, 76}, {EQG, 92}, {FLTW, 104}, {VOL, 124}, {LSPD, 8}, {LDEP, 23}}, {CHORD, FLTW, STEP, 0}},
        {ARP, 5, 70, {{PTCH, 48}, {DEC, 76}, {4, 50}, {7, 14}, {DEL, 40}, {REV, 24}, {PAN, 84}, {FLTF, 30}, {LSPD, 4}, {LDEP, 44}}, {ARP, 4, SINE, 0}},
        {PERC, 54, 50, {{PTCH, 60}, {DEC, 40}, {PAN, 34}, {DEL, 18}}, {}},
        {CRASH, 39, 64, {{DEC, 100}, {REV, 46}}, {}},
        {RISER, 2, 46, {{0, 124}, {FLTF, 0}, {REV, 30}, {LSPD, 4}, {LDEP, 110}}, {RISER, FLTF, REXP, 1}},
        {RIM, 20, 60, {{DEC, 30}, {PAN, 92}, {DEL, 52}}, {}},
        {RIDE, 57, 46, {{DEC, 60}, {PAN, 40}}, {}},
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
        if (v.lfo.size() == 4) { k.lfos[v.t][0] = uint8_t(v.lfo[0]); k.lfos[v.t][1] = uint8_t(v.lfo[1]); k.lfos[v.t][2] = k.lfos[v.t][3] = uint8_t(v.lfo[2]); k.lfos[v.t][4] = uint8_t(v.lfo[3]); }
        for (const auto& [q, val] : v.p) k.params[v.t][q] = uint8_t(val);
        k.levels[v.t] = uint8_t(v.level);   // (the level law is squared: half the knob is 12 dB)
        k.trigGroups[v.t] = k.muteGroups[v.t] = kGroupOff;
    }
    k.muteGroups[HAT] = OPEN;   // a closed hat chokes the open one
    k.delay[0] = 36; k.delay[3] = 50;
    k.reverb[2] = 66;
    k.position = 0;
    return k;
}

void put(dd::Pattern& x, int t, int s) { x.trigs[t] |= 1ull << s; x.lockTrigs[t] &= ~(1ull << s); }
void take(dd::Pattern& x, int t, int s) { x.trigs[t] &= ~(1ull << s); x.clearStepLocks(t, s); x.clearStepExtras(t, s); }
void clearTrack(dd::Pattern& x, int t) { for (int s = 0; s < 64; ++s) take(x, t, s); }
void acc(dd::Pattern& x, int t, int s) { x.accentPerTrack[t] |= 1ull << s; }
// another lock on the third bar of every four: the trig always plays, its locks only then
void barThree(dd::Pattern& x, int t, int s) { x.cond[t][s] = uint8_t(ratio(3, 4)); x.condMode[t][s] = dd::kCondLocksOnly; }

// LCD-font text at x (centred when x < 0), each pixel `scale` px
void label(juce::Graphics& g, const juce::String& s, const mnm::uispec::Font& f, int scale, int x, int y, int frameW)
{
    const int w = one::LcdCanvas::textWidth(f, s.toRawUTF8()) + 2, h = f.h + 2;
    one::LcdCanvas c(w, h);
    c.text(f, s.toRawUTF8(), 1, 1, true);
    c.draw(g, x < 0 ? (frameW - w * scale) / 2 : x, y, scale);
}

struct Section { double bar; const char* title; const char* line; juce::uint32 ink, paper; };
const Section kSections[] = {
    {0,  "PAINT THE BEAT",      "SEQ: ALL 16 TRACKS AT ONCE",                        0xff101010, 0xfff4f1e6},
    {4,  "DIRECTION",           "FWD  REV  PING  RND / OWN LENGTH AND SPEED",        0xff101010, 0xffb8ff3c},
    {8,  "LOCKS + CONDITIONS",  "ONE PAGE PLAYS FOUR BARS",                          0xfff4f1e6, 0xff1e40ff},
    {12, "ROLLS + SOUND LOCKS", "ONE TRACK: FOUR SOUNDS",                            0xff101010, 0xffff7a00},
    {16, "NEW GND MACHINES",    "GND-SW / GND-PU / LFO SHAPES / SCENES", 0xffc9a7ff, 0xff1a0f2e},
    {20, "FOOTWORK",            "EVERY SOUND FROM MODULEDRUM",                       0xff39ff14, 0xff0a0a0a},
    {28, "FLIP IT",             "KICKS LOOP IN 12 / HATS RUN BACKWARD",              0xffffffff, 0xffd4002a},
};
constexpr int kSectionCount = int(sizeof(kSections) / sizeof(kSections[0]));
}

int mdDemoSeq(TestEnv& env)
{
    const double rate = 44100.0, bpm = 160.0;
    const int block = 245, fps = 30, blocksPerFrame = int(rate / fps) / block, bars = 32;
    struct Head : juce::AudioPlayHead {
        double ppq = 0, bpm = 160; bool playing = true;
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
    if (const char* tune = std::getenv("MD_REEL_SET"))   // balancing: "track:param:value,..", param 24 = the level
        for (const auto& item : juce::StringArray::fromTokens(tune, ",", "")) {
            const auto v = juce::StringArray::fromTokens(item, ":", "");
            if (v.size() == 3) { const int t = v[0].getIntValue() & 15, q = v[1].getIntValue(); (q == 24 ? kit.levels[t] : kit.params[t][juce::jlimit(0, 23, q)]) = uint8_t(v[2].getIntValue()); }
        }
    if (const char* solo = std::getenv("MD_REEL_SOLO")) for (int t = 0; t < 16; ++t) if (t != std::atoi(solo)) kit.levels[t] = 0;
    dd::Dump d;
    d.kits.push_back(kit);
    {   // A01 as it starts: only the chords, the rest is painted in
        dd::Pattern x;
        x.position = 0; x.length = 16; x.kit = 0;
        x.accentEditAll = x.slideEditAll = x.swingEditAll = 0;
        x.accentAmount = 44;
        x.wrapAfter = x.chainAfter = 65;   // every 64 steps: four bars to a phrase
        for (auto& row : x.locks) std::memset(row, 0xFF, sizeof(row));
        for (int s : {0, 3, 6, 11}) put(x, CHORD, s);
        put(x, RIM, 10);
        d.patterns.push_back(x);
    }
    p.loadMdKit("seqdemo", kit, "FOOTWORK");
    p.setPatternBank("seqdemo", "FOOTWORK", d, 0);
    auto set = [&](const juce::String& id, float v) { if (auto* q = p.apvts.getParameter(id)) q->setValueNotifyingHost(q->convertTo0to1(v)); };
    set(seqId(), 1.0f); set(patternId(), 0.0f); set(extrasId(), 1.0f);
    set(lfoDivId(CHORD), 1.0f); set(lfoDivId(ARP), 2.0f); set(lfoDivId(HAT), 1.0f);
    {   // the sound pool: what one track's steps can turn into
        const struct { const char* name; int id; std::vector<std::pair<int, int>> p; } sounds[4] = {
            {"ZAP", 4, {{PTCH, 48}, {DEC, 70}, {2, 110}, {3, 60}, {4, 0}, {VOL, 127}, {PAN, 30}, {DEL, 30}}},
            {"BLIP", 5, {{PTCH, 64}, {DEC, 64}, {4, 60}, {VOL, 127}, {PAN, 98}, {DEL, 40}}},
            {"CONGA", 27, {{PTCH, 70}, {DEC, 40}, {VOL, 124}, {PAN, 40}}},
            {"SQUEAK", 35, {{PTCH, 124}, {DEC, 20}, {2, 0}, {VOL, 110}, {PAN, 88}}}};
        for (int i = 0; i < 4; ++i) {
            dd::PoolSound s;
            s.slot = i; s.name = sounds[i].name; s.model = uint32_t(sounds[i].id); s.track = PERC;
            for (int q = 0; q < 8; ++q) s.params[q] = p.knobInfo().defaults[size_t(sounds[i].id)][size_t(q)];
            for (int q = 8; q < 24; ++q) s.params[q] = kit.params[PERC][q];
            for (const auto& [q, v] : sounds[i].p) s.params[q] = uint8_t(v);
            s.lfo[0] = PERC;
            p.setPoolSound(i, &s);
        }
    }
    {   // scene 2: the drums thinned out, the chords and the arp wide open into the delay and reverb
        auto sc = [&](int t, int q, int v) { p.setSceneValue(1, MdProcessor::sceneSlotOf(t, q), v); };
        for (int t : {KICK, SNARE, CLAP, TOM, HAT, SHAKER}) sc(t, FLTF, 74);
        for (int t : {CHORD, ARP}) { sc(t, DEL, 66); sc(t, REV, 78); sc(t, FLTW, 127); sc(t, DEC, 94); }
        sc(CHORD, FLTF, 40); sc(CLAP, REV, 100); sc(RIM, DEL, 110);
        set(sceneAId(), 1.0f); set(sceneBId(), 2.0f); set(xfadeId(), 0.0f);
    }
    p.syncMachineSideEffects();

    std::unique_ptr<juce::AudioProcessorEditor> edp(p.createEditor());
    auto* med = dynamic_cast<MdEditor*>(edp.get());
    auto& view = med->devSeqView();
    med->devToggleSeqView();
    med->refresh();
    const int ew = med->getWidth(), eh = med->getHeight();

    // ---- the script: what happens at which step, and where the pointer is then (editor px)
    struct Act { double at; juce::Point<float> where; bool press; std::function<void()> go; };
    std::vector<Act> acts;
    auto from = [&](juce::Point<int> q) { return med->getLocalPoint(&view, q).toFloat(); };
    auto change = [&](int slot, int t, std::function<void(dd::Pattern&)> fn) { return [&, slot, t, fn] { if (t >= 0) med->devSelectTrack(t); p.editPattern(slot, fn); }; };
    auto step = [&](double at, int t, int s, std::function<void(dd::Pattern&)> fn = nullptr) {   // a click on a cell (its trig, then fn)
        acts.push_back({at, from(view.devCellPoint(t, s)), true, change(0, t, [=](dd::Pattern& x) { if (fn) fn(x); else put(x, t, s); })});
    };
    auto stroke = [&](double at, int t, int s0, int s1, double each, int by = 1) { for (int s = s0, i = 0; s <= s1; s += by, ++i) step(at + i * each, t, s); };
    auto setting = [&](double at, int t, int what, std::function<void(dd::Pattern&)> fn) { acts.push_back({at, from(view.devSettingPoint(t, what)), true, change(0, t, fn)}); };
    auto tab = [&](double at, int i) { acts.push_back({at, from(view.devTabPoint(i)), true, [&, i] { view.setTab(i); }}); };
    auto quiet = [&](double at, std::function<void()> fn) { acts.push_back({at, {-1, -1}, false, fn}); };   // (not the pointer's)
    const double B = 16.0;

    // 0-3 the beat painted: clap, kicks in threes, the hats in one drag, shakers, toms, the open hat
    step(2, CLAP, 8);
    { int i = 0; for (int s : {0, 3, 6, 10, 13}) step(8 + 2.6 * i++, KICK, s); }
    stroke(B + 10, HAT, 0, 14, 1.1, 2);
    stroke(2 * B + 5, SHAKER, 0, 15, 0.7);
    { int i = 0; for (int s : {0, 2, 3, 5}) step(3 * B + 1 + 2 * i++, TOM, s); }
    step(3 * B + 10, OPEN, 14); step(3 * B + 12, SNARE, 15);
    quiet(4 * B - 1.5, change(0, -1, [](dd::Pattern& x) { for (int s : {0, 6, 10}) put(x, BASS, s); put(x, CRASH, 0); x.cond[CRASH][0] = uint8_t(ratio(1, 4)); }));
    // 4-7 directions: the toms loop in 6 back and forth; the clave in 7 at random; the arp at twice the speed
    for (int l = 15; l >= 6; --l) setting(4 * B + 4 + (15 - l) * 0.6, TOM, 0, [l](dd::Pattern& x) { x.trackLen[TOM] = uint8_t(l); });
    setting(4 * B + 12, TOM, 2, [](dd::Pattern& x) { x.trackDir[TOM] = dd::kDirReverse; });
    setting(4 * B + 14, TOM, 2, [](dd::Pattern& x) { x.trackDir[TOM] = dd::kDirPingPong; });
    { int i = 0; for (int s : {0, 1, 3, 5}) step(5 * B + 4 + 1.6 * i++, CLAVE, s); }
    for (int l = 13; l >= 7; l -= 2) setting(5 * B + 11 + (13 - l) * 0.35, CLAVE, 0, [l](dd::Pattern& x) { x.trackLen[CLAVE] = uint8_t(l); });
    setting(5 * B + 15, CLAVE, 2, [](dd::Pattern& x) { x.trackDir[CLAVE] = dd::kDirRandom; });
    static const int arp[8] = {48, 52, 60, 64, 52, 60, 48, 44};   // F A flat D F .. (steps 4 and 7 stay empty: it breathes)
    for (int s : {0, 1, 2, 4, 5, 7}) step(6 * B + 4 + s * 0.9, ARP, s, [s](dd::Pattern& x) { put(x, ARP, s); x.setLock(ARP, PTCH, s, arp[s]); });
    for (int l = 14; l >= 8; l -= 2) setting(6 * B + 13 + (14 - l) * 0.3, ARP, 0, [l](dd::Pattern& x) { x.trackLen[ARP] = uint8_t(l); });
    setting(7 * B + 1, ARP, 1, [](dd::Pattern& x) { x.trackSpeed[ARP] = 2; });   // 3/2X
    setting(7 * B + 3, ARP, 1, [](dd::Pattern& x) { x.trackSpeed[ARP] = 1; });   // 2X
    setting(7 * B + 6, ARP, 2, [](dd::Pattern& x) { x.trackDir[ARP] = dd::kDirPingPong; });
    // 8-11 the locks (PTCH), then the conditions: bar three goes to A flat, bar four fills
    tab(7 * B + 12, MdSeqView::Lock);
    quiet(7 * B + 11, [&] { med->devLaneParam(PTCH); });
    static const int low[5] = {44, 40, 36, 32, 28};
    { int i = 0; for (int s : {0, 3, 6, 10, 13}) { step(8 * B + 1 + 1.8 * i, KICK, s, [s, i](dd::Pattern& x) { x.setLock(KICK, PTCH, s, low[i]); }); ++i; } }
    { int i = 0; for (int s : {0, 2, 3, 5}) { step(8 * B + 11 + 1.5 * i, TOM, s, [s, i](dd::Pattern& x) { x.setLock(TOM, PTCH, s, 84 - 14 * i); }); ++i; } }
    for (int v = 1; v <= 4; ++v) step(9 * B + 3 + v * 0.6, BASS, 0, [v](dd::Pattern& x) { x.setLock(BASS, PTCH, 0, v); });
    for (int v = 1; v <= 4; ++v) step(9 * B + 7 + v * 0.6, BASS, 6, [v](dd::Pattern& x) { x.setLock(BASS, PTCH, 6, v); });
    quiet(9 * B + 9.5, change(0, -1, [](dd::Pattern& x) { barThree(x, BASS, 0); barThree(x, BASS, 6); }));
    { int i = 0; for (int s : {0, 3, 6, 11}) { step(9 * B + 12 + 1.2 * i++, CHORD, s, [s](dd::Pattern& x) { x.setLock(CHORD, PTCH, s, 36); x.setLock(CHORD, 4, s, 72); x.setLock(CHORD, 6, s, 82); barThree(x, CHORD, s); }); } }
    tab(10 * B + 3, MdSeqView::Cond);
    step(10 * B + 6, KICK, 13, [](dd::Pattern& x) { x.cond[KICK][13] = uint8_t(ratio(2, 2)); });
    step(10 * B + 8, SNARE, 15, [](dd::Pattern& x) { x.cond[SNARE][15] = uint8_t(ratio(1, 2)); });
    step(10 * B + 10, CLAP, 14, [](dd::Pattern& x) { put(x, CLAP, 14); x.cond[CLAP][14] = uint8_t(ratio(4, 4)); });
    step(10 * B + 12, BASS, 13, [](dd::Pattern& x) { put(x, BASS, 13); x.setLock(BASS, PTCH, 13, 12); x.cond[BASS][13] = uint8_t(ratio(4, 4)); });
    { int i = 0; for (int s : {0, 1, 3, 5}) step(11 * B + 1 + 1.2 * i++, CLAVE, s, [s](dd::Pattern& x) { x.cond[CLAVE][s] = uint8_t(percent(75) ? percent(75) : percent(50)); }); }
    step(11 * B + 7, RIM, 5, [](dd::Pattern& x) { put(x, RIM, 5); x.cond[RIM][5] = uint8_t(ratio(2, 4)); });
    // 12-15 the retrigs, the nudges, the sound locks
    tab(11 * B + 13, MdSeqView::Retrig);
    for (int r = 1; r <= 2; ++r) step(12 * B + r * 1.2, SNARE, 12, [r](dd::Pattern& x) { put(x, SNARE, 12); x.cond[SNARE][12] = uint8_t(ratio(4, 4)); x.retrig[SNARE][12] = dd::makeRetrig(r + 1, 3); x.retrigFade[SNARE][12] = 50; });
    for (int r = 1; r <= 3; ++r) step(12 * B + 4 + r * 1.2, HAT, 14, [r](dd::Pattern& x) { x.retrig[HAT][14] = dd::makeRetrig(r, 1); x.retrigFade[HAT][14] = -30; });
    step(12 * B + 10, KICK, 13, [](dd::Pattern& x) { x.retrig[KICK][13] = dd::makeRetrig(1, 1); });
    step(12 * B + 12, CLAP, 14, [](dd::Pattern& x) { x.retrig[CLAP][14] = dd::makeRetrig(2, 2); x.retrigFade[CLAP][14] = 40; });
    tab(13 * B + 1, MdSeqView::Time);
    { int i = 0; for (int s : {2, 6, 10}) step(13 * B + 3 + 1.4 * i++, HAT, s, [s](dd::Pattern& x) { x.micro[HAT][s] = 4; }); }
    step(13 * B + 8, SNARE, 15, [](dd::Pattern& x) { x.micro[SNARE][15] = 6; });
    tab(13 * B + 11, MdSeqView::Trigs);
    { int i = 0; for (int s : {1, 4, 7, 12}) step(13 * B + 12.5 + 1.2 * i++, PERC, s); }
    tab(14 * B + 3, MdSeqView::Sound);
    { int i = 0; for (int s : {1, 4, 7, 12}) { step(14 * B + 6 + 2.2 * i, PERC, s, [s, i](dd::Pattern& x) { x.soundLock[PERC][s] = uint8_t(i + 1); }); ++i; } }
    tab(15 * B + 2, MdSeqView::Accent);
    { int i = 0; for (int s : {2, 6, 10, 14}) { step(15 * B + 4 + i * 1.1, SHAKER, s, [s](dd::Pattern& x) { acc(x, SHAKER, s); acc(x, HAT, s); }); ++i; } }
    step(15 * B + 9, KICK, 0, [](dd::Pattern& x) { acc(x, KICK, 0); });
    step(15 * B + 11, CLAP, 8, [](dd::Pattern& x) { acc(x, CLAP, 8); });

    // A02 the breakdown, A03 the drop, A04 the flip: from A01 as it was painted
    quiet(15 * B + 11.5, [&] {
        const auto a = *p.bankPattern(0);
        p.editPattern(1, [&](dd::Pattern& x) {
            x = a; x.position = 1;
            for (int t : {KICK, TOM, SHAKER, OPEN, SNARE, BASS, HAT, PERC}) clearTrack(x, t);
            for (int s : {0, 2, 3, 5}) put(x, TOM, s);
            put(x, BASS, 0); x.setLock(BASS, DEC, 0, 122); x.setLock(BASS, PTCH, 0, 4); barThree(x, BASS, 0);
            put(x, RISER, 0); x.cond[RISER][0] = uint8_t(ratio(3, 4));
            put(x, SNARE, 8); x.cond[SNARE][8] = uint8_t(ratio(4, 4)); x.retrig[SNARE][8] = dd::makeRetrig(1, 8); x.retrigFade[SNARE][8] = 63;
            x.setLock(CLAP, REV, 8, 110);
            x.cond[CLAP][8] = uint8_t(ratio(2, 2));
        });
        auto drop = [&](dd::Pattern& x) {
            x = a;
            clearTrack(x, KICK); x.trackLen[KICK] = 0;
            { int i = 0; for (int s : {0, 3, 6, 9, 12, 14}) { put(x, KICK, s); static const int pk[6] = {44, 38, 32, 42, 36, 30}; x.setLock(KICK, PTCH, s, pk[i++]); } }
            x.cond[KICK][14] = uint8_t(ratio(2, 2)); x.retrig[KICK][14] = dd::makeRetrig(1, 2);
            acc(x, KICK, 0); acc(x, KICK, 6);
            put(x, RISER, 0); x.setLock(RISER, 0, 0, 0); x.setLock(RISER, VOL, 0, 0); x.cond[RISER][0] = dd::kCondFirst;   // the riser choked
            clearTrack(x, BASS);
            for (int s : {0, 6, 12}) { put(x, BASS, s); x.setLock(BASS, PTCH, s, 4); }
            for (int s : {0, 6, 12}) barThree(x, BASS, s);
            put(x, BASS, 14); x.setLock(BASS, PTCH, 14, 12); x.cond[BASS][14] = uint8_t(ratio(4, 4));
            put(x, CLAP, 4); x.cond[CLAP][4] = uint8_t(ratio(2, 2));
            for (int s : {2, 6, 10, 14}) put(x, RIDE, s);
            put(x, OPEN, 6); put(x, OPEN, 14);
            put(x, SNARE, 5); x.micro[SNARE][5] = 5; x.cond[SNARE][5] = uint8_t(ratio(2, 2));
        };
        p.editPattern(2, [&](dd::Pattern& x) { drop(x); x.position = 2; });
        p.editPattern(3, [&](dd::Pattern& x) {
            drop(x); x.position = 3;
            take(x, KICK, 12); take(x, KICK, 14); put(x, KICK, 11); x.setLock(KICK, PTCH, 11, 30); x.trackLen[KICK] = 12;   // 12 against the 16
            x.trackDir[HAT] = dd::kDirReverse; x.trackDir[PERC] = dd::kDirPingPong; x.trackDir[ARP] = dd::kDirRandom;
            for (int s = 1; s < 16; s += 2) put(x, HAT, s);
            x.trackLen[PERC] = 13;
            x.retrig[CLAP][8] = dd::makeRetrig(1, 1);
        });
    });
    quiet(16 * B - 1, [&] { set(patternId(), 1.0f); });   // queued: CHAIN AFTER brings them in on the four bars
    quiet(20 * B - 1, [&] { set(patternId(), 2.0f); });
    quiet(28 * B - 1, [&] { set(patternId(), 3.0f); });
    // 16-19 the pages of the new machines, the crossfader going over to scene 2 and back
    quiet(16 * B, [&] { if (view.isVisible()) med->devToggleSeqView(); med->devToggleScenes(); med->devSelectTrack(CHORD); });
    quiet(17 * B, [&] { med->devSelectTrack(ARP); });
    quiet(18 * B, [&] { med->devSelectTrack(BASS); });
    quiet(19 * B, [&] { med->devSelectTrack(RISER); });
    quiet(20 * B, [&] { med->devToggleScenes(); if (med->devGridOn()) med->showGrid(-1); if (!view.isVisible()) med->devToggleSeqView(); view.setTab(MdSeqView::Trigs); med->devSelectTrack(KICK); });
    // 20-31 the drop: the tabs go round
    const int round[8] = {MdSeqView::Trigs, MdSeqView::Lock, MdSeqView::Trigs, MdSeqView::Cond, MdSeqView::Trigs, MdSeqView::Retrig, MdSeqView::Trigs, MdSeqView::Sound};
    for (int b = 1; b < 8; ++b) quiet((20 + b) * B, [&, b, r = round[b]] { view.setTab(r); med->devSelectTrack(b == 1 ? BASS : b == 3 ? CHORD : b == 5 ? SNARE : b == 7 ? PERC : KICK); });
    quiet(28 * B, [&] { view.setTab(MdSeqView::Trigs); med->devSelectTrack(HAT); });
    std::stable_sort(acts.begin(), acts.end(), [](const Act& a, const Act& b) { return a.at < b.at; });
    std::vector<size_t> hand;   // the pointer's own
    for (size_t i = 0; i < acts.size(); ++i) if (acts[i].press) hand.push_back(i);

    {   // half a second stopped first: the levels glide in
        juce::AudioBuffer<float> pre(2, block);
        head.playing = false;
        for (int i = 0; i < int(0.5 * rate / block); ++i) { juce::MidiBuffer midi; pre.clear(); p.processBlock(pre, midi); p.syncMachineSideEffects(); }
    }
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
    tall.shots = {{16 * B, 300, 0}, {17 * B + 8, 300, 0}, {18 * B + 4, 990, 232}, {20 * B - 1, 990, 232}, {20 * B, 340, 0}, {22 * B, 340, 0}, {24 * B, 920, 0}, {26 * B, 340, 0}, {28 * B, 920, 0}, {30 * B, 340, 0}};
    tall.home = float(view.getY()) + float(view.getHeight()) / 2;

    std::vector<float> L, R;
    juce::AudioBuffer<float> buf(2, block);
    size_t next = 0;
    int shown = -1, frameNo = 0, blockNo = 0, last = -1;
    const double endStep = bars * B;
    const int tailBlocks = int(2.5 * rate / block);
    int tail = 0;
    juce::String order;
    while (double(L.size()) / rate < until) {
        const double at = head.ppq * 4.0;
        const bool playing = at < endStep - 1e-6;
        if (!playing && ++tail > tailBlocks) break;
        head.playing = playing;
        while (next < acts.size() && acts[next].at <= at + 1e-9) acts[next++].go();
        if (at >= 16 * B && at < 20 * B) {   // the crossfader: over to scene 2 in three bars, back with the last one
            const double k = (at - 16 * B) / B;
            set(xfadeId(), float(juce::jlimit(0.0, 127.0, k < 3.0 ? 127.0 * k / 3.0 : 127.0 * (4.0 - k))));
        } else if (at >= 20 * B && at < 20 * B + 1) set(xfadeId(), 0.0f);
        juce::MidiBuffer midi;
        buf.clear();
        p.processBlock(buf, midi);
        if (playing) head.ppq += double(block) / rate * bpm / 60.0;
        p.syncMachineSideEffects();
        if (playing && p.seqPattern() != last) { last = p.seqPattern(); order << " A" << juce::String(last + 1).paddedLeft('0', 2) << "@" << juce::String(at / B, 2); }
        L.insert(L.end(), buf.getReadPointer(0), buf.getReadPointer(0) + block);
        R.insert(R.end(), buf.getReadPointer(1), buf.getReadPointer(1) + block);
        if (++blockNo % blocksPerFrame != 0 || (!pipe && frames == juce::File())) continue;
        const int no = frameNo++;
        // the pointer: on its way to the next thing it presses
        const bool handOut = !hand.empty() && at < 16 * B - 1;
        juce::Point<float> q;
        double pressed = 1e9;
        if (handOut) {
            size_t k = 0;
            while (k < hand.size() && acts[hand[k]].at <= at) ++k;
            q = acts[hand[std::min(k, hand.size() - 1)]].where;
            if (k > 0) {
                const auto& a = acts[hand[k - 1]];
                pressed = at - a.at;
                if (k < hand.size()) {
                    const auto& b = acts[hand[k]];
                    const double travel = std::min(b.at - a.at, 4.0);   // (it waits, then goes)
                    double u = juce::jlimit(0.0, 1.0, (at - (b.at - travel)) / travel);
                    u = u * u * (3.0 - 2.0 * u);
                    q = a.where + (b.where - a.where) * float(u);
                } else q = a.where;
            }
        }
        tall.look(at, handOut, q, ew, eh);
        if (!pipe && no % every != 0) continue;
        int sec = 0;
        while (sec + 1 < kSectionCount && at >= kSections[sec + 1].bar * B - 1e-6) ++sec;
        const auto& S = kSections[sec];
        if (sec != shown) { med->devSkin(mnm::plugin::skin::presetSkin(mnm::plugin::skin::Preset::Custom, juce::Colour(S.ink), juce::Colour(S.paper))); shown = sec; }
        med->refresh();
        const auto snap = med->createComponentSnapshot(med->getLocalBounds(), true, 2.0f);
        juce::Image frame(juce::Image::RGB, FW, FH, true, juce::SoftwareImageType());
        if (upright) tall.draw(frame, snap, playing ? S.title : "MODULEDRUM", playing ? S.line : "FREE / OPEN SOURCE / MODULEDRUM.COM", juce::Colour(S.ink), juce::Colour(S.paper), at / B, bars, handOut, q, pressed);
        else {
            juce::Graphics g(frame);
            const juce::Colour ink(S.ink), paper(S.paper);
            g.fillAll(paper);
            const int ox = (FW - 2 * ew) / 2, oy = 24;
            g.drawImageAt(snap, ox, oy);
            const int capY = oy + 2 * eh + 18;
            if (playing) {
                label(g, S.title, mnm::uispec::kFontBold8, 11, ox, capY, FW);
                label(g, S.line, mnm::uispec::kFontTiny3x5, 7, ox + (one::LcdCanvas::textWidth(mnm::uispec::kFontBold8, S.title) + 8) * 11, capY + 27, FW);
                const int w = 40 * 8;   // the song so far, a block a bar
                for (int b = 0; b < bars; ++b) {
                    const juce::Rectangle<int> r(FW - ox - w + (b % 16) * 20, capY + 18 + (b / 16) * 34, 16, 26);
                    g.setColour(ink);
                    if (at / B >= b) g.fillRect(r); else g.drawRect(r, 3);
                }
            } else {
                label(g, "MODULEDRUM", mnm::uispec::kFontBold8, 11, ox, capY, FW);
                label(g, "FREE / OPEN SOURCE / MODULEDRUM.COM", mnm::uispec::kFontTiny3x5, 7, ox + 11 * 80, capY + 27, FW);
            }
            if (handOut) TallFrame::pointer(g, float(ox) + q.x * 2.0f, float(oy) + q.y * 2.0f, 1.0f, pressed, ink, paper);
        }
        if (pipe) {
            const juce::Image::BitmapData bits(frame, juce::Image::BitmapData::readOnly);
            for (int y = 0; y < FH; ++y) {
                for (int x = 0; x < FW; ++x) std::memcpy(&line[size_t(x) * 3], bits.getPixelPointer(x, y), 3);   // (JUCE's RGB is b, g, r in memory here)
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

    float peak = 0;
    for (size_t i = 0; i < L.size(); ++i) peak = std::max(peak, std::max(std::abs(L[i]), std::abs(R[i])));
    const bool keep = std::getenv("MD_REEL_SOLO") != nullptr;   // (a solo keeps its own level)
    juce::AudioBuffer<float> all(2, int(L.size()));
    all.copyFrom(0, 0, L.data(), int(L.size())); all.copyFrom(1, 0, R.data(), int(R.size()));
    if (!keep && peak > 0) all.applyGain(0.89f / peak);
    juce::File out{juce::String(env.argv[2])};
    out.deleteFile();
    juce::WavAudioFormat wav;
    auto stream = std::unique_ptr<juce::FileOutputStream>(out.createOutputStream());
    if (!stream) return 1;
    if (auto w = std::unique_ptr<juce::AudioFormatWriter>(wav.createWriterFor(stream.get(), rate, 2, 24, {}, 0))) { stream.release(); w->writeFromAudioSampleBuffer(all, 0, all.getNumSamples()); }
    std::printf("SEQ DEMO: %.1f s, %d frames, editor %dx%d, peak before %.3f, patterns%s -> %s\n", double(L.size()) / rate, frameNo, ew, eh, double(peak), order.toRawUTF8(), env.argv[2]);
    return 0;
}

} // namespace mnm::plugin::md::test
