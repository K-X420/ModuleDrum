// ModuleDrum editor, in the Monomodule LCD style: the same knob pages, LEV column, header and skin as the One / Six
// editors (one/LcdWidgets.h), drawn from the LCD fonts of the user's Monomachine OS file when there is one.
//   header      logo, the machine block (family + machine; click = the machine picker), KIT, MENU
//   LEV column  the selected track's kit level, with its activity meter
//   pages       SYNTHESIS (labels from the MD OS file)   EFFECTS (AMD..SRR)        ROUTING (DIST VOL PAN DEL REV OUT)
//               LFO (TRK PARAM SHP1 SHP2 TYPE SPD DEP MIX)  MASTER FX (REV DEL EQ DYN tabs)  OUTPUT (VOL VEL ACNT)
//   track keys  the MD's 16 tracks: number, activity LED, machine; click = select + audition
#pragma once
#include <optional>
#include <array>
#include <memory>
#include <string>
#include <vector>
#include <juce_audio_processors/juce_audio_processors.h>
#include "MdProcessor.h"
#include "one/LcdWidgets.h"
#include "one/OneLookAndFeel.h"
#include "one/SkinDialog.h"
#include "Overlays.h"
#include "MdLibraryUi.h"
#include "MdSeqView.h"
#include "MdLibraryPanel.h"

namespace mnm::plugin::md {

namespace spec = mnm::uispec;

// The machine block: an inverted block with the machine's family and name, then the picker arrow.
class MdMachineBlock : public juce::Component, public juce::SettableTooltipClient {
public:
    static constexpr int kLcdH = 26;
    MdMachineBlock();
    void setMachine(int index);   // kMachines index
    void setOpen(bool open) { if (m_open != open) { m_open = open; repaint(); } }
    int preferredWidth() const;
    std::function<void()> onOpen;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override { if (onOpen) onOpen(); }
private:
    int m_index = 0;
    bool m_open = false;
};

// The 16 track keys in a row, as the MD's trig keys: number, activity LED, family and machine.
class MdTrackKeys : public juce::Component, public juce::SettableTooltipClient {
public:
    static constexpr int kLcdH = 36;
    MdTrackKeys();
    std::function<void(int)> onPress;   // select + audition
    std::function<void(int)> onMute, onLock;   // toggle
    std::function<void(int)> onMuteQueue;      // Shift + M: queued, applied when Shift is let go
    void setMuteQueue(uint16_t q) { if (q != m_muteQueue) { m_muteQueue = q; repaint(); } }
    void setFlags(int t, bool muted, bool locked)
    {
        if (m_muted[size_t(t)] != muted || m_locked[size_t(t)] != locked) { m_muted[size_t(t)] = muted; m_locked[size_t(t)] = locked; repaint(); }
    }
    void setSelected(int t) { if (m_selected != t) { m_selected = t; repaint(); } }
    void setMachine(int t, int index) { if (m_machine[size_t(t)] != index) { m_machine[size_t(t)] = index; repaint(); } }
    void setActive(int t, bool on) { if (m_active[size_t(t)] != on) { m_active[size_t(t)] = on; repaint(); } }
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    int trackAt(juce::Point<int> local) const { for (int t = 0; t < kTracks; ++t) if (keyRect(t).contains(local / one::kScale)) return t; return -1; }
    juce::Rectangle<int> keyBounds(int t) const { return keyRect(t); }   // LCD px
    void setDropTarget(int t) { if (m_dropTarget != t) { m_dropTarget = t; repaint(); } }   // a sound dragged over a key
    // Pattern playback, as the hardware's trig keys: key n is step n of the playing page (16 steps a page); a step LED
    // per key (solid = the selected track has a trig there), the playing step marked along the key's top.
    // length 0 = no pattern (keys as usual); step -1 = not playing (page 1)
    // GRID (the OUTPUT panel's PATTERN tab), as the hardware's grid recording: the keys are the selected track's steps
    // on the page. Click: its trig on / off; Shift + click: hold the step (the track pages set its locks); Ctrl / Cmd +
    // click: select that key's track (FUNC + trig); right-click: the step's menu (accent, slide, swing, locks, track).
    struct Grid {
        bool on = false;
        int page = 0, length = 16, play = -1, held = -1;
        uint64_t trigs = 0, accent = 0, slide = 0, swing = 0, locks = 0;
        int mark = 0;   // 0 the trigs; 1 ACCENT, 2 SLIDE, 3 SWING: the keys show / flip that mark (as the MD's edit windows);
                        // EXTRAS: 4 CONDITION, 5 MICRO-TIMING, 6 RETRIG: the keys show the selected track's value;
                        // 7 GENERATE (the keys are hit counts), 8 LANE (one parameter's locks as bars)
        int trackLen = 0;                 // EXTRAS: the track's own length (0: the pattern's); the steps past it are off
        std::array<int16_t, 64> lane{};   // LANE: the parameter's lock per step (-1 none)
        int laneKit = 0;                  // and its value without a lock
        std::array<uint8_t, 64> cond{}, retrig{};
        std::array<int8_t, 64> micro{};
        uint64_t heldSet = 0;   // every held step (held is the first of them: the knobs show its locks)
        uint64_t lockTrigs = 0;           // EXTRAS: trigless locks (an empty key with a box)
        std::array<int8_t, 64> fade{};    // RETRIG: each retrig's fade
        std::array<uint8_t, 64> sound{};  // SOUND LOCK: the pool slot + 1, 0 none
        std::array<uint8_t, 64> condMode{};   // CONDITION: what each trig's condition decides (kCondBoth / TrigOnly / LocksOnly)
        int trackCond = 0;                // CONDITION: the track's own, for its trigs without one (shown framed, not filled)
        int eu1 = 0, eu2 = 0;             // GENERATE: the Euclidean generators' pulses (keys E1 / E2), 0 none
        bool operator==(const Grid& o) const { return lockTrigs == o.lockTrigs && fade == o.fade && sound == o.sound && condMode == o.condMode && trackCond == o.trackCond && eu1 == o.eu1 && eu2 == o.eu2 && trackLen == o.trackLen && lane == o.lane && laneKit == o.laneKit && heldSet == o.heldSet && mark == o.mark && on == o.on && page == o.page && length == o.length && play == o.play && held == o.held && trigs == o.trigs && accent == o.accent && slide == o.slide && swing == o.swing && locks == o.locks && cond == o.cond && retrig == o.retrig && micro == o.micro; }
        int extra(int s) const { return mark == 4 ? cond[size_t(s)] : mark == 5 ? micro[size_t(s)] : mark == 6 ? retrig[size_t(s)] : mark == 9 ? sound[size_t(s)] : 0; }
        bool extrasWindow() const { return (mark >= 4 && mark <= 6) || mark == 9; }
        int extraKind() const { return mark == 9 ? 3 : mark - 4; }   // the onExtra* kind: 0 condition, 1 micro, 2 retrig, 3 sound lock
    };
    void setGrid(const Grid& g) { if (!(g == m_grid)) { m_grid = g; repaint(); } }
    // SCENES (N, or Shift+click GRID), as the Octatrack's scene keys: the 16 keys are the scenes. Click: hold one for
    // editing (the track and master knobs set its locks, and it plays whole); Alt+click: it goes on side A,
    // Shift+click: side B; right-click: its menu. A key shows its locks and how much of it the fader lets through.
    struct Scenes {
        bool on = false;
        int a = 0, b = 1, held = -1;
        float x = 0.0f;
        std::array<int, 16> locks{};
        bool operator==(const Scenes& o) const { return on == o.on && a == o.a && b == o.b && held == o.held && x == o.x && locks == o.locks; }
    };
    void setScenes(const Scenes& s) { if (!(s == m_scn)) { m_scn = s; repaint(); } }
    std::function<void(int scene)> onSceneHold, onSceneA, onSceneB, onSceneMenu;
    const Grid& devGridState() const { return m_grid; }   // dev/tests
    std::function<juce::String(int step)> stepLocks;   // GRID: a step's locks as text for its tooltip ("" none)
    std::function<void(int step)> onStep, onHold;
    std::function<void(int step)> onHoldAdd;            // Ctrl + Shift + click: one more held step (or one fewer)
    std::function<void(int from, int to)> onHoldRange;  // Shift + drag: the steps from..to held
    std::function<void(int step, bool on, bool first)> onPaint;   // GRID click / drag: set a step's trig (first = a new stroke)
    std::function<void(int step, int flag)> onFlag;               // GRID: a step's A / S / W button (0 accent, 1 slide, 2 swing)
    std::function<void(int step, int flag, bool on, bool first)> onMarkPaint;   // an edit window: click / drag sets the mark
    // an extras window (kind 0 condition, 1 micro-timing, 2 retrig): click / drag sets the last value or clears it;
    // the wheel over a step changes its value (alt: Shift, a retrig's length)
    std::function<void(int step, int kind, bool on, bool first)> onExtraPaint;
    std::function<void(int step, int kind, int delta, bool alt)> onExtraWheel;
    std::function<void(int step, int kind, int delta)> onExtraAltWheel;   // Alt + wheel: RETRIG its fade, TIME the track's speed
    // GENERATE: a click on key n = n hits a page spread evenly (Shift: n at random, Alt: every n-th step); the wheel turns
    // the track's steps round
    std::function<void(int key, bool shift, bool alt)> onGenClick;
    std::function<void(int dir)> onGenWheel;
    std::function<void(int key)> onGenClick2;      // Alt + Shift + click key n: the second Euclidean generator, n pulses (again: off)
    std::function<void(int dir)> onGenShiftWheel;  // Shift + wheel: the second generator's rotation
    // LANE: a press / drag at a height on a step sets the parameter's lock there (Shift + drag: a ramp from where it
    // began; Alt: the lock goes); the wheel nudges it
    std::function<void(int step, int value, bool first)> onLaneSet;
    std::function<void(int fromStep, int fromValue, int toStep, int toValue)> onLaneRamp;
    std::function<void(int step, bool first)> onLaneClear;
    std::function<void(int step, int delta)> onLaneWheel;
    std::function<void(int step)> onTrackLen;   // Ctrl + Alt + click: the track's last step (again: the pattern's length)
    std::function<void(int step)> onStepMenu;
    std::function<void(int track)> onSelect, onMuteKey;   // Ctrl / Cmd + click: select; Alt + click: mute (as FUNC + trig)
    int devSeqStep() const { return m_seqStep; }   // dev/tests
    int devSeqLength() const { return m_seqLen; }
    void setSeq(int step, int length, uint64_t trigs)
    {
        if (m_seqStep != step || m_seqLen != length || m_seqTrigs != trigs) { m_seqStep = step; m_seqLen = length; m_seqTrigs = trigs; repaint(); }
    }
private:
    juce::Rectangle<int> keyRect(int t) const;   // LCD px
    // GRID: A S W stacked down the key's right side (round buttons as L / M)
    juce::Rectangle<int> flagBox(int key, int f) const { const auto r = keyRect(key); return {r.getRight() - 11, r.getY() + 2 + f * 11, 9, 9}; }
    juce::Rectangle<int> lockBox(int t) const { const auto r = keyRect(t); return {r.getX() + 2, r.getBottom() - 11, 9, 9}; }
    juce::Rectangle<int> muteBox(int t) const { const auto r = keyRect(t); return {r.getRight() - 11, r.getBottom() - 11, 9, 9}; }
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override { m_painting = false; m_holdFrom = -1; m_laneDrag = 0; }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    uint32_t m_lastWheel = 0;
    bool m_painting = false, m_paintOn = false;
    int m_holdFrom = -1;   // a Shift + drag in progress: where it began
    int m_laneDrag = 0, m_laneFrom = -1, m_laneFromValue = 0, m_laneLast = -1;   // LANE: 1 draw, 2 ramp, 3 clear
    int laneValueAt(int key, juce::Point<int> lcd) const;
    uint16_t m_muteQueue = 0;
    int m_paintLast = -1;
    int m_selected = 0;
    std::array<int, kTracks> m_machine{};
    std::array<bool, kTracks> m_active{}, m_muted{}, m_locked{};
    int m_dropTarget = -1;
    int m_seqStep = -1, m_seqLen = 0;
    uint64_t m_seqTrigs = 0;
    Grid m_grid;
    void paintGrid(one::LcdCanvas& cv);
    void paintScenes(one::LcdCanvas& cv);
    Scenes m_scn;
};

// The machine picker over the pages, as Monomodule's: a column per family (GND TRX EFM E12 P-I INP, ROM over three
// columns, RAM MID CTR) with a logo and name header and a blurb (a hovered machine's description takes its place),
// then the machines as rows (ROM rows with their sample's name); the current one inverted. It unrolls from the top
// edge when opened and rolls back up when closed. Keys: arrows move the cursor (up/down in a column, left/right to
// the next column at the same row), Return picks, Escape or a click outside a row closes.
class MdMachinePicker : public juce::Component, private juce::Timer {
public:
    MdMachinePicker();
    std::function<void(int)> onPick;                 // kMachines index
    std::function<juce::String(int)> sampleName;     // kMachines index -> the ROM slot's sample name ("" = empty)
    std::function<void()> onClosed;                  // when it starts to close (the machine block's arrow follows)
    void setTargetBounds(juce::Rectangle<int> fullyOpen);   // the six pages' area, in the parent
    void open(int current, bool animate = true);
    void close(bool animate = true);
    bool isOpen() const { return m_wantOpen; }
    void setHover(int index) { m_hover = index; repaint(); }   // dev/snapshot
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override { if (m_hover >= 0) { m_hover = -1; repaint(); } }
    bool keyPressed(const juce::KeyPress&) override;
private:
    // A family: its machines in sub-columns of up to 16 (ROM takes three), under one header (logo + name) and blurb
    struct Family { juce::String name; std::vector<int> items; int firstCol = 0, cols = 1; juce::Rectangle<int> bounds, header, blurb; };
    void layout();
    int itemAt(juce::Point<int> p) const;
    int familyOf(int index) const;
    juce::String describe(int index) const;
    void drawFamily(juce::Graphics& g, const Family& f) const;
    void timerCallback() override;
    void applyAnimation();
    std::vector<Family> m_families;
    std::vector<std::vector<int>> m_grid;       // the visual columns (ROM's three apart): kMachines indices top to bottom
    std::vector<juce::Rectangle<int>> m_rows;   // per kMachines index (empty when not laid out)
    juce::Rectangle<int> m_target;
    int m_current = 0, m_hover = -1;
    bool m_wantOpen = false;
    float m_anim = 0.0f;   // 0 rolled up, 1 open
};

// A paper box with ink text standing in a page's title bar (the SYNTHESIS page's sample slot), clickable.
class MdBadgeButton : public juce::Button {
public:
    MdBadgeButton() : juce::Button("badge") { setMouseCursor(juce::MouseCursor::PointingHandCursor); }
    int preferredWidth() const;
    void paintButton(juce::Graphics&, bool highlighted, bool down) override;
};

class MdEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget, private juce::Timer {
public:
    explicit MdEditor(MdProcessor&);
    ~MdEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    void selectTrack(int t);
    void refresh() { timerCallback(); }   // dev/snapshot: apply pending state without the message loop
    void pickerKey(const juce::KeyPress& k) { m_picker.keyPressed(k); }   // dev/snapshot
    void showMachinePicker(int hover = -1) { m_picker.open(m_machineIndex, false); m_picker.setHover(hover); }   // dev/snapshot
    void showKitList() { openKitList(); }                         // dev/snapshot
    void showLibrary(int tab) { m_panel.open(false); m_panel.setTab(MdLibraryPanel::Tab(tab)); }   // dev/snapshot
    void showAbout() { m_about.setVisible(true); m_about.toFront(false); }                     // dev/snapshot
    // dev/tests: the GRID as clicks drive it
    void devStep(int s) { if (m_keys.onStep) m_keys.onStep(s); }
    void devSkin(const skin::Skin& s) { skin::apply(s); skinChanged(); m_skinPoll = 1 << 30; }   // dev/snapshot: colours for this window only (nothing saved)
    void devHold(int s) { holdStep(s); }
    void devHoldAdd(int s) { if (m_keys.onHoldAdd) m_keys.onHoldAdd(s); }
    void devHoldRange(int a, int b) { if (m_keys.onHoldRange) m_keys.onHoldRange(a, b); }
    uint64_t devHeldSet() const { return m_heldSet; }
    void devShiftTrack(int dir) { shiftTrack(dir); }
    void devFlag(int s, int f) { flipStepFlag(s, f); }
    void devPerTrack(int f) { togglePerTrack(f); }
    void devMarkMode(int m) { m_markMode = m; refreshGrid(); }
    void devMarkPaint(int s, int f, bool on, bool first) { if (m_keys.onMarkPaint) m_keys.onMarkPaint(s, f, on, first); }
    void devExtraPaint(int s, int kind, bool on, bool first) { if (m_keys.onExtraPaint) m_keys.onExtraPaint(s, kind, on, first); }
    void devExtraWheel(int s, int kind, int delta, bool alt) { if (m_keys.onExtraWheel) m_keys.onExtraWheel(s, kind, delta, alt); }
    int devMarkModeNow() const { return m_markMode; }
    void devGenClick(int key, bool shift, bool alt) { if (m_keys.onGenClick) m_keys.onGenClick(key, shift, alt); }
    void devGenWheel(int dir) { if (m_keys.onGenWheel) m_keys.onGenWheel(dir); }
    void devGenClick2(int key) { if (m_keys.onGenClick2) m_keys.onGenClick2(key); }
    void devGenShiftWheel(int dir) { if (m_keys.onGenShiftWheel) m_keys.onGenShiftWheel(dir); }
    void devExtraAltWheel(int s, int kind, int delta) { if (m_keys.onExtraAltWheel) m_keys.onExtraAltWheel(s, kind, delta); }
    MdTrackKeys::Grid devGrid() { refreshGrid(); return m_keys.devGridState(); }
    void devLaneParam(int p) { m_laneParam = p; refreshGrid(); }
    int devLaneParamValue() const { return m_laneParam; }
    int devEditSlot() const { return editSlot(); }
    void devLaneSet(int s, int v, bool first) { if (m_keys.onLaneSet) m_keys.onLaneSet(s, v, first); }
    void devLaneRamp(int s0, int v0, int s1, int v1) { if (m_keys.onLaneRamp) m_keys.onLaneRamp(s0, v0, s1, v1); }
    void devLaneClear(int s) { if (m_keys.onLaneClear) m_keys.onLaneClear(s, true); }
    void devTrackLen(int s) { if (m_keys.onTrackLen) m_keys.onTrackLen(s); }
    void devMutate(bool fx) { mutate(fx); }
    void devUndoKit() { undoKit(); }
    void devSelectTrack(int t) { selectTrack(t); }
    void devCopyMachine() { copyMachine(); }
    void devPasteMachine() { pasteMachine(); }
    void devClearMachine() { clearMachine(); }
    void devLoadKitData(const mnm::mddump::Kit& k, const juce::String& name) { m_kitUndo = {true, m_proc.captureMdKit(), m_proc.loadedKitKey(), m_proc.kitName()}; m_proc.loadMdKit({}, k, name); }
    void devCopyNote(int s) { copyNote(s); }
    void devPasteNote(int s) { pasteNote(s); }
    void devQueueMute(int t) { if (m_keys.onMuteQueue) m_keys.onMuteQueue(t); }
    void devApplyMuteQueue() { applyMuteQueue(); }
    void applyMuteQueue();
    void devPaint(int s, bool on, bool first) { if (m_keys.onPaint) m_keys.onPaint(s, on, first); }
    void devDeletePage(int page) { deletePage(page); }
    void devSetPage(int page) { m_gridPage = page; }
    void devMuteKey(int t) { if (m_keys.onMuteKey) m_keys.onMuteKey(t); }
    void devStripPart(MdKitStrip::Part p) { if (m_strip.onPart) m_strip.onPart(p); }
    void devUndo() { undo(); }
    size_t devUndoDepth() const { return m_undo.size(); }
    void devForgetUndo() { m_undo.clear(); m_redo.clear(); m_lastCoalesce = -1; }
    void devRedo() { redo(); }
    MdSongEditor& devSongEditor() { return m_songEd; }
    void devOpenMidi(int page = 0) { openMidiPanel(); m_midiPanel.setPage(page); }
    void devToggleScenes() { toggleScenes(); }
    void devSwapTrack(int dir) { swapTrack(dir); }
    void devClone() { clonePattern(); }
    void devInsert(int dir) { insertPattern(dir); }
    void devStretch(bool twice) { stretchTrack(twice); }
    void devToggleTonal() { toggleTonal(); }
    one::KnobPage& devLfoPage() { return m_lfo; }
    static const char* const* devPitchNames(int m, int k) { return pitchNames(m, k); }
    void devOutTab(int tab) { m_out.setTabs({"OUT", "PTN", "XTR"}, tab, [this](int t) { bindOutPage(t); }); bindOutPage(tab); }
    int devTrack() const { return m_track; }
    void devOpenPool() { openPoolPanel(); m_poolPanel.select(2); }
    void devHoldScene(int s) { holdScene(s); }
    one::KnobPage& devSynPage() { return m_syn; }
    one::KnobPage& devFxPage() { return m_fx; }
    one::KnobPage& devRoutingPage() { return m_routing; }
    one::KnobPage& devMasterPage() { return m_master; }
    void devOpenSamples() { openSamplePanel(); }
    juce::String devImportClip(const juce::File& f, int onlyTrack) { return importMidiClip(f, onlyTrack); }
    void devToggleMixer() { toggleMixer(); }
    bool devMixerOpen() const { return m_mixer.isVisible(); }
    juce::Rectangle<int> devKeysArea() const { return m_keys.getBounds(); }   // dev/video: where the trig keys are
    MdMixer& devMixer() { return m_mixer; }
    MdSeqView& devSeqView() { return m_seqView; }
    void devToggleSeqView() { toggleSeqView(); }
    bool devGridOn() const { return m_gridOn; }
    const MdTrackKeys& devKeys() const { return m_keys; }
    void devBarClick(MdSeqBar::Part p, int page, const juce::ModifierKeys& mods) { if (m_seqBar.onEditClick) m_seqBar.onEditClick(p, page, mods); }
    void devBarPart(MdSeqBar::Part p) { if (m_seqBar.onPart) m_seqBar.onPart(p); }
    void devShowPage(int page) { m_gridPage = page; }
    void devOpenSong(int slot) { m_songEd.setBounds(m_syn.getX(), m_syn.getY(), m_routing.getRight() - m_syn.getX(), m_out.getBottom() - m_syn.getY()); m_songEd.open(slot); }
    void showGrid(int held)   // dev/snapshot: the PATTERN tab, GRID on, a step held (-1 none)
    {
        m_out.setTabs({"OUT", "PTN"}, 1, [this](int tab) { bindOutPage(tab); });
        bindOutPage(1);
        m_gridOn = true;
        holdStep(held);
        refreshGrid();
    }
    void showSkinDialog() { m_skinDialog.setBounds(getLocalBounds()); m_skinDialog.open(); }   // dev/snapshot
    // Dropped on the editor: .syx files go into the library (a file of one kit is loaded as well); a .mdkit from the
    // Library app loads; a .mdsound lands on the track key it is dropped on, else on the selected track
    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;
    // while files are dragged over: a dotted frame round where they will land (a track key for a sound, else the pages)
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragMove(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void paintOverChildren(juce::Graphics& g) override;
    bool keyPressed(const juce::KeyPress& k) override;   // Ctrl/Cmd+Z undo, Ctrl/Cmd+Shift+Z (or +Y) redo
    void mouseDown(const juce::MouseEvent& e) override;   // a press elsewhere closes the machine picker and the list

private:
    void timerCallback() override;
    void bindTrackPages();
    void rebuildSynPage();
    // A track page: bound to the parameters, or (a step held in GRID) to that step's locks: mdParam(k) = the MD
    // parameter (0..23) the cell is, -1 for one that cannot be locked (it stays the parameter)
    void bindTrackPage(one::KnobPage& page, const spec::Param* params, std::function<juce::String(int)> id, std::function<int(int)> mdParam);
    void bindOutPage(int tab);   // OUTPUT: the plugin's output and playback; PATTERN: the pattern's settings and GRID
    int editSlot() const;        // PTN: the pattern GRID and the PATTERN tab edit
    void holdStep(int step);     // -1 releases
    // Several held steps (as holding several trig keys on the MD): a knob turn locks them all, an edit window's click
    // on one of them acts on all, copy / cut / paste / duplicate take them together. primary: the one the knobs show.
    void holdSteps(uint64_t mask, int primary = -1);
    uint64_t heldTargets(int step) const { return ((m_heldSet >> step) & 1) ? m_heldSet : (1ull << step); }
    void cutNotes();
    void duplicateNotes();
    void stepMenu(int step);
    // Copy / paste / clear at face level (the bar's modifier clicks, the keys): a page (all tracks), the track, the
    // pattern; double. Each says what it did in the bar for a moment.
    void editMenu();   // the former EDIT menu (every operation in one list; kept for reference, not on the bar)
    void pageOp(int op, int page);   // op 0 copy, 1 paste, 2 clear
    void trackOp(int op);
    void patternOp(int op);
    void doublePattern();
    void flash(const juce::String& s) { m_flash = s; m_flashUntil = juce::Time::getMillisecondCounter() + 1500; refreshGrid(); }
    juce::String m_flash;
    juce::uint32 m_flashUntil = 0;
    void openSongEditor();
    void saveBankToLibrary();   // the patterns and songs into their project (a new version), or a new project
    // Every pattern edit of the editor, with undo: `coalesce` >= 0 merges a run of edits of the same kind (a knob drag)
    // into one undo step
    void doEdit(int slot, const juce::String& label, const std::function<void(mnm::mddump::Pattern&)>& fn, int coalesce = -1);
    void undo();
    void redo();
    void toggleMute(int t);
    void deletePage(int page);
    // the constructor's wiring, a part each (MdEditorWiring.cpp)
    void wireStrip(); void wireLibrary(); void wireKeys(); void wireAltTurn(); void wireSeqBar();
    void wireMixer(); void wireSamplePanel(); void wireMidiPanel(); void wireSongEditor();
    void dragOutClip(bool trackOnly);   // the pattern / the track as a MIDI clip dragged out
    juce::String importMidiClip(const juce::File& f, int onlyTrack);   // a clip dropped in (onlyTrack: a key's track, -1 the pattern)
    static bool isMidiFile(const juce::String& path);
    void flipStepFlag(int step, int flag);   // a step's accent / slide / swing mark (the all-tracks mask or the track's own)
    int m_markMode = 0;                      // GRID's edit window: 0 trigs, 1 accent, 2 slide, 3 swing, (EXTRAS) 4 condition, 5 micro, 6 retrig,
                                             // 7 GENERATE, 8 lock lane, (EXTRAS) 9 sound lock
    std::array<int, 4> m_lastExtra{11, 6, mnm::mddump::makeRetrig(3, 1), 1};   // what a click sets: 50%, +6/24, 1/64, pool sound 1
    bool m_fillLatch = false;                // Shift+F: FILL stays on
    // GENERATE (E): one run of the window on a track is one undo step, every change made again from the track as it
    // was when the run began (so hit counts and rotations don't pile up)
    // EVEN is the first Euclidean generator: a second one (Alt+Shift+click) combines with it (B: OR / AND / XOR / 1-2);
    // the pattern keeps them (Pattern::euclid), so a later run goes on from them.
    struct Gen { int session = 0, slot = -1, track = -1, mode = 0, n = 0, rot = 0, n2 = 0, rot2 = 0, op = 0; juce::int64 seed = 1; mnm::mddump::Pattern base; };
    Gen m_gen;
    void genBegin();
    // a trigless lock left without locks goes
    static void dropEmptyLockTrig(mnm::mddump::Pattern& p, int t, int s)
    {
        if (!((p.lockTrigs[t] >> s) & 1)) return;
        for (int q = 0; q < 24; ++q) { const int row = p.lockRow(t, q); if (row >= 0 && p.locks[row][s] <= 127) return; }
        p.lockTrigs[t] &= ~(1ull << s);
        p.clearStepExtras(t, s);   // (its condition and timing with it)
    }
    void genApply(const juce::String& say);
    juce::String euclidSay() const;   // what the bar says: EUCLID 5, or 5 XOR 3
    int m_laneParam = 0;                     // LANE (L): the track parameter (0..23) of the knob touched last
    juce::String laneName() const;
    int laneKitValue() const;
    void clearLayer(int page);               // Delete in an edit window: only what that window edits, on the page
    int m_humanise = 4;                      // TIME window, H: micro-timing at random within +- this (24ths of a step)
    void humanise(bool more);
    // U: the selected track's SYNTHESIS knobs (Shift: EFFECTS too) a fifth of the way to random values; again: another
    // roll from the same start. Ctrl+Alt+Z brings the kit before back.
    struct Mutate { int track = -1; bool fx = false; std::array<int, 16> base{}, last{}; };
    Mutate m_mut;
    void mutate(bool withFx);
    void togglePerTrack(int flag);           // A / S / W keys: that mark between all tracks and per track
    // Kit tools (as the MD's UNDO KIT / kit reload / copy, paste, clear machine)
    struct KitUndo { bool valid = false; mnm::mddump::Kit kit; juce::String key, name; };
    KitUndo m_kitUndo;   // the kit before the last kit load (undo swaps them)
    void undoKit();
    void reloadKit();
    std::optional<mnm::mdcatalog::Sound> m_soundClip;
    juce::String m_soundClipName;
    void copyMachine();
    void pasteMachine();
    void clearMachine();
    void shiftTrack(int dir);      // the selected track's trigs (and their locks / marks) one step later / earlier, wrapping
    void copyNote(int step);       // the held steps: their trigs, marks, locks and extras
    void pasteNote(int step);
    uint16_t m_muteQueue = 0;      // Shift + M: mutes to flip when Shift is let go
    int m_paintStroke = 0;
    struct UndoStep {
        int slot = 0; std::shared_ptr<const mnm::mddump::Pattern> before, after; juce::String label;
        int song = -1; std::shared_ptr<const mnm::mddump::Song> songBefore, songAfter;   // a song edit (song >= 0)
        int scene = -1; std::vector<int8_t> sceneBefore, sceneAfter;                       // a scene edit (scene >= 0)
    };
    // A scene edit as one undo step; knob turns on one slot within a second (coalesce = the slot) are one step
    void doEditScene(int scene, const juce::String& label, const std::function<void()>& fn, int coalesce = -1);
    void sceneUndone();
    void seqOn();   // SEQ ON, when the user sequences (a step placed, REC armed)
    void doEditSong(int slot, const juce::String& label, const std::function<void(mnm::mddump::Song&)>& fn, int coalesce = -1);
    MdSongEditor m_songEd;
    MdMidiPanel m_midiPanel;
    MdSamplePanel m_samplePanel;
    void openSamplePanel();
    MdPoolPanel m_poolPanel;
    void openPoolPanel();
    void swapTrack(int dir);
    // CLONE PATTERN: the shown pattern into the next slot with a copy of the live kit in a free kit slot, and queued
    void clonePattern();
    // INSERT PATTERN: an empty slot opened beside the shown pattern (after: dir 1, before: -1), the patterns toward the
    // nearest empty slot that way moved one on, the songs' rows following
    void insertPattern(int dir);
    // HALVE / DOUBLE: the selected track's trigs at half / twice their spacing (positions from step 1, micro-timing
    // included; what lands past the length is dropped), its speed as it is
    void stretchTrack(bool twice);
    // TONAL (per track, as the community firmwares'): the pitch knobs show the note each value plays
    static const char* const* pitchNames(int machine, int knob);
    bool trackTonal(int t) const;
    void toggleTonal();
    void bindXtraPage();   // TRACK SWAP: the selected track with its neighbour (sound, sequence, scenes); again: back
    juce::String poolSay(int v) const;   // "P5 KICK" (v = slot + 1)
    void wirePoolPanel();
    static int romSlotIndex(int rom) { return rom < 32 ? rom : rom + 16; }   // ROM-01..48 (0..47) -> the UW slot
    void openMidiPanel();
    MdMixer m_mixer;
    void toggleMixer();
    MdSeqView m_seqView;
    void toggleSeqView();
    void wireSeqView();
    void seqSetting(int t, int what, int delta);   // the SEQ view's LEN / SPD / DIR (delta 0: the pattern's)
    int playingStepOf(int t) const;                // the step track t plays now in the pattern shown (-1: none)
    void toggleGrid();
    std::vector<UndoStep> m_undo, m_redo;
    int m_lastCoalesce = -1;
    juce::int64 m_lastEditMs = 0;
    struct Clip { int kind = 0; bool all = false; int track = 0, page = 0; mnm::mddump::Pattern pat; uint64_t mask = 0; };   // kind 1 page, 2 track, 3 pattern, 4 notes (page = the first step, mask = the steps)
    Clip m_clip;
    void refreshGrid();
    void bindMasterFx(int fx);
    void showMenu();
    void chooseOsFile();
    void importSyx();
    void importFiles(const juce::Array<juce::File>& files);
    void openKitList();
    void loadKit(const KitEntry& e);
    void stepKit(int dir);
    juce::String saveKit(const juce::String& name, bool intoProject = false, bool asVersion = true);
    juce::Rectangle<int> dropFrame(const juce::StringArray& files, int x, int y) const;
    bool m_dragOver = false;
    juce::Rectangle<int> m_dropRect;
    void openSoundList();
    void loadSound(const SoundEntry& e);
    void stepSound(int dir);
    juce::String saveSound(const juce::String& name, bool intoProject = false, bool asVersion = true);
    static juce::String slotText(const mnm::library::LibraryModel::Slot& s);
    void skinChanged();
    juce::String soundDisplayName(int t);
    void audition(const juce::String& key, int kind);   // MdLibraryPanel::Tab: sound, kit, pattern
    void loadKitKey(const juce::String& key);
    void loadSoundKey(int track, const juce::String& key);
    void sampleMenu();
    void setMachine(int index);
    void applySkin(const skin::Skin& s);

    MdProcessor& m_proc;
    one::OneLookAndFeel m_lnf;
    juce::Rectangle<int> m_logoBounds;
    MdMachineBlock m_machineBlock;
    one::LcdButton m_menuButton{"MENU"};
    // tempo, as Monomodule's header: BPM (the host's while synced; drag or type it when free) and SYNC
    one::LcdText m_bpmLabel;
    one::BpmReadout m_bpm;
    one::LcdToggle m_bpmSync{"SYNC"};
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> m_bpmAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> m_bpmSyncAttach;
    int m_osPoll = 0;
    one::LcdText m_footerVersion, m_footerBy, m_status;
    juce::SharedResourcePointer<MdLibrary> m_lib;
    MdKitStrip m_strip;
    MdLibraryDrop m_drop{*m_lib};
    MdSaveDialog m_saveDialog;
    MdLibraryPanel m_panel{*m_lib};
    MissingOsOverlay m_missingOs;
    AboutOverlay m_about{"MODULEDRUM", "Machinedrum", "ModuleDrum by KX, built on Monomodule by Shnolk. Free and open-source software under the GNU AGPL v3."};
    one::SkinDialog m_skinDialog;
    juce::Label m_engineStatus;
    bool m_showStatus = false;
    int m_skinPoll = 0;
    one::LcdButton m_osButton{"SELECT OS FILE"};
    one::LevelColumn m_level;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> m_levelAttach;
    one::KnobPage m_syn, m_fx, m_routing, m_lfo, m_master, m_out;
    MdBadgeButton m_sample;
    MdTrackKeys m_keys;
    std::unique_ptr<juce::TooltipWindow> m_tips;   // shows the panels' tooltips (hover ~0.7 s); none while TOOLTIPS is off
    void setTooltipsOn(bool on);
    MdSeqBar m_seqBar;
    bool m_gridOn = false;
    int m_gridPage = 0, m_heldStep = -1, m_outTab = 0, m_ptnPoll = 0;
    uint64_t m_heldSet = 0;   // every held step (m_heldStep is one of them, or -1 and this 0)
    // SCENES: the keys are the scenes; a held scene takes the knobs' turns as its locks (and plays whole)
    bool m_sceneMode = false;
    int m_heldScene = -1;
    std::vector<int8_t> m_sceneClip;   // a copied scene
    void toggleScenes();
    void holdScene(int s);
    void sceneMenu(int s);
    bool m_pagePinned = false;
    bool m_browseKits = false;   // Up / Down step kits (the KIT selector was used last), else the track's sounds   // a page dot clicked while playing: GRID stays there (else it follows the playing page)
    std::array<std::string, 128> m_ptnNames;      // "A01", or "A01 --" for an empty slot
    std::array<const char*, 128> m_ptnNamePtrs{};
    juce::String m_bankBadge;
    MdMachinePicker m_picker;

    // descriptors the pages draw from (the labels must outlive the bind)
    std::array<std::string, 8> m_synLabels;
    std::array<spec::Param, 8> m_synParams{};
    int m_track = 0, m_machineIndex = -1, m_shownMachineId = -2, m_pagesMachineId = -2, m_masterTab = 0;
    juce::String m_artPath;
    int m_tick = 0;
    bool m_ready = false;
    std::unique_ptr<juce::FileChooser> m_chooser;
};

} // namespace mnm::plugin::md
