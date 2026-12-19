// md-plugintest MD_SOAK_TEST=<rounds>[,<first seed>]: a monkey at the editor. Each round sends 60 random mouse and key
// actions (clicks, drags, wheels with and without modifiers, shortcuts) to the SEQ view, the track keys, the bar, the
// mixer and the knob pages while the pattern plays, then checks what must hold whatever was done: the sound is sane,
// the patterns are well formed, undo gives back the start and redo the end, and a saved set, a .syx and a kit come back
// as they were. A failure prints its seed and the actions, so a round can be run again alone.
#include <cmath>
#include <cstdio>
#include <cstring>
#include "MdProcessor.h"
#include "MdEditor.h"
#include "MdHands.h"
#include "MdTests.h"

namespace mnm::plugin::md::test {

namespace {
namespace dd = mnm::mddump;

int lockOf(const dd::Pattern& p, int t, int q, int s) { const int r = p.lockRow(t, q); return r >= 0 && p.locks[r][s] <= 127 ? int(p.locks[r][s]) : -1; }

// where two patterns differ in what they mean ("" = nowhere): not the layout of the lock rows
juce::String difference(const dd::Pattern& a, const dd::Pattern& b)
{
    auto at = [](const char* what, int t, int s = -1) { return juce::String(what) + " T" + juce::String(t + 1) + (s >= 0 ? " step " + juce::String(s + 1) : juce::String()); };
    if (a.length != b.length) return "length " + juce::String(int(a.length)) + " / " + juce::String(int(b.length));
    if (a.scale != b.scale || a.doubleTempo != b.doubleTempo || a.kit != b.kit) return "scale / speed / kit";
    if (a.swingAmount != b.swingAmount || a.accentAmount != b.accentAmount) return "swing / accent amount";
    if (a.accent != b.accent || a.slide != b.slide || a.swing != b.swing) return "the all-tracks marks";
    if ((a.accentEditAll != 0) != (b.accentEditAll != 0) || (a.slideEditAll != 0) != (b.slideEditAll != 0) || (a.swingEditAll != 0) != (b.swingEditAll != 0)) return "marks per track / all";
    if (a.wrapAfter != b.wrapAfter || a.chainAfter != b.chainAfter) return "wrap / chain";
    for (int t = 0; t < 16; ++t) {
        if (a.trigs[t] != b.trigs[t]) return at("trigs", t);
        if (a.lockTrigs[t] != b.lockTrigs[t]) return at("trigless locks", t);
        if (a.accentPerTrack[t] != b.accentPerTrack[t] || a.slidePerTrack[t] != b.slidePerTrack[t] || a.swingPerTrack[t] != b.swingPerTrack[t]) return at("marks", t);
        if (a.trackLen[t] != b.trackLen[t]) return at("length", t);
        if (a.trackSpeed[t] != b.trackSpeed[t]) return at("speed", t);
        if (a.trackDir[t] != b.trackDir[t]) return at("direction", t);
        if (a.trackCond[t] != b.trackCond[t]) return at("track condition", t);
        if (!(a.euclid[t] == b.euclid[t])) return at("euclid", t);
        for (int s = 0; s < 64; ++s) {
            if (a.cond[t][s] != b.cond[t][s]) return at("condition", t, s) + " " + juce::String(int(a.cond[t][s])) + " / " + juce::String(int(b.cond[t][s]));
            if (a.condMode[t][s] != b.condMode[t][s]) return at("condition target", t, s);
            if (a.micro[t][s] != b.micro[t][s]) return at("timing", t, s) + " " + juce::String(int(a.micro[t][s])) + " / " + juce::String(int(b.micro[t][s]));
            if (a.retrig[t][s] != b.retrig[t][s]) return at("retrig", t, s);
            if (a.retrigFade[t][s] != b.retrigFade[t][s]) return at("retrig fade", t, s);
            if (a.soundLock[t][s] != b.soundLock[t][s]) return at("sound lock", t, s);
        }
        for (int q = 0; q < 24; ++q) for (int s = 0; s < 64; ++s)
            if (lockOf(a, t, q, s) != lockOf(b, t, q, s)) return at("lock", t, s) + " param " + juce::String(q) + ": " + juce::String(lockOf(a, t, q, s)) + " / " + juce::String(lockOf(b, t, q, s));
    }
    return {};
}

// what is wrong inside a pattern ("" = nothing)
juce::String malformed(const dd::Pattern& p)
{
    auto at = [](const char* what, int t, int s) { return juce::String(what) + " T" + juce::String(t + 1) + " step " + juce::String(s + 1); };
    if (p.length < 1 || p.length > 64) return "length " + juce::String(int(p.length));
    int rows = 0;
    for (int t = 0; t < 16; ++t) {
        for (int q = 0; q < 24; ++q) rows += int((p.lockMasks[t] >> q) & 1);
        if (p.trigs[t] & p.lockTrigs[t]) return "T" + juce::String(t + 1) + " has a trig and a trigless lock on one step";
        if (!p.extended && ((p.trigs[t] | p.lockTrigs[t]) >> 32)) return "T" + juce::String(t + 1) + " has steps past 32, in a pattern that cannot save them";
        if (p.trackLen[t] > 64) return "T" + juce::String(t + 1) + " length " + juce::String(int(p.trackLen[t]));
        if (p.trackSpeed[t] >= dd::kTrackSpeeds || p.trackDir[t] >= dd::kTrackDirs || p.trackCond[t] >= dd::kConditions) return "T" + juce::String(t + 1) + " speed / direction / condition out of range";
        for (int s = 0; s < 64; ++s) {
            const bool trig = (p.trigs[t] >> s) & 1, owner = trig || ((p.lockTrigs[t] >> s) & 1);
            if (p.cond[t][s] >= dd::kConditions || p.condMode[t][s] > 2) return at("condition out of range", t, s);
            if (std::abs(int(p.micro[t][s])) > 23) return at("timing out of range", t, s);
            if (!owner && p.cond[t][s]) return at("a condition on an empty step", t, s);
            if (!owner && p.micro[t][s]) return at("timing on an empty step", t, s);   // (a trigless lock can have one: halved to between two steps)
            if (!trig && (p.retrig[t][s] || p.retrigFade[t][s] || p.soundLock[t][s] || p.condMode[t][s])) return at("extras on a step without a trig", t, s);
            if (!owner) for (int q = 0; q < 24; ++q) if (lockOf(p, t, q, s) >= 0) return at("a lock on an empty step", t, s) + " param " + juce::String(q);
        }
    }
    if (rows != p.numLockedRows || rows > 64) return "lock rows: " + juce::String(rows) + " in the masks, " + juce::String(int(p.numLockedRows)) + " counted";
    return {};
}
}

int mdSoakTest(TestEnv& env, const char* value)
{
    const auto args = juce::StringArray::fromTokens(value, ",", "");
    const int rounds = juce::jmax(1, args[0].getIntValue()), firstSeed = args.size() > 1 ? args[1].getIntValue() : 1;
    const bool tell = std::getenv("MD_SOAK_TELL") != nullptr;
    int fails = 0, shown = 0;
    long trigs = 0, locks = 0, extras = 0, edits = 0;
    const double rate = 44100.0;
    const int block = 512;
    struct Head : juce::AudioPlayHead {
        double ppq = 0; bool playing = true;
        juce::Optional<PositionInfo> getPosition() const override { PositionInfo q; q.setPpqPosition(ppq); q.setBpm(140.0); q.setIsPlaying(playing); return q; }
    } head;
    auto make = [&] {
        auto u = std::make_unique<MdProcessor>();
        u->setFirmwarePath(juce::String(env.argv[1]), false);
        u->setPlayConfigDetails(0, 2, rate, block);
        u->prepareToPlay(rate, block);
        return u;
    };
    auto main = make(), other = make();
    auto& p = *main;
    auto& o = *other;
    p.setPlayHead(&head);
    auto set = [&](const juce::String& id, float v) { if (auto* q = p.apvts.getParameter(id)) q->setValueNotifyingHost(q->convertTo0to1(v)); };
    set(seqId(), 1.0f); set(extrasId(), 1.0f);
    for (int i = 0; i < 4; ++i) { dd::PoolSound ps; ps.slot = i; ps.name = "P" + std::to_string(i); ps.model = uint32_t(kMachines[size_t(4 + i)].id); ps.track = i; ps.lfo[0] = uint8_t(i); p.setPoolSound(i, &ps); }
    juce::AudioBuffer<float> buf(2, block);
    juce::String soundProblem;
    auto play = [&](int blocks) {
        for (int i = 0; i < blocks; ++i) {
            juce::MidiBuffer m;
            buf.clear();
            p.processBlock(buf, m);
            head.ppq += double(block) / rate * 140.0 / 60.0;
            p.syncMachineSideEffects();
            for (int c = 0; c < 2; ++c) for (int k = 0; k < block; ++k) { const float v = buf.getSample(c, k); if (!std::isfinite(v) || std::abs(v) > 4.0f) soundProblem = "sample " + juce::String(v); }
        }
        if (auto* e = p.engineForTests()) {
            if (e->voices().faulted()) soundProblem = "voice DSP: " + juce::String(e->voices().faultReason());
            if (e->mixer().faulted()) soundProblem = "mixer DSP: " + juce::String(e->mixer().faultReason());
        }
    };
    auto bank = [](const MdProcessor& q) { std::vector<std::shared_ptr<const dd::Pattern>> v; for (int s = 0; s < 128; ++s) v.push_back(q.bankPattern(s)); return v; };
    auto compare = [](const std::vector<std::shared_ptr<const dd::Pattern>>& a, const std::vector<std::shared_ptr<const dd::Pattern>>& b) {
        static const dd::Pattern none;
        for (size_t s = 0; s < 128; ++s) {
            if (!a[s] && !b[s]) continue;
            if (!a[s] || !b[s]) {   // (an empty pattern and no pattern mean the same)
                if ((a[s] ? a[s] : b[s])->empty()) continue;
                return juce::String(dd::patternSlotName(int(s))) + (a[s] ? " is gone" : " appeared");
            }
            if (const auto w = difference(*a[s], *b[s]); w.isNotEmpty()) return juce::String(dd::patternSlotName(int(s))) + ": " + w;
        }
        return juce::String();
    };

    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    auto* med = dynamic_cast<MdEditor*>(ed.get());
    med->setVisible(true);   // (not on the desktop: only so that its parts can be found under a point)
    med->refresh();
    play(20);

    // ---- the hands
    Hands hands(*med);
    using Mod = juce::ModifierKeys;
    auto press = [&](juce::Point<int> a, juce::Point<int> b, Mod mods) { hands.press(a, b, mods.getRawFlags()); };
    auto wheel = [&](juce::Point<int> a, int dir, Mod mods) { hands.wheel(a, dir, mods.getRawFlags()); };
    auto key = [&](int code, int mods) { hands.key(code, mods); };
    constexpr int C = Mod::ctrlModifier, Sh = Mod::shiftModifier, A = Mod::altModifier, L = Mod::leftButtonModifier, R = Mod::rightButtonModifier;

    for (int round = 0; round < rounds; ++round) {
        const int seed = firstSeed + round;
        juce::Random r(seed);
        juce::StringArray done;
        auto say = [&](const juce::String& s) { done.add(s); if (tell) std::printf("    %s\n", s.toRawUTF8()); };
        auto fail = [&](const juce::String& what) {
            ++fails;
            if (++shown <= 12) std::printf("  FAIL seed %d: %s\n       after: %s\n", seed, what.toRawUTF8(), done.joinIntoString("; ", juce::jmax(0, done.size() - 14)).toRawUTF8());
        };
        soundProblem.clear();
        // the round's start: a pattern slot of its own, sometimes longer than a page
        const int slot = (seed * 7) % 120;
        set(patternId(), float(slot));
        med->devHold(-1);
        med->refresh();
        p.editPattern(slot, [&](dd::Pattern& x) { const int pos = x.position; x = {}; x.position = pos; for (auto& row : x.locks) std::memset(row, 0xFF, sizeof(row)); x.accentEditAll = x.slideEditAll = x.swingEditAll = uint32_t(r.nextInt(2)); x.length = uint8_t(16 * (1 + r.nextInt(4))); x.scale = uint8_t(x.length / 16 - 1); x.extended = x.length > 32;
            for (int t = 0; t < 16; ++t) {   // (a crowded one: trigs, marks, locks, trigless locks and every extra)
                for (int st = 0; st < x.length; ++st) {
                    if (r.nextInt(3) == 0) {
                        x.trigs[t] |= 1ull << st;
                        if (r.nextInt(4) == 0) x.cond[t][st] = uint8_t(1 + r.nextInt(dd::kConditions - 1));
                        if (x.cond[t][st] && r.nextInt(3) == 0) x.condMode[t][st] = uint8_t(r.nextInt(3));
                        if (r.nextInt(5) == 0) x.micro[t][st] = int8_t(r.nextInt(47) - 23);
                        if (r.nextInt(6) == 0) { x.retrig[t][st] = dd::makeRetrig(1 + r.nextInt(7), 1 + r.nextInt(8)); if (r.nextBool()) x.retrigFade[t][st] = int8_t(r.nextInt(127) - 63); }
                        if (r.nextInt(12) == 0) x.soundLock[t][st] = uint8_t(1 + r.nextInt(4));
                        if (r.nextInt(5) == 0) x.setLock(t, r.nextInt(3) * 5, st, r.nextInt(128));
                    } else if (r.nextInt(20) == 0 && x.setLock(t, 1, st, r.nextInt(128))) x.lockTrigs[t] |= 1ull << st;
                }
                x.accentPerTrack[t] = uint64_t(r.nextInt64()) & ((x.length >= 64 ? 0ull : 1ull << x.length) - 1ull);
                if (r.nextInt(4) == 0) x.trackLen[t] = uint8_t(1 + r.nextInt(x.length));
                if (r.nextInt(4) == 0) x.trackSpeed[t] = uint8_t(r.nextInt(dd::kTrackSpeeds));
                if (r.nextInt(4) == 0) x.trackDir[t] = uint8_t(r.nextInt(dd::kTrackDirs));
                if (r.nextInt(6) == 0) x.trackCond[t] = uint8_t(r.nextInt(dd::kCondAlways));
            }
        });
        if (const auto w = malformed(*p.bankPattern(slot)); w.isNotEmpty()) { fail("the test's own pattern: " + w); continue; }
        med->devForgetUndo();
        const auto start = bank(p);
        bool cleared = false;   // an action that empties the undo history (a track swap, an inserted pattern)
        auto& view = med->devSeqView();
        for (int i = 0; i < 60; ++i) {
            const int kind = r.nextInt(100);
            const size_t before = med->devUndoDepth();
            if (kind < 45) {   // the SEQ view
                if (!view.isVisible()) { med->devToggleSeqView(); say("SEQ opened"); }
                const auto area = view.getBounds();
                auto cell = [&] { return med->getLocalPoint(&view, view.devCellPoint(r.nextInt(16), r.nextInt(16))); };
                const int what = r.nextInt(10);
                if (what < 2) { const int t = r.nextInt(MdSeqView::kTabs); press(med->getLocalPoint(&view, view.devTabPoint(t)), med->getLocalPoint(&view, view.devTabPoint(t)), Mod(L)); say("tab " + juce::String(t)); }
                else if (what < 6) { const auto a = cell(), b = r.nextBool() ? a : cell(); const bool right = r.nextInt(5) == 0; press(a, b, Mod(right ? R : L)); say(juce::String(right ? "right" : "left") + (a == b ? " click " : " drag ") + a.toString() + (a == b ? juce::String() : " > " + b.toString())); }
                else if (what < 8) { const int mods[4] = {0, Sh, A, 0}; const int m = mods[r.nextInt(4)]; const auto a = cell(); const int d = r.nextBool() ? 1 : -1; for (int k = 0; k < 3; ++k) wheel(a, d, Mod(m)); say("wheel " + a.toString() + " x" + juce::String(3 * d) + (m == Sh ? " shift" : m == A ? " alt" : "")); }
                else { const int t = r.nextInt(16), w = r.nextInt(3); const auto a = med->getLocalPoint(&view, view.devSettingPoint(t, w)); const int how = r.nextInt(4);
                       if (how == 0) press(a, a, Mod(R)); else if (how == 1) press(a, a + juce::Point<int>(0, r.nextInt(120) - 60), Mod(L)); else wheel(a, r.nextBool() ? 1 : -1, Mod());
                       say(juce::String(w == 0 ? "LEN" : w == 1 ? "SPD" : "DIR") + " T" + juce::String(t + 1) + " how " + juce::String(how)); }
                juce::ignoreUnused(area);
            } else if (kind < 70) {   // GRID's keys
                if (view.isVisible()) { med->devToggleSeqView(); }
                if (!med->devGridOn()) { med->showGrid(-1); say("GRID on"); }
                const auto keys = med->devKeysArea();
                auto onKey = [&] { const int k = r.nextInt(16); return juce::Point<int>(keys.getX() + (2 * k + 1) * keys.getWidth() / 32, keys.getY() + keys.getHeight() / 2 - 12); };
                const int mods[8] = {0, 0, 0, Sh, C, A, C | Sh, A | Sh};
                const int m = mods[r.nextInt(8)];
                if (r.nextInt(3) == 0) { const auto a = onKey(); const int d = r.nextBool() ? 1 : -1; for (int k = 0; k < 2; ++k) wheel(a, d, Mod(m)); say("key wheel " + juce::String((a.x - keys.getX()) * 16 / keys.getWidth() + 1) + " mods " + juce::String(m)); }
                else { const auto a = onKey(), b = r.nextInt(3) == 0 ? onKey() : a; press(a, b, Mod(m | L)); say("key " + juce::String((a.x - keys.getX()) * 16 / keys.getWidth() + 1) + (a == b ? juce::String() : ">" + juce::String((b.x - keys.getX()) * 16 / keys.getWidth() + 1)) + " mods " + juce::String(m)); }
            } else if (kind < 88) {   // the shortcuts
                struct K { int code, mods; const char* name; };
                static const K ks[] = {{'A', 0, "A"}, {'S', 0, "S"}, {'W', 0, "W"}, {'E', 0, "E"}, {'L', 0, "L"}, {'C', 0, "C"}, {'T', 0, "T"}, {'R', 0, "R"}, {'P', 0, "P"}, {'H', 0, "H"}, {'H', Sh, "Shift+H"}, {'B', 0, "B"},
                    {'U', 0, "U"}, {'U', Sh, "Shift+U"}, {'A', Sh, "Shift+A"}, {'W', Sh, "Shift+W"}, {juce::KeyPress::leftKey, 0, "Left"}, {juce::KeyPress::rightKey, 0, "Right"},
                    {juce::KeyPress::leftKey, Sh, "Shift+Left"}, {juce::KeyPress::rightKey, Sh, "Shift+Right"}, {juce::KeyPress::leftKey, C | Sh, "halve"}, {juce::KeyPress::rightKey, C | Sh, "double spacing"},
                    {juce::KeyPress::leftKey, C | A, "swap left"}, {juce::KeyPress::rightKey, C | A, "swap right"}, {'C', C, "copy"}, {'V', C, "paste"}, {'X', C, "cut"}, {'D', C, "Ctrl+D"}, {juce::KeyPress::deleteKey, 0, "Delete"},
                    {'Z', C, "undo"}, {'Z', C, "undo"}, {'Y', C, "redo"}, {juce::KeyPress::escapeKey, 0, "Esc"}, {'G', 0, "G"}, {'M', 0, "M"}, {'Q', 0, "Q"}, {'N', 0, "N"}, {'F', 0, "F"}};
                const auto& k = ks[r.nextInt(int(sizeof(ks) / sizeof(ks[0])))];
                key(k.code, k.mods);
                say(k.name);
                if (med->devUndoDepth() == 0 && before > 0 && k.code != 'Z') cleared = true;
                if (std::strncmp(k.name, "swap", 4) == 0) cleared = true;
            } else {   // the knobs (drag / wheel: no clicks, they open lists) and the mixer
                if (view.isVisible()) med->devToggleSeqView();
                const auto a = juce::Point<int>(90 + r.nextInt(1150), 130 + r.nextInt(400));
                if (r.nextInt(3) == 0) { if (!med->devMixerOpen()) med->devToggleMixer(); press(a, a + juce::Point<int>(r.nextInt(40) - 20, r.nextInt(80) - 40), Mod(L)); say("mixer " + a.toString()); }
                else { if (med->devMixerOpen()) med->devToggleMixer(); wheel(a, r.nextBool() ? 1 : -1, Mod()); say("knob wheel " + a.toString()); }
            }
            play(1);
            if (i % 5 == 0) med->refresh();
            if (i % 20 == 0) { const auto snap = med->createComponentSnapshot(med->getLocalBounds(), true, 0.5f); juce::ignoreUnused(snap); }
            for (int s = 0; s < 128; ++s) if (const auto x = p.bankPattern(s)) if (const auto w = malformed(*x); w.isNotEmpty()) { fail("malformed " + juce::String(dd::patternSlotName(s)) + ": " + w); p.setBankPattern(s, nullptr); med->devForgetUndo(); cleared = true; i = 1000; break; }
        }
        play(4);
        med->refresh();
        if (soundProblem.isNotEmpty()) fail("the sound: " + soundProblem);
        const auto end = bank(p);
        if (const auto x = p.bankPattern(slot)) {   // (how much there was to check)
            trigs += x->trigCount(0); locks += x->numLockedRows; edits += int(med->devUndoDepth());
            for (int t = 0; t < 16; ++t) { if (t) trigs += x->trigCount(t); for (int s = 0; s < 64; ++s) extras += (x->cond[t][s] != 0) + (x->micro[t][s] != 0) + (x->retrig[t][s] != 0) + (x->soundLock[t][s] != 0); }
        }
        if (!cleared && med->devUndoDepth() < 195) {   // undo to the start, redo to the end
            while (med->devUndoDepth() > 0) med->devUndo();
            if (const auto w = compare(start, bank(p)); w.isNotEmpty()) fail("undone is not the start: " + w);
            for (int i = 0; i < 400; ++i) med->devRedo();
            if (const auto w = compare(end, bank(p)); w.isNotEmpty() && !done.contains("undo")) fail("redone is not the end: " + w);
        }
        {   // a .syx of every pattern comes back the same
            const auto now = bank(p);
            std::vector<uint8_t> syx;
            for (const auto& x : now) if (x) { const auto m = dd::encodePattern(*x), e = dd::encodePatternExtras(*x); syx.insert(syx.end(), m.begin(), m.end()); syx.insert(syx.end(), e.begin(), e.end()); }
            const auto d = dd::parseDump(syx.data(), syx.size(), "soak.syx");
            std::vector<std::shared_ptr<const dd::Pattern>> back(128);
            for (const auto& x : d.patterns) if (x.position >= 0 && x.position < 128) back[size_t(x.position)] = std::make_shared<const dd::Pattern>(x);
            if (const auto w = compare(now, back); w.isNotEmpty()) fail("sysex and back: " + w);
        }
        {   // the set saved and opened: the patterns, every parameter, the scenes and the pool
            juce::MemoryBlock state, again;
            p.getStateInformation(state);
            o.setStateInformation(state.getData(), int(state.getSize()));
            if (const auto w = compare(bank(p), bank(o)); w.isNotEmpty()) fail("saved and opened: " + w);
            for (auto* a : p.getParameters())
                if (auto* q = dynamic_cast<juce::AudioProcessorParameterWithID*>(a))
                    if (auto* b = o.apvts.getParameter(q->paramID); b && std::abs(b->getValue() - q->getValue()) > 1e-4f) { fail("saved and opened: parameter " + q->paramID + " " + juce::String(q->getValue(), 3) + " / " + juce::String(b->getValue(), 3)); break; }
            for (int s = 0; s < 16; ++s) for (int i = 0; i < 16 * 24 + 32; ++i) if (p.sceneValue(s, i) != o.sceneValue(s, i)) { fail("saved and opened: scene " + juce::String(s + 1) + " slot " + juce::String(i)); s = 16; break; }
        }
        {   // the kit taken and loaded back
            const auto k = p.captureMdKit();
            o.loadMdKit("soak", k, "SOAK");
            o.syncMachineSideEffects();
            const auto b = o.captureMdKit();
            juce::String w;
            for (int t = 0; t < 16 && w.isEmpty(); ++t) {
                if (k.model(t) != b.model(t)) w = "machine";
                if (k.levels[t] != b.levels[t]) w = "level";
                for (int q = 0; q < 24; ++q) if (k.params[t][q] != b.params[t][q]) w = "param " + juce::String(q) + " " + juce::String(int(k.params[t][q])) + " / " + juce::String(int(b.params[t][q]));
                for (int q = 0; q < 5; ++q) if (k.lfos[t][q] != b.lfos[t][q]) w = "LFO byte " + juce::String(q);
                if (k.trigGroups[t] != b.trigGroups[t] || k.muteGroups[t] != b.muteGroups[t]) w = "groups";
                if (w.isNotEmpty()) w = "T" + juce::String(t + 1) + " " + w;
            }
            if (w.isNotEmpty()) fail("a kit loaded back: " + w);
        }
    }
    std::printf("  %s %d rounds of 60 actions from seed %d, %d problems (%ld edits, %ld trigs, %ld lock rows, %ld extras)\n", fails ? "FAIL" : "ok  ", rounds, firstSeed, fails, edits, trigs, locks, extras);
    if (trigs < rounds * 4 || extras < rounds / 4 || edits < rounds * 5) { ++fails; std::printf("  FAIL the hands hardly did anything: the checks mean nothing\n"); }
    std::printf(fails ? "SOAK TEST FAILED (%d)\n" : "SOAK TEST OK\n", fails);
    return fails ? 1 : 0;
}

} // namespace mnm::plugin::md::test
