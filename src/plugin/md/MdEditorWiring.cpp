// The editor's wiring: what each of its parts (the strip, the keys, the bar, the panels) asks of it
#include "MdEditorInternal.h"
#include "Transfer.h"
#include <cmath>

namespace mnm::plugin::md {

namespace {
// a step's extra (kind 0 condition, 1 micro-timing, 2 retrig) and how the STEP box says it
void setStepExtra(mnm::mddump::Pattern& x, int t, int s, int kind, int v)
{
    if (kind == 0) x.cond[t][s] = uint8_t(v);
    else if (kind == 1) x.micro[t][s] = int8_t(v);
    else if (kind == 2) x.retrig[t][s] = uint8_t(v);
    else x.soundLock[t][s] = uint8_t(v);
}
juce::String extraText(int kind, int v)
{
    if (kind == 0) return v ? juce::String(mnm::mddump::conditionName(v)) : juce::String("NO COND");   // (the box fits ~8)
    if (kind == 1) return juce::String(v > 0 ? "+" : "") + juce::String(v) + "/24";
    if (kind == 3) return v ? "POOL " + juce::String(v) : juce::String("OWN SND");
    return v ? juce::String(mnm::mddump::retrigName(uint8_t(v))) : juce::String("NO RTRG");
}
}

// The kit strip: the kit / sound arrows, lists and SAVE
void MdEditor::wireStrip()
{
    m_strip.onPart = [this](MdKitStrip::Part part) {
        if (part == MdKitStrip::KitPrev || part == MdKitStrip::KitNext || part == MdKitStrip::Kit) m_browseKits = true;
        if (part == MdKitStrip::SoundPrev || part == MdKitStrip::SoundNext || part == MdKitStrip::Sound) m_browseKits = false;
        grabKeyboardFocus();
        const bool wasKits = m_drop.isVisible() && m_drop.showingKits(), wasSounds = m_drop.isVisible() && !m_drop.showingKits();
        m_drop.setVisible(false);
        m_strip.setOpen(MdKitStrip::None);
        switch (part) {
            case MdKitStrip::KitPrev:   stepKit(-1); break;
            case MdKitStrip::KitNext:   stepKit(1); break;
            case MdKitStrip::Kit:       if (!wasKits) openKitList(); break;
            case MdKitStrip::KitSave:
                m_saveDialog.onSave = [this](const juce::String& name, bool into, bool asVersion) { return saveKit(name, into, asVersion); };
                m_saveDialog.open("SAVE KIT", m_proc.kitName().isEmpty() ? juce::String("NEW KIT") : m_proc.kitName(), slotText(m_lib->projectSlotOfKit(m_proc.loadedKitKey())),
                                  m_proc.loadedKitKey().isNotEmpty() ? m_proc.kitName() : juce::String());
                break;
            case MdKitStrip::SoundPrev: stepSound(-1); break;
            case MdKitStrip::SoundNext: stepSound(1); break;
            case MdKitStrip::Sound:     if (!wasSounds) openSoundList(); break;
            case MdKitStrip::SoundSave:
                m_saveDialog.onSave = [this](const juce::String& name, bool into, bool asVersion) { return saveSound(name, into, asVersion); };
                m_saveDialog.open("SAVE SOUND T" + juce::String(m_track + 1), soundDisplayName(m_track).isEmpty() || soundDisplayName(m_track) == "-" ? juce::String("NEW SOUND") : soundDisplayName(m_track),
                                  slotText(m_lib->projectSlotOfSound(m_proc.loadedSoundKey(m_track))));
                break;
            case MdKitStrip::Library:   if (m_panel.isOpen()) m_panel.close(); else { m_picker.close(false); m_panel.open(); } break;
            case MdKitStrip::None: break;
        }
    };
}

// The library panel and the kit / sound dropdown
void MdEditor::wireLibrary()
{
    m_panel.currentKit = [this] { return m_proc.loadedKitKey(); };
    m_panel.currentSound = [this] { return m_proc.loadedSoundKey(m_track); };
    m_panel.selectedTrack = [this] { return m_track; };
    m_panel.loadKit = [this](const juce::String& key) { loadKitKey(key); };
    m_panel.loadSound = [this](const juce::String& key) { loadSoundKey(m_track, key); };
    m_panel.loadPatternKit = [this](const juce::String& key) {
        if (const auto* p = m_lib->model().mdCatalog().pattern(key.toStdString()); p && !p->kitId.empty()) loadKitKey(juce::String(p->kitId));
        else m_panel.message = "THIS PATTERN'S KIT SLOT IS EMPTY";
    };
    m_panel.audition = [this](const juce::String& key, MdLibraryPanel::Tab kind) { audition(key, int(kind)); };
    m_panel.isPlaying = [this](const juce::String& key) { return m_proc.previewKey() == key; };
    m_panel.looping = [this] { return m_proc.previewLoop(); };
    m_panel.toggleLoop = [this] { m_proc.previewSetLoop(!m_proc.previewLoop()); };
    m_panel.patternMidiFile = [this](const juce::String& key) {
        const auto& cat = m_lib->model().mdCatalog();
        const auto* p = cat.pattern(key.toStdString());
        if (!p) return juce::File();
        const auto* k = cat.kit(p->kitId);
        return mnm::library::writeMdPatternMidiDragFile(k ? &k->kit : nullptr, p->pattern, juce::String(p->name).replace(" ", "-"), -1);
    };
    m_panel.onSoundDragging = [this](juce::Point<int> screen) { m_keys.setDropTarget(m_keys.trackAt(m_keys.getLocalPoint(nullptr, screen))); };
    m_panel.onSoundDropped = [this](const juce::String& key, juce::Point<int> screen) {
        m_keys.setDropTarget(-1);
        const int t = m_keys.trackAt(m_keys.getLocalPoint(nullptr, screen));
        if (t >= 0) { loadSoundKey(t, key); if (t != m_track) selectTrack(t); }
    };
    m_panel.onOpenChanged = [this](bool open) { m_strip.setLibraryOpen(open); };
    m_drop.onLoadKit = [this](const KitEntry& e) { m_browseKits = true; loadKit(e); };
    m_drop.onLoadSound = [this](const SoundEntry& e) { m_browseKits = false; loadSound(e); };
    m_drop.onImport = [this] { importSyx(); };
    m_drop.onAudition = [this](const juce::String& key, bool kit) { audition(key, kit ? int(MdLibraryPanel::Kits) : int(MdLibraryPanel::Sounds)); };
    m_drop.isPlaying = [this](const juce::String& key) { return m_proc.previewKey() == key; };
    m_drop.onClosed = [this] { m_strip.setOpen(MdKitStrip::None); if (isShowing()) grabKeyboardFocus(); };
    m_drop.looping = [this] { return m_proc.previewLoop(); };
    m_drop.toggleLoop = [this] { m_proc.previewSetLoop(!m_proc.previewLoop()); };
    m_drop.onLibrary = [this](bool kits) {
        m_picker.close(false);
        m_panel.open();
        m_panel.setTab(kits ? MdLibraryPanel::Kits : MdLibraryPanel::Sounds);
    };
}

// The track keys: steps, painting, marks, mutes, the held step's locks
void MdEditor::wireKeys()
{
    m_keys.onStep = [this](int s) {
        const int t = m_track;
        bool removed = false;
        doEdit(editSlot(), "step " + juce::String(s + 1), [&](mnm::mddump::Pattern& p) {
            if ((p.trigs[t] >> s) & 1) { p.trigs[t] &= ~(1ull << s); p.clearStepLocks(t, s); p.clearStepExtras(t, s); removed = true; }
            else p.trigs[t] |= 1ull << s;
        });
        if (removed) holdSteps(m_heldSet & ~(1ull << s));
        refreshGrid();
    };
    m_keys.onPaint = [this](int s, bool on, bool first) {   // one stroke = one undo step
        if (first) ++m_paintStroke;
        const int t = m_track;
        const auto before = m_proc.bankPattern(editSlot());
        const bool lockTrig = before && ((before->lockTrigs[t] >> s) & 1);
        if (lockTrig && !first) return;   // a stroke passes over trigless locks
        doEdit(editSlot(), lockTrig ? "clear trigless lock" : on ? "paint steps" : "erase steps", [&](mnm::mddump::Pattern& p) {
            if (lockTrig) { p.lockTrigs[t] &= ~(1ull << s); p.clearStepLocks(t, s); p.clearStepExtras(t, s); }   // a click on one takes it off
            else if (on) p.trigs[t] |= 1ull << s;
            else { p.trigs[t] &= ~(1ull << s); p.clearStepLocks(t, s); p.clearStepExtras(t, s); }
        }, 20000 + (m_paintStroke & 0xFFFF));
        if (!on) holdSteps(m_heldSet & ~(1ull << s));
        refreshGrid();
    };
    m_keys.onHold = [this](int s) { holdStep(m_heldSet == (1ull << s) ? -1 : s); };   // the only held step again: let go
    m_keys.onHoldAdd = [this](int s) { holdSteps(m_heldSet ^ (1ull << s), m_heldStep); };
    m_keys.onHoldRange = [this](int a, int b) {
        uint64_t m = 0;
        for (int s = juce::jmin(a, b); s <= juce::jmax(a, b); ++s) m |= 1ull << s;
        holdSteps(m, a);
    };
    m_keys.onFlag = [this](int s, int f) { flipStepFlag(s, f); };
    m_keys.onMarkPaint = [this](int s, int f, bool on, bool first) {   // one stroke = one undo step
        if (first) ++m_paintStroke;
        static const char* const names[3] = {"accent", "slide", "swing"};
        const int t = m_track;
        doEdit(editSlot(), names[f], [&](mnm::mddump::Pattern& p) {
            uint32_t all[3] = {p.accentEditAll, p.slideEditAll, p.swingEditAll};
            uint64_t* global[3] = {&p.accent, &p.slide, &p.swing};
            uint64_t* own[3] = {&p.accentPerTrack[t], &p.slidePerTrack[t], &p.swingPerTrack[t]};
            uint64_t& m = *(all[f] ? global[f] : own[f]);
            const uint64_t steps = heldTargets(s);   // a held step: every held step
            if (on) m |= steps; else m &= ~steps;
        }, 20000 + (m_paintStroke & 0xFFFF));
        refreshGrid();
    };
    m_keys.onExtraPaint = [this](int s, int kind, bool on, bool first) {   // one stroke = one undo step
        if (first) ++m_paintStroke;
        const int t = m_track;
        const auto p = m_proc.bankPattern(editSlot());
        const uint64_t owners = p ? (kind == 0 ? p->trigs[t] | p->lockTrigs[t] : p->trigs[t]) : 0;   // (a condition: a trigless lock's too)
        if (!((owners >> s) & 1)) { if (first) flash("NO TRIG"); return; }   // extras belong to a trig
        static const char* const names[4] = {"condition", "micro-timing", "retrig", "sound lock"};
        const int v = on ? m_lastExtra[size_t(kind)] : 0;
        const uint64_t steps = heldTargets(s) & owners;   // a held step: every held step (with a trig)
        doEdit(editSlot(), names[kind], [&](mnm::mddump::Pattern& x) { for (int q = 0; q < 64; ++q) if ((steps >> q) & 1) setStepExtra(x, t, q, kind, v); }, 20000 + (m_paintStroke & 0xFFFF));
        refreshGrid();
    };
    m_keys.onExtraWheel = [this](int s, int kind, int delta, bool alt) {   // the value, as a knob turned on a held trig
        const int t = m_track;
        const auto p = m_proc.bankPattern(editSlot());
        namespace dd = mnm::mddump;
        if (p && kind == 0 && alt) {   // CONDITION, Shift+wheel: the track's own condition (for its trigs without one)
            const int c = juce::jlimit(0, dd::kCondAlways - 1, int(p->trackCond[t]) + delta);
            doEdit(editSlot(), "track condition", [&](dd::Pattern& x) { x.trackCond[t] = uint8_t(c); }, 48002);
            flash("T" + juce::String(t + 1) + " " + (c ? juce::String(dd::conditionName(c)) : juce::String("NO COND")));
            refreshGrid();
            return;
        }
        const uint64_t owners = p ? (kind == 0 ? p->trigs[t] | p->lockTrigs[t] : p->trigs[t]) : 0;
        if (!((owners >> s) & 1)) { flash("NO TRIG"); return; }
        int v = kind == 0 ? p->cond[t][s] : kind == 1 ? p->micro[t][s] : kind == 2 ? p->retrig[t][s] : p->soundLock[t][s];
        if (kind == 3) v = v == 0 ? m_lastExtra[3] : juce::jlimit(1, dd::kPoolSlots, v + delta);
        else if (kind == 0) v = v == 0 ? m_lastExtra[0] : juce::jlimit(0, dd::kConditions - 1, v + delta);
        else if (kind == 1) v = juce::jlimit(-23, 23, v + delta);
        else if (v == 0) v = m_lastExtra[2];
        else if (alt) v = dd::makeRetrig(dd::retrigRate(uint8_t(v)), dd::retrigSteps(uint8_t(v)) + delta);   // Shift: its length
        else v = dd::makeRetrig(juce::jlimit(0, 7, dd::retrigRate(uint8_t(v)) + delta), dd::retrigSteps(uint8_t(v)));
        if (v != 0) m_lastExtra[size_t(kind)] = v;   // the next click sets this
        static const char* const names[4] = {"condition", "micro-timing", "retrig", "sound lock"};
        doEdit(editSlot(), names[kind], [&](dd::Pattern& x) {
            const uint64_t steps = heldTargets(s) & (kind == 0 ? x.trigs[t] | x.lockTrigs[t] : x.trigs[t]);
            for (int q = 0; q < 64; ++q) if ((steps >> q) & 1) setStepExtra(x, t, q, kind, v);
        }, 40000 + kind * 64 + s);
        flash(kind == 3 ? poolSay(v) : extraText(kind, v));
        refreshGrid();
    };
    m_keys.onGenClick = [this](int key, bool shift, bool alt) {
        m_gen.mode = alt ? 3 : shift ? 2 : 1;
        m_gen.n = key + 1;
        if (shift) m_gen.seed = juce::Random::getSystemRandom().nextInt64();   // every click another roll
        genApply((alt ? "EVERY " : shift ? "RANDOM " : "EVEN ") + juce::String(key + 1));
    };
    m_keys.onGenWheel = [this](int dir) { m_gen.rot += dir; genApply("ROT " + juce::String(m_gen.rot > 0 ? "+" : "") + juce::String(m_gen.rot)); };
    m_keys.onGenClick2 = [this](int key) {   // the second generator (EVEN's the first): key n = n pulses, again = off
        if (m_gen.slot != editSlot() || m_gen.track != m_track) genBegin();
        if (m_gen.mode != 1) { m_gen.mode = 1; m_gen.n = 1; m_gen.rot = 0; }   // with no first yet: one pulse
        m_gen.n2 = m_gen.n2 == key + 1 ? 0 : key + 1;
        genApply(euclidSay());
    };
    m_keys.onGenShiftWheel = [this](int dir) {
        if (m_gen.slot != editSlot() || m_gen.track != m_track) genBegin();
        if (m_gen.mode != 1 || !m_gen.n2) { flash("NO GEN 2"); return; }
        m_gen.rot2 += dir;
        genApply("ROT2 " + juce::String(m_gen.rot2 > 0 ? "+" : "") + juce::String(m_gen.rot2));
    };
    m_keys.onExtraAltWheel = [this](int s, int kind, int delta) {
        namespace dd = mnm::mddump;
        const int t = m_track;
        const auto p = m_proc.bankPattern(editSlot());
        if (!p) return;
        if (kind == 0) {   // CONDITION: what the trig's condition decides: its sound and locks, its sound, its locks
            if (!((p->trigs[t] >> s) & 1)) { flash("NO TRIG"); return; }
            const int m = (int(p->condMode[t][s]) + (delta > 0 ? 1 : 2)) % 3;
            doEdit(editSlot(), "condition target", [&](dd::Pattern& x) {
                const uint64_t steps = heldTargets(s) & x.trigs[t];
                for (int q = 0; q < 64; ++q) if ((steps >> q) & 1) x.condMode[t][q] = uint8_t(m);
            }, 48003 + s);
            static const char* const say[3] = {"COND: TRIG+LOCKS", "COND: TRIG ONLY", "COND: LOCKS ONLY"};
            flash(say[m]);
        } else if (kind == 1) {   // TIME: the track's speed (slowest to fastest)
            static const int order[dd::kTrackSpeeds] = {6, 5, 4, 3, 0, 2, 1};
            int i = 0;
            while (i < dd::kTrackSpeeds - 1 && order[i] != p->trackSpeed[t]) ++i;
            const int code = order[juce::jlimit(0, dd::kTrackSpeeds - 1, i + delta)];
            doEdit(editSlot(), "track speed", [&](dd::Pattern& x) { x.trackSpeed[t] = uint8_t(code); }, 46000 + t);
            flash("T" + juce::String(t + 1) + " SPD " + juce::String(dd::trackSpeedName(code)));
        } else if (kind == 2) {   // RETRIG: its fade, 8 at a time (-63 out to silence .. +63 in from it)
            if (!((p->trigs[t] >> s) & 1) || !p->retrig[t][s]) { flash("NO RTRG"); return; }
            const int f = juce::jlimit(-63, 63, int(p->retrigFade[t][s]) + 8 * delta);
            doEdit(editSlot(), "retrig fade", [&](dd::Pattern& x) {
                const uint64_t steps = heldTargets(s) & x.trigs[t];
                for (int q = 0; q < 64; ++q) if (((steps >> q) & 1) && x.retrig[t][q]) x.retrigFade[t][q] = int8_t(f);
            }, 47000 + s);
            flash(f == 0 ? juce::String("FADE OFF") : f < 0 ? "FADE OUT " + juce::String(-f) : "FADE IN " + juce::String(f));
        }
        refreshGrid();
    };
    m_keys.onLaneSet = [this](int s, int v, bool first) {   // one stroke = one undo step
        if (first) ++m_paintStroke;
        const int t = m_track, q = m_laneParam;
        const auto p = m_proc.bankPattern(editSlot());
        if (!p || !(((p->trigs[t] | p->lockTrigs[t]) >> s) & 1)) { if (first) flash("NO TRIG"); return; }   // a lock belongs to a trig (or a trigless lock)
        bool full = false;
        doEdit(editSlot(), "lock lane", [&](mnm::mddump::Pattern& x) { full = !x.setLock(t, q, s, v); }, 20000 + (m_paintStroke & 0xFFFF));
        flash(full ? juce::String("LOCKFULL") : laneName() + " " + juce::String(v));
        if (m_heldSet) for (auto* pg : {&m_syn, &m_fx, &m_routing, &m_lfo}) pg->pull();
    };
    m_keys.onLaneRamp = [this](int s0, int v0, int s1, int v1) {   // a straight line over the trigs between
        const int t = m_track, q = m_laneParam;
        if (s0 == s1) return;
        doEdit(editSlot(), "lock ramp", [&](mnm::mddump::Pattern& x) {
            for (int s = juce::jmin(s0, s1); s <= juce::jmax(s0, s1); ++s)
                if (((x.trigs[t] | x.lockTrigs[t]) >> s) & 1) x.setLock(t, q, s, juce::jlimit(0, 127, v0 + int(std::lround(double(v1 - v0) * (s - s0) / (s1 - s0)))));
        }, 20000 + (m_paintStroke & 0xFFFF));
        flash(juce::String(v0) + ">" + juce::String(v1));
    };
    m_keys.onLaneClear = [this](int s, bool first) {
        if (first) ++m_paintStroke;
        const int t = m_track, q = m_laneParam;
        doEdit(editSlot(), "clear lock", [&](mnm::mddump::Pattern& x) { x.clearLock(t, q, s); }, 20000 + (m_paintStroke & 0xFFFF));
        refreshGrid();
    };
    m_keys.onLaneWheel = [this](int s, int delta) {
        const int t = m_track, q = m_laneParam;
        const auto p = m_proc.bankPattern(editSlot());
        if (!p || !(((p->trigs[t] | p->lockTrigs[t]) >> s) & 1)) { flash("NO TRIG"); return; }
        const int row = p->lockRow(t, q);
        const int v = juce::jlimit(0, 127, (row >= 0 && p->locks[row][s] <= 127 ? int(p->locks[row][s]) : laneKitValue()) + delta);
        doEdit(editSlot(), "lock lane", [&](mnm::mddump::Pattern& x) { x.setLock(t, q, s, v); }, 45000 + s);
        flash(laneName() + " " + juce::String(v));
    };
    m_keys.onTrackLen = [this](int s) {   // EXTRAS: the track loops at this step (again, or the pattern's last: off)
        if (!m_proc.extrasOn()) { flash("XTRA OFF"); return; }
        const int t = m_track;
        int now = 0;
        doEdit(editSlot(), "track length", [&](mnm::mddump::Pattern& x) {
            const int want = s + 1;
            x.trackLen[t] = uint8_t(want == x.trackLen[t] || want >= juce::jlimit(1, 64, int(x.length)) ? 0 : want);
            now = x.trackLen[t];
        });
        flash("T" + juce::String(t + 1) + (now ? " L=" + juce::String(now) : juce::String(" L=PTN")));
    };
    m_keys.onSelect = [this](int t) { selectTrack(t); };
    m_keys.onMuteKey = [this](int t) { toggleMute(t); };
    m_keys.onMuteQueue = [this](int t) { m_muteQueue ^= uint16_t(1u << t); m_keys.setMuteQueue(m_muteQueue); };
    m_keys.stepLocks = [this](int step) {   // "PTCH 90, DEC 40": the selected track's locks on that step
        const auto p = m_proc.bankPattern(editSlot());
        juce::String s;
        if (!p || step < 0 || step >= 64) return s;
        for (int q = 0; q < 24; ++q) {
            const int row = p->lockRow(m_track, q);
            if (row < 0 || p->locks[row][step] > 127) continue;
            juce::String name = q < 24 ? juce::String(q) : juce::String();
            if (auto* prm = m_proc.apvts.getParameter(trackParamId(m_track, q))) name = prm->getName(32).fromFirstOccurrenceOf(" ", false, false);
            if (s.isNotEmpty()) s << ", ";
            s << name << " " << int(p->locks[row][step]);
        }
        return s;
    };
    m_keys.onStepMenu = [this](int s) { stepMenu(s); };
    m_keys.onPress = [this](int t) { if (t != m_track) selectTrack(t); m_proc.auditionTrack(t); };
    m_keys.onMute = [this](int t) {
        if (auto* p = m_proc.apvts.getParameter(muteId(t))) { p->beginChangeGesture(); p->setValueNotifyingHost(p->getValue() >= 0.5f ? 0.0f : 1.0f); p->endChangeGesture(); }
        timerCallback();
    };
    m_keys.onLock = [this](int t) { m_proc.setTrackLocked(t, !m_proc.trackLocked(t)); timerCallback(); };
}

// The knob pages' Alt + turn
void MdEditor::wireAltTurn()
{
    // Alt + turn: the parameter on every track (as the MD's FUNCTION + knob; not MID, RAM-R or CTR tracks)
    auto everyTrack = [this](std::function<juce::String(int, int)> id) {
        return [this, id](int k, int v) {
            for (int u = 0; u < kTracks; ++u) {
                const int mid = m_proc.machineIdOf(u);
                if (u == m_track || isMidMachine(mid) || isCtrMachine(mid) || mid == 160 || mid == 161 || mid == 165 || mid == 166) continue;
                if (auto* p = m_proc.apvts.getParameter(id(u, k))) p->setValueNotifyingHost(p->convertTo0to1(float(v)));
            }
            flash("ALL TRACKS");
        };
    };
    m_syn.onAltTurn = everyTrack([](int u, int k) { return knobId(u, k); });
    m_fx.onAltTurn = everyTrack([](int u, int k) { return fxId(u, k); });
    m_routing.onAltTurn = everyTrack([](int u, int k) {
        static juce::String (* const ids[6])(int) = {distId, volId, panId, delId, revId, routeId};
        return k < 6 ? ids[k](u) : juce::String();
    });
    m_lfo.onAltTurn = everyTrack([](int u, int k) { return lfoId(u, k); });
}

// The sequencer bar
void MdEditor::wireSeqBar()
{
    m_seqBar.onPart = [this](MdSeqBar::Part p) {
        switch (p) {
            case MdSeqBar::Play: {
                if (m_proc.hostPlaying()) return;
                const bool on = !m_proc.internalPlay();
                if (on)   // the sequencer has to be on to play
                    if (auto* a = m_proc.apvts.getParameter(seqId()); a && a->getValue() < 0.5f) a->setValueNotifyingHost(1.0f);
                m_proc.setInternalPlay(on);
                break;
            }
            case MdSeqBar::Grid: if (m_sceneMode) toggleScenes(); else toggleGrid(); break;
            case MdSeqBar::Mix: toggleMixer(); break;
            case MdSeqBar::Seq: toggleSeqView(); break;
            case MdSeqBar::Edit: doublePattern(); return;
            case MdSeqBar::DelPg: deletePage(juce::jlimit(0, 3, m_gridPage)); return;
            case MdSeqBar::Rec: m_proc.setRecord(!m_proc.recordArmed()); if (m_proc.recordArmed()) seqOn(); break;
            case MdSeqBar::Mute: toggleMute(m_track); break;
            case MdSeqBar::TrkPrev: selectTrack((m_track + kTracks - 1) % kTracks); break;
            case MdSeqBar::TrkNext: selectTrack((m_track + 1) % kTracks); break;
            case MdSeqBar::PtnPrev: case MdSeqBar::PtnNext:
                if (auto* a = m_proc.apvts.getParameter(patternId())) {
                    const int v = (editSlot() + (p == MdSeqBar::PtnNext ? 1 : 127)) % 128;
                    a->setValueNotifyingHost(a->convertTo0to1(float(v)));
                    holdStep(-1);
                }
                break;
            default: break;
        }
        refreshGrid();
    };
    m_seqBar.onDragOut = [this](MdSeqBar::Part p) { dragOutClip(p == MdSeqBar::Trk); };
    m_seqBar.onXfade = [this](float v) {
        if (auto* a = m_proc.apvts.getParameter(xfadeId())) a->setValueNotifyingHost(a->convertTo0to1(v));
        refreshGrid();
    };
    m_keys.onSceneHold = [this](int s) { holdScene(m_heldScene == s ? -1 : s); };
    m_keys.onSceneA = [this](int s) { if (auto* a = m_proc.apvts.getParameter(sceneAId())) a->setValueNotifyingHost(a->convertTo0to1(float(s + 1))); refreshGrid(); };
    m_keys.onSceneB = [this](int s) { if (auto* a = m_proc.apvts.getParameter(sceneBId())) a->setValueNotifyingHost(a->convertTo0to1(float(s + 1))); refreshGrid(); };
    m_keys.onSceneMenu = [this](int s) { sceneMenu(s); };
    m_seqBar.onEditClick = [this](MdSeqBar::Part p, int page, const juce::ModifierKeys& mods) {
        if (p == MdSeqBar::Grid) { toggleScenes(); return; }   // Shift + GRID: SCENES
        if (p == MdSeqBar::PtnPrev || p == MdSeqBar::PtnNext) {   // Shift + the PTN arrows: the chain grows / shrinks
            if (!mods.isShiftDown()) return;
            auto ch = m_proc.chain();
            if (ch.empty()) ch.push_back(editSlot());
            if (p == MdSeqBar::PtnNext) ch.push_back((ch.back() + 1) % 128);
            else if (!ch.empty()) ch.pop_back();
            if (ch.size() > 16) ch.resize(16);
            seqOn();
            m_proc.setChain(ch);
            flash(ch.size() > 1 ? "CHAIN " + juce::String(int(ch.size())) : juce::String("NO CHAIN"));
            return;
        }
        const int op = mods.isAltDown() ? 2 : (mods.isCommandDown() || mods.isCtrlDown()) ? 1 : 0;   // Alt clear, Ctrl paste, Shift copy
        if (p == MdSeqBar::Pages) pageOp(op, page);
        else if (p == MdSeqBar::Trk) trackOp(op);
        else if (p == MdSeqBar::Ptn) patternOp(op);
    };
    m_seqBar.onPage = [this](int page) { m_gridPage = page; m_pagePinned = m_proc.seqPlaying(); refreshGrid(); };
}

// The mixer
// The SEQ view: its edits are the track keys' own (GRID's), on the touched row's track, which is selected first
void MdEditor::wireSeqView()
{
    auto& v = m_seqView;
    v.row = [this](int t) {
        MdSeqView::Row r;
        const int mi = juce::jlimit(0, kNumMachines - 1, int(std::lround(m_proc.apvts.getRawParameterValue(machineId(t))->load())));
        r.family = familyOf(mi);
        r.machine = shortOf(mi);
        r.mute = m_proc.apvts.getRawParameterValue(muteId(t))->load() >= 0.5f;
        r.solo = m_proc.soloed(t);
        r.selected = t == m_track;
        r.play = playingStepOf(t);
        return r;
    };
    v.pattern = [this] { return m_proc.bankPattern(editSlot()); };
    v.patternName = [this] { return juce::String(kPatternNames[juce::jlimit(0, 127, editSlot())]); };
    v.extras = [this] { return m_proc.extrasOn(); };
    v.playStep = [this] { return m_proc.seqPlaying() && m_proc.seqPattern() == editSlot() ? m_proc.seqStep() : -1; };
    v.touch = [this](int t) { if (t != m_track) selectTrack(t); };
    v.onToggle = [this](int t, int what) {
        if (what == 0) toggleMute(t);
        else if (what == 1) m_proc.setSolo(t, !m_proc.soloed(t));
        else { if (t != m_track) selectTrack(t); m_proc.auditionTrack(t); }
        refreshGrid();
    };
    v.onSetting = [this](int t, int what, int delta) { seqSetting(t, what, delta); };
    v.onPaint = [this](int s, bool on, bool first) { if (m_keys.onPaint) m_keys.onPaint(s, on, first); };
    v.onMarkPaint = [this](int s, int f, bool on, bool first) { if (m_keys.onMarkPaint) m_keys.onMarkPaint(s, f, on, first); };
    v.onLockSet = [this](int s, int val, bool first) { if (m_keys.onLaneSet) m_keys.onLaneSet(s, val, first); };
    v.onLockClear = [this](int s, bool first) { if (m_keys.onLaneClear) m_keys.onLaneClear(s, first); };
    v.onLockWheel = [this](int s, int d) { if (m_keys.onLaneWheel) m_keys.onLaneWheel(s, d); };
    v.lockParam = [this] { return m_laneParam; };
    v.lockName = [this] { return laneName().toUpperCase(); };
    v.lockKit = [this](int) { return laneKitValue(); };
    v.onLockParam = [this](int dir) { m_laneParam = (m_laneParam + dir + 24) % 24; flash("LOCK " + laneName().toUpperCase()); };
    v.onExtraPaint = [this](int s, int kind, bool on, bool first) { if (m_keys.onExtraPaint) m_keys.onExtraPaint(s, kind, on, first); };
    v.onExtraWheel = [this](int s, int kind, int d, bool shift) { if (m_keys.onExtraWheel) m_keys.onExtraWheel(s, kind, d, shift); };
    v.onExtraAltWheel = [this](int s, int kind, int d) { if (m_keys.onExtraAltWheel) m_keys.onExtraAltWheel(s, kind, d); };
    v.say = [this](const juce::String& s) { flash(s); };
    v.onClose = [this] { refreshGrid(); grabKeyboardFocus(); };
}

void MdEditor::seqSetting(int t, int what, int delta)
{
    namespace dd = mnm::mddump;
    if (!m_proc.extrasOn()) { flash("XTRA OFF"); return; }
    const auto p = m_proc.bankPattern(editSlot());
    if (!p) return;
    const int len = juce::jlimit(1, 64, int(p->length));
    juce::String said;
    if (what == 0) {   // LEN: 1 .. the pattern's (the pattern's = none of its own)
        const int now = p->trackLen[t] > 0 && p->trackLen[t] < len ? int(p->trackLen[t]) : len;
        const int want = delta == 0 ? len : juce::jlimit(1, len, now + delta);
        doEdit(editSlot(), "track length", [&](dd::Pattern& x) { x.trackLen[t] = uint8_t(want >= len ? 0 : want); }, 46100 + t);
        said = "T" + juce::String(t + 1) + (want >= len ? juce::String(" L=PTN") : " L=" + juce::String(want));
    } else if (what == 1) {   // SPD: slowest to fastest, as TIME's Alt+wheel
        static const int order[dd::kTrackSpeeds] = {6, 5, 4, 3, 0, 2, 1};
        int i = 0;
        while (i < dd::kTrackSpeeds - 1 && order[i] != p->trackSpeed[t]) ++i;
        const int code = delta == 0 ? 0 : order[juce::jlimit(0, dd::kTrackSpeeds - 1, i + delta)];
        doEdit(editSlot(), "track speed", [&](dd::Pattern& x) { x.trackSpeed[t] = uint8_t(code); }, 46000 + t);
        said = "T" + juce::String(t + 1) + " SPD " + juce::String(dd::trackSpeedName(code));
    } else {   // DIR: FWD REV PING RND, round
        const int d = delta == 0 ? dd::kDirForward : (int(p->trackDir[t]) + delta % dd::kTrackDirs + dd::kTrackDirs) % dd::kTrackDirs;
        doEdit(editSlot(), "track direction", [&](dd::Pattern& x) { x.trackDir[t] = uint8_t(d); }, 46200 + t);
        said = "T" + juce::String(t + 1) + " " + juce::String(dd::trackDirName(d));
    }
    flash(said);
    refreshGrid();
}

int MdEditor::playingStepOf(int t) const
{
    if (!m_proc.seqPlaying() || m_proc.seqPattern() != editSlot() || m_proc.seqStep() < 0) return -1;
    const auto p = m_proc.bankPattern(editSlot());
    if (!p) return -1;
    const int len = juce::jlimit(1, 64, int(p->length));
    if (!m_proc.extrasOn() || m_proc.seqPosition() < 0) return m_proc.seqStep();
    const int own = p->trackLen[t] > 0 && p->trackLen[t] < len ? int(p->trackLen[t]) : len;
    if (own == len && !p->trackSpeed[t] && !p->trackDir[t]) return m_proc.seqStep();
    const double sc = mnm::md::PatternPlayer::trackStepClocks(*p, t, true);
    const auto k = int64_t(std::floor(m_proc.seqPosition() / sc + 1e-9));
    return mnm::md::PatternPlayer::directed(k, own, p->trackDir[t], t);
}

void MdEditor::wireMixer()
{
    m_mixer.strip = [this](int t) {
        MdMixer::Strip s;
        const int mi = juce::jlimit(0, kNumMachines - 1, int(std::lround(m_proc.apvts.getRawParameterValue(machineId(t))->load())));
        s.family = familyOf(mi);
        s.machine = shortOf(mi);
        s.level = int(std::lround(m_proc.apvts.getRawParameterValue(levelId(t))->load()));
        s.pan = int(std::lround(m_proc.apvts.getRawParameterValue(panId(t))->load()));
        s.mute = m_proc.apvts.getRawParameterValue(muteId(t))->load() >= 0.5f;
        s.muteGroup = int(std::lround(m_proc.apvts.getRawParameterValue(muteGroupId(t))->load())) - 1;
        s.solo = m_proc.soloed(t);
        s.active = m_proc.trackActivity(t) > 0.012f;
        s.selected = t == m_track;
        s.peak = m_proc.trackPeak(t);
        return s;
    };
    m_mixer.set = [this](int t, MdMixer::What what, int v) {
        if (what == MdMixer::Select) { selectTrack(t); return; }
        if (what == MdMixer::Solo) { m_proc.setSolo(t, v != 0); return; }
        if (what == MdMixer::MuteGroup) {   // the same MUTG as the ROUTING page
            if (auto* p = m_proc.apvts.getParameter(muteGroupId(t))) { p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1(float(v + 1))); p->endChangeGesture(); }
            m_routing.pull(); m_routing.repaint();
            return;
        }
        auto* p = m_proc.apvts.getParameter(what == MdMixer::Level ? levelId(t) : what == MdMixer::Pan ? panId(t) : muteId(t));
        if (!p) return;
        const float to = what == MdMixer::Mute ? (v != 0 ? 1.0f : 0.0f) : p->convertTo0to1(float(v));
        if (what == MdMixer::Mute) p->beginChangeGesture();
        p->setValueNotifyingHost(to);
        if (what == MdMixer::Mute) { p->endChangeGesture(); refreshGrid(); }
    };
    m_mixer.gesture = [this](int t, MdMixer::What what, bool begin) {
        if (auto* p = m_proc.apvts.getParameter(what == MdMixer::Level ? levelId(t) : panId(t))) { if (begin) p->beginChangeGesture(); else p->endChangeGesture(); }
    };
    m_mixer.onClose = [this] { grabKeyboardFocus(); };
}

// The UW sample manager
void MdEditor::wirePoolPanel()
{
    m_poolPanel.setWantsKeyboardFocus(true);
    m_poolPanel.setTooltip("The sound pool: sounds a trig can play on its track (GRID with XTRA on: P, then click trigs). "
                           "STORE: the selected track's sound here. Enter / double-click: rename. Delete: clear. Space / PLAY: hear it");
    m_poolPanel.name = [this](int i) { const auto p = m_proc.soundPool(); return p->used[size_t(i)] ? juce::String(p->s[size_t(i)].name) : juce::String(); };
    m_poolPanel.track = [this] { return m_track; };
    m_poolPanel.onClose = [this] { grabKeyboardFocus(); refreshGrid(); };
    m_poolPanel.onSelect = [this](int i) { m_lastExtra[3] = i + 1; };   // what a click in the P window locks
    m_poolPanel.onStore = [this](int i) {
        const auto snd = m_proc.captureSound(m_track);
        mnm::mddump::PoolSound ps;
        ps.slot = i;
        ps.model = snd.model;
        std::memcpy(ps.params, snd.params, sizeof(ps.params));
        std::memcpy(ps.lfo, snd.lfo, sizeof(ps.lfo));
        ps.track = snd.track;
        const auto loaded = m_proc.loadedSoundName(m_track);
        ps.name = (loaded.isNotEmpty() ? loaded : juce::String(kMachines[machineIndexOf(int(snd.model & 0xFF))].name)).toUpperCase().substring(0, 16).toStdString();
        m_proc.setPoolSound(i, &ps);
        m_lastExtra[3] = i + 1;
        flash("T" + juce::String(m_track + 1) + " > POOL " + juce::String(i + 1));
        m_poolPanel.repaint();
    };
    m_poolPanel.onClear = [this](int i) { m_proc.setPoolSound(i, nullptr); m_poolPanel.repaint(); };
    m_poolPanel.onPlay = [this](int i) {
        if (!m_proc.soundPool()->used[size_t(i)]) { flash("EMPTY SLOT"); return; }
        m_proc.auditionPool(m_track, i);
    };
    m_poolPanel.onRename = [this](int i) {
        const auto pool = m_proc.soundPool();
        if (!pool->used[size_t(i)]) { flash("EMPTY SLOT"); return; }
        auto* aw = new juce::AlertWindow("Rename pool sound " + juce::String(i + 1), {}, juce::MessageBoxIconType::NoIcon, this);
        aw->addTextEditor("name", juce::String(pool->s[size_t(i)].name));
        aw->addButton("RENAME", 1, juce::KeyPress(juce::KeyPress::returnKey));
        aw->addButton("CANCEL", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        aw->enterModalState(true, juce::ModalCallbackFunction::create([this, aw, i](int r) {
            if (r == 1) {
                auto ps = m_proc.soundPool()->s[size_t(i)];
                ps.name = aw->getTextEditorContents("name").toUpperCase().substring(0, 16).toStdString();
                m_proc.setPoolSound(i, &ps);
            }
            m_poolPanel.repaint();
            m_poolPanel.grabKeyboardFocus();
        }), true);
    };
}

juce::String MdEditor::poolSay(int v) const
{
    if (v <= 0) return "OWN SND";
    const auto p = m_proc.soundPool();
    const bool used = v <= mnm::mddump::kPoolSlots && p->used[size_t(v - 1)];
    return "P" + juce::String(v) + " " + (used ? juce::String(p->s[size_t(v - 1)].name).substring(0, 6) : juce::String("EMPTY"));
}

void MdEditor::wireSamplePanel()
{
    m_samplePanel.setWantsKeyboardFocus(true);
    m_samplePanel.setTooltip("UW samples. Arrows: a slot. Enter / double-click: rename. Delete: clear. RAM 1-4: copy that recording here. RESAMPLE: the selected track's sound here");
    m_samplePanel.name = [this](int i) { return m_proc.sampleName(romSlotIndex(i)); };
    m_samplePanel.seconds = [this](int i) { return m_proc.sampleSeconds(romSlotIndex(i)); };
    m_samplePanel.ramSeconds = [this](int r) { return m_proc.ramSeconds(r); };
    m_samplePanel.memoryUsed = [this] { return m_proc.sampleMemoryUsed(); };
    m_samplePanel.onClose = [this] { grabKeyboardFocus(); };
    m_samplePanel.onClear = [this](int i) { m_proc.clearSample(romSlotIndex(i)); m_samplePanel.repaint(); };
    m_samplePanel.track = [this] { return m_track; };
    m_samplePanel.onResample = [this](int i) {   // the selected track's sound, rendered into the slot
        const auto err = m_proc.resampleTrack(m_track, romSlotIndex(i));
        flash(err.isNotEmpty() ? err.toUpperCase() : "T" + juce::String(m_track + 1) + " > ROM-" + juce::String(i + 1).paddedLeft('0', 2));
        m_samplePanel.repaint();
    };
    m_samplePanel.onRename = [this](int i) {
        const int slot = romSlotIndex(i);
        if (m_proc.sampleName(slot).isEmpty()) { flash("EMPTY SLOT"); return; }
        auto* aw = new juce::AlertWindow("Rename ROM-" + juce::String(i + 1).paddedLeft('0', 2), {}, juce::MessageBoxIconType::NoIcon, this);
        aw->addTextEditor("name", m_proc.sampleName(slot));
        aw->addButton("RENAME", 1, juce::KeyPress(juce::KeyPress::returnKey));
        aw->addButton("CANCEL", 0, juce::KeyPress(juce::KeyPress::escapeKey));
        aw->enterModalState(true, juce::ModalCallbackFunction::create([this, aw, slot](int r) {
            if (r == 1) { const auto err = m_proc.renameSample(slot, aw->getTextEditorContents("name")); if (err.isNotEmpty()) flash(err.toUpperCase()); }
            m_samplePanel.repaint();
            m_samplePanel.grabKeyboardFocus();
        }), true);
    };
    m_samplePanel.onCopyRam = [this](int ram, int i) {   // as the MD: the RAM machines start empty after (the memory reloads)
        const int slot = romSlotIndex(i);
        juce::AlertWindow::showOkCancelBox(juce::MessageBoxIconType::QuestionIcon, "RAM " + juce::String(ram + 1) + " to ROM-" + juce::String(i + 1).paddedLeft('0', 2),
            "Copy RAM " + juce::String(ram + 1) + "'s recording into ROM-" + juce::String(i + 1).paddedLeft('0', 2)
                + (m_proc.sampleName(slot).isNotEmpty() ? " (replacing " + m_proc.sampleName(slot) + ")" : juce::String())
                + "? The sample memory reloads, so the RAM machines start empty.",
            "COPY", "CANCEL", this, juce::ModalCallbackFunction::create([this, ram, slot](int r) {
                if (r != 1) return;
                const auto err = m_proc.copyRamToRom(ram, slot);
                flash(err.isNotEmpty() ? err.toUpperCase() : juce::String("COPIED TO ROM"));
                m_samplePanel.repaint();
            }));
    };
}

// The MIDI settings panel
void MdEditor::wireMidiPanel()
{
    m_midiPanel.get = [this] {
        const auto s = m_proc.midiSettings();
        MdMidiPanel::Values v;
        v.baseChannel = s.baseChannel; v.programChange = s.programChange; v.midiOut = s.midiOut; v.pcChannel = s.pcChannel;
        v.note.fill(-1);
        for (int n = 0; n < 128; ++n) { const int t = s.noteTrack[size_t(n)]; if (t >= 0 && t < kTracks && v.note[size_t(t)] < 0) v.note[size_t(t)] = n; }
        v.ptnMode = s.patternNoteMode;
        v.ctrlIn = s.ctrlIn ? 1 : 0;
        v.tempoOut = s.tempoOut ? 1 : 0;
        v.local = s.local ? 1 : 0;
        v.ctrlOut = s.ctrlOut ? 1 : 0;
        v.inTrack = s.inTrack; v.inGate = s.inGate; v.inSense = s.inSense; v.inMin = s.inMin; v.inMax = s.inMax;
        for (int n = 0; n < 128; ++n) {
            const int a = s.noteAction[size_t(n)];
            if (a == MdProcessor::kStartNote && v.startNote < 0) v.startNote = n;
            if (a == MdProcessor::kStopNote && v.stopNote < 0) v.stopNote = n;
        }
        // the pattern notes as FROM / BANK when they are a bank's 16 patterns on consecutive white keys, else CUSTOM
        int from = -1, count = 0;
        for (int n = 0; n < 128; ++n) if (s.noteAction[size_t(n)] >= 0 && s.noteAction[size_t(n)] < 128) { ++count; if (from < 0) from = n; }
        if (count > 0) {
            const int bank = s.noteAction[size_t(from)] / 16;
            bool regular = s.noteAction[size_t(from)] % 16 == 0;
            int n = from, k = 0;
            for (; regular && k < 16 && n < 128; ++n) {
                if (juce::MidiMessage::isMidiNoteBlack(n)) continue;
                regular = s.noteAction[size_t(n)] == bank * 16 + k;
                ++k;
            }
            v.ptnFrom = regular && k == count ? from : -2;
            v.ptnBank = regular ? bank : 0;
        }
        return v;
    };
    m_midiPanel.set = [this](const MdMidiPanel::Values& v) {
        auto s = m_proc.midiSettings();
        s.baseChannel = v.baseChannel; s.programChange = v.programChange; s.midiOut = v.midiOut; s.pcChannel = v.pcChannel;
        s.noteTrack.fill(-1);
        for (int t = 0; t < kTracks; ++t) if (v.note[size_t(t)] >= 0) s.noteTrack[size_t(v.note[size_t(t)])] = int8_t(t);
        s.patternNoteMode = v.ptnMode;
        s.ctrlIn = v.ctrlIn != 0;
        s.tempoOut = v.tempoOut != 0;
        s.local = v.local != 0;
        s.ctrlOut = v.ctrlOut != 0;
        s.inTrack = v.inTrack; s.inGate = v.inGate; s.inSense = v.inSense; s.inMin = v.inMin; s.inMax = v.inMax;
        if (v.ptnFrom != -2) {   // CUSTOM (a project's map) stays as it is until FROM is turned
            for (auto& a : s.noteAction) if (a >= 0 && a < 128) a = -1;
            for (int n = v.ptnFrom, k = 0; v.ptnFrom >= 0 && n < 128 && k < 16; ++n)
                if (!juce::MidiMessage::isMidiNoteBlack(n)) s.noteAction[size_t(n)] = int16_t(v.ptnBank * 16 + k++);
        }
        for (auto& a : s.noteAction) if (a == MdProcessor::kStartNote || a == MdProcessor::kStopNote) a = -1;
        if (v.startNote >= 0) s.noteAction[size_t(v.startNote)] = MdProcessor::kStartNote;
        if (v.stopNote >= 0) s.noteAction[size_t(v.stopNote)] = MdProcessor::kStopNote;
        m_proc.setMidiSettings(s);
    };
    m_midiPanel.onLearn = [this] { m_proc.armLearn(); };
    m_midiPanel.inputLevel = [this](int i) { return m_proc.inputLevel(i); };
    m_midiPanel.onLearnCancel = [this] { m_proc.cancelLearn(); };
    m_midiPanel.onDefault = [this] {
        auto s = MdProcessor::defaultMidiSettings();
        const auto cur = m_proc.midiSettings();
        s.baseChannel = cur.baseChannel; s.programChange = cur.programChange; s.midiOut = cur.midiOut; s.pcChannel = cur.pcChannel;
        m_proc.setMidiSettings(s);
    };
    m_midiPanel.onFromProject = [this] {
        const auto globals = m_proc.bankGlobals();
        juce::PopupMenu m;
        if (globals.empty()) m.addItem(-1, "The pattern bank's project has no globals", false);
        for (size_t i = 0; i < globals.size(); ++i) {
            const auto& g = globals[i];
            juce::String what = "GLOBAL " + juce::String(g.position + 1) + ": channel " + (g.baseChannel < 16 ? juce::String(g.baseChannel + 1) : juce::String("OFF"));
            int mapped = 0; for (int n = 0; n < 128; ++n) if (g.trackOfNote(n) >= 0) ++mapped;
            what << ", " << mapped << " notes mapped";
            int routed = 0; for (int t = 0; t < kTracks; ++t) if (g.routing[t] < kNumRoutes - 1) ++routed;
            what << ", " << (routed ? juce::String(routed) + " tracks on A-F" : juce::String("all tracks on MAIN"));
            m.addItem(int(i) + 1, what);
        }
        m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&m_midiPanel), [this, globals](int r) {
            if (r <= 0 || r > int(globals.size())) return;
            m_proc.setMidiSettings(MdProcessor::fromGlobal(globals[size_t(r - 1)], m_proc.midiSettings()));
            m_proc.applyGlobalRouting(globals[size_t(r - 1)]);   // the track outputs too: a global setting on the MD
            if (auto* p = m_proc.apvts.getParameter(extendedId()))   // and CLASSIC / EXTENDED
                p->setValueNotifyingHost(p->convertTo0to1(globals[size_t(r - 1)].extendedMode ? 1.0f : 0.0f));
            m_midiPanel.repaint();
        });
    };
}

// The song editor
void MdEditor::wireSongEditor()
{
    m_songEd.getSong = [this] { return m_proc.bankSong(m_songEd.slot()); };
    m_songEd.edit = [this](const juce::String& label, const std::function<void(mnm::mddump::Song&)>& fn, int coalesce) { doEditSong(m_songEd.slot(), label, fn, coalesce); };
    m_songEd.playingRow = [this] {
        const bool song = m_proc.apvts.getRawParameterValue(seqModeId())->load() >= 0.5f;
        const int sl = juce::jlimit(0, 31, int(std::lround(m_proc.apvts.getRawParameterValue(songId())->load())));
        return song && m_proc.seqPlaying() && sl == m_songEd.slot() ? m_proc.seqSongRow() : -1;
    };
    m_songEd.defaultPattern = [this] { return editSlot(); };
    m_songEd.onEnter = [this](int row) {   // as the MD's ENTER in song edit
        if (m_proc.seqPlaying()) { m_proc.cueSongRow(row); flash("NEXT: ROW " + juce::String(row + 1)); }
        else { m_proc.setSongStartRow(row); flash("START: ROW " + juce::String(row + 1)); }
    };
    m_songEd.startRow = [this] { return m_proc.songStartRow(); };
    m_songEd.cuedRow = [this] { return m_proc.songCue(); };
    m_songEd.patternLength = [this](int p) { const auto pat = m_proc.bankPattern(p); return pat ? juce::jlimit(1, 64, int(pat->length)) : 16; };
    m_songEd.passClocks = [this](const mnm::mddump::SongRow& r) { const auto pat = m_proc.bankPattern(r.bytes[0]); return mnm::md::songPassClocks(r, pat.get()); };
    m_songEd.clock = [this] { return MdSongEditor::Clock{m_proc.songClock(), m_proc.seqPosition()}; };
    m_songEd.tempo = [this] {   // the rows' tempos count under the plugin's own PLAY, SYNC off
        return MdSongEditor::Tempo{m_proc.tempo(), m_proc.apvts.getRawParameterValue(bpmSyncId())->load() < 0.5f && !m_proc.hostPlaying()};
    };
    m_songEd.songAt = [this](int s) { return m_proc.bankSong(s); };
    m_songEd.selectSong = [this](int s) {
        if (auto* p = m_proc.apvts.getParameter(songId())) { p->beginChangeGesture(); p->setValueNotifyingHost(p->convertTo0to1(float(s))); p->endChangeGesture(); }
        m_proc.setSongStartRow(0); m_proc.cueSongRow(-1);
        m_songEd.show(s);
    };
}

} // namespace mnm::plugin::md
