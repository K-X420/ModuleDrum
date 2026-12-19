// ModuleDrum: the shared library in the editor, in the LCD faces of Monomodule's own library strip.
//   MdKitStrip    the joined strip at the top centre of the header, as on Six: the kit (previous / selector / next /
//                 save), then the selected track's sound (previous / selector / next / save)
//   MdLibraryDrop a selector's list. Kits: every kit (or the favourites), grouped by project, IMPORT .SYX. Sounds: this
//                 machine's sounds or every machine's. A click loads, right-click marks a favourite.
//   MdSaveDialog  saving never overwrites: a new kit or sound in the library under the typed name
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "MdLibrary.h"
#include "MdSongWalk.h"
#include "one/LcdDraw.h"

namespace mnm::plugin::md {

class MdKitStrip : public juce::Component, public juce::SettableTooltipClient {
public:
    enum Part { None = -1, KitPrev, Kit, KitNext, KitSave, SoundPrev, Sound, SoundNext, SoundSave, Library };
    static constexpr int kS = 2, kLcdH = 15;
    std::function<void(Part)> onPart;
    void setKit(const juce::String& name, bool modified);
    void setSound(int track, const juce::String& name, bool modified);
    void setOpen(Part menu) { if (m_open != menu) { m_open = menu; repaint(); } }
    void setLibraryOpen(bool open) { if (m_libOpen != open) { m_libOpen = open; repaint(); } }
    int preferredWidth(int available) const { return juce::jmin(available, 344 * kS); }
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override { if (m_hover != None) { m_hover = None; repaint(); } }
    juce::Rectangle<int> partBounds(Part p) const { return m_rects[size_t(p)] * kS; }
private:
    Part partAt(juce::Point<int> p) const;
    juce::String m_kit = "DEFAULT", m_sound;
    int m_track = 0;
    bool m_kitMod = false, m_soundMod = false, m_libOpen = false;
    Part m_open = None, m_hover = None;
    std::array<juce::Rectangle<int>, 9> m_rects{};   // LCD px
};

// The sequencer bar under the kit strip: PLAY (the plugin's own transport while the host's is stopped), GRID (the track
// keys become the selected track's steps, as the hardware's grid recording; again: tracks), the track the
// GRID edits (< T1 BD >), the pattern (< A01 >), its pages (a dot each: ring = there, solid = playing, underlined = the
// page GRID shows; a click shows that page) and the playing step (SONG: the row as well).
class MdSeqBar : public juce::Component, public juce::SettableTooltipClient {
public:
    enum Part { None = -1, Play, Rec, Grid, TrkPrev, Trk, TrkNext, Mute, PtnPrev, Ptn, PtnNext, Pages, Edit, DelPg, Mix, Step, Seq, kParts };
    static constexpr int kS = 2, kLcdH = 15;
    struct State {
        bool beat = false;   // the first half of each quarter note (the playing page's dot lights)
        int mark = 0;        // GRID's edit window: 0 trigs, 1 ACC, 2 SLD, 3 SWG, 4 COND, 5 TIME, 6 RTRG (the GRID button says which)
        bool playing = false, hostPlaying = false, grid = false, mix = false, seq = false, empty = true, muted = false, rec = false, recording = false, seqOff = false;
        juce::String flash;   // a short confirmation in the STEP box ("COPIED PAGE 1")
        int track = 0, pattern = 0, length = 16, page = 0, step = -1, row = -1;
        juce::String machine;
        juce::String chain;   // a pattern chain: "A01>A02>A03" (shown in PTN)
        bool scenes = false;  // SCENES: GRID says SCN, and the pages, X2 and DEL make way for the crossfader
        int sceneA = 0, sceneB = 1;
        float xfade = 0.0f;   // 0..1
        bool operator==(const State& o) const { return seq == o.seq && scenes == o.scenes && sceneA == o.sceneA && sceneB == o.sceneB && xfade == o.xfade && mark == o.mark && beat == o.beat && playing == o.playing && mix == o.mix && flash == o.flash && seqOff == o.seqOff && rec == o.rec && recording == o.recording && muted == o.muted && hostPlaying == o.hostPlaying && grid == o.grid && empty == o.empty && track == o.track && pattern == o.pattern && length == o.length && page == o.page && step == o.step && row == o.row && machine == o.machine && chain == o.chain; }
    };
    std::function<void(Part)> onPart;
    std::function<void(int)> onPage;
    // Shift / Ctrl (Cmd) / Alt + click on TRK, PTN or a page dot: copy / paste / clear (page: the dot's page)
    std::function<void(Part, int page, const juce::ModifierKeys&)> onEditClick;
    void setState(const State& s) { if (!(s == m_s)) { m_s = s; repaint(); } }
    // the header's columns over the bar (bar LCD px): MIX goes under SYNC, STEP under MENU
    // and under the kit strip: PLAY..GRID span the KIT selector (to its save icon), TRK..M the sound selector
    struct Anchors {
        int syncX = 0, syncW = 0, menuX = 0, menuW = 0, kitL = 0, kitR = 0, sndL = 0, sndR = 0;
        bool operator!=(const Anchors& o) const { return syncX != o.syncX || syncW != o.syncW || menuX != o.menuX || menuW != o.menuW || kitL != o.kitL || kitR != o.kitR || sndL != o.sndL || sndR != o.sndR; }
    };
    void setAnchors(const Anchors& a) { if (a != m_anchors) { m_anchors = a; resized(); repaint(); } }
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;   // PTN / the track dragged out: a MIDI clip (onDragOut)
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override { if (m_hover != None) { m_hover = None; repaint(); } }
    std::function<void(Part)> onDragOut;
    std::function<void(float)> onXfade;   // SCENES: the crossfader dragged / wheeled (0..127)
    void mouseUp(const juce::MouseEvent&) override { m_xfDrag = false; }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    Part m_downPart = None;
    bool m_xfDrag = false;
    juce::Rectangle<int> faderRect() const;   // SCENES: the crossfader's box (where the pages, X2 and DEL go)
    void faderSpan(int& x0, int& x1) const;   // its track, LCD px
    float faderValueAt(int lcdX) const;
    bool m_dragged = false;
    Part partAt(juce::Point<int> lcd) const;
    int dotX(int i) const { return m_rects[size_t(Pages)].getX() + 3 + i * 9; }
    Anchors m_anchors;
    State m_s;
    Part m_hover = None;
    std::array<juce::Rectangle<int>, kParts> m_rects{};   // LCD px
};

// The song editor, over the pages: a song's rows as the unit's song mode keeps them. A row plays a pattern's steps
// START..END (END exclusive, -- = the whole pattern) REP times with its MUTES; a LOOP row jumps back TO a row TIMES times
// (INF = forever); END ends the song; TEMPO (-- = unchanged) goes with the song to the unit. Drag a value (or wheel it),
// click a mute, double-click a tempo for --; right-click a row or use the buttons below for rows.
class MdSongEditor : public juce::Component, public juce::SettableTooltipClient {
public:
    static constexpr int kS = 3;   // LCD scale (one::kScale)
    std::function<std::shared_ptr<const mnm::mddump::Song>()> getSong;
    std::function<void(const juce::String& label, const std::function<void(mnm::mddump::Song&)>& fn, int coalesce)> edit;
    std::function<int()> playingRow;      // -1 none
    std::function<int()> defaultPattern;  // the pattern a new row plays
    std::function<int(int)> patternLength;
    std::function<int(const mnm::mddump::SongRow&)> passClocks;   // one pass of a pattern row, in clocks
    struct Clock { double song = -1, row = -1; };                 // the clocks played: of the song, of its playing row (-1 none)
    std::function<Clock()> clock;
    struct Tempo { double bpm = 120; bool rows = false; };        // rows: the rows' own tempos count
    std::function<Tempo()> tempo;
    std::function<void(int slot)> selectSong;                     // another song: the SONG knob goes there too
    std::function<std::shared_ptr<const mnm::mddump::Song>(int slot)> songAt;   // the song list
    std::function<void()> onClose;
    std::function<void(int row)> onEnter;   // ENTER on a row: start there (stopped) / play it next (playing)
    std::function<int()> startRow, cuedRow; // the filled / hollow arrows (-1 none)
    void show(int slot) { finishName(false); m_slot = slot; m_sel = -1; m_scroll = 0; repaint(); }   // that song in the open view
    void open(int slot) { show(slot); setVisible(true); toFront(true); repaint(); }
    mnm::mddump::SongRow m_rowClip; bool m_hasRowClip = false;   // Ctrl+C / Ctrl+V of a row
    int slot() const { return m_slot; }
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override { m_drag = -1; }
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress& k) override;
    void focusLost(FocusChangeType) override { finishName(true); }
    enum Col { Num, Ptn, Rep, Start, End, RowTempo, Mutes, Bars, At, kCols };
    enum Title { NoTitle, PrevSong, SongNum, NextSong, SongName };   // the title bar's parts
    juce::Rectangle<int> titleRect(Title t) const;                  // LCD px
    juce::Point<int> devMapPoint(int row);                          // dev/tests: the middle of a row's block on the map
    juce::String devRowText(int row, Col c);                        // dev/tests: the REP / BARS / AT cells, the title's right side (row -1)
    void songMenuAction(int r);   // 1..32 a song, 101 rename, 102 copy, 103 paste, 104 clear
private:
    struct Hit { int row = -1, col = -1, mute = -1, button = -1; bool close = false; Title title = NoTitle; int map = -1; };
    Hit hitAt(juce::Point<int> lcd) const;
    int rowsVisible() const;
    int value(const mnm::mddump::SongRow& r, int col) const;
    void setValue(int row, int col, int v, int coalesce);
    const mnm::md::SongTiming& timing(const mnm::mddump::Song& s);   // the rows' lengths and times, worked out when they change
    std::vector<int> mapX(const mnm::mddump::Song& s);               // the map: where each row's block starts (and the end)
    void drawMap(one::LcdCanvas& cv, const mnm::mddump::Song& s, int y, int playing);
    juce::String repText(const mnm::mddump::SongRow& r, int row, int playing);
    juce::String barsText(int row) const, atText(int row) const, positionText() const, totalText() const;
    void select(int row);
    void songMenu();
    void beginName();
    void finishName(bool commit);
    mnm::md::SongTiming m_timing; std::vector<int> m_timingKey, m_pass;
    mnm::mddump::Song m_songClip; bool m_hasSongClip = false;
    bool m_naming = false; juce::String m_name;
    void rowMenu(int row);
    void rowOp(int op, int row);   // 0 +pattern after, 1 +LOOP after, 2 +END after, 3 delete, 4 up, 5 down, 6 duplicate, 7 +pattern before
    int m_slot = 0, m_sel = -1, m_scroll = 0;
    int m_drag = -1, m_dragCol = -1, m_dragY = 0, m_dragV = 0;
};

// MIDI settings, over the pages, as the unit's global MIDI page: BASE CHANNEL, PRG CHANGE, MIDI OUT and each track's
// trig note (drag a value or wheel it). DEFAULT MAP puts the standard note map back; FROM PROJECT loads the channel,
// the map and the program change mode from one of the bank project's globals.
class MdMidiPanel : public juce::Component, public juce::SettableTooltipClient {
public:
    static constexpr int kS = 3;
    // note -1 = none; pcChannel 0 AUTO. PATTERN NOTES: mode 0 GATE 1 MOMENTARY 2 QUEUE; from = the white key that plays
    // BANK's pattern 01 (the next white keys 02..16; -1 OFF, -2 a map of the project's own); start / stop notes (-1 none)
    struct Values {
        int baseChannel = 0, programChange = 1, midiOut = 0, pcChannel = 0; std::array<int, 16> note{};
        int ptnMode = 1, ptnFrom = -1, ptnBank = 0, startNote = -1, stopNote = -1;
        int ctrlIn = 1;   // 1 ON, 0 OFF
        int tempoOut = 0, ctrlOut = 0;   // MIDI clock out, START / STOP out (1 ON)
        int local = 1;                   // LOCAL: 1 ON, 0 OFF (the knobs and keys only send MIDI)
        std::array<int, 2> inTrack{16, 16}, inGate{1, 1}, inSense{0, 0}, inMin{0, 0}, inMax{127, 127};   // INPUT TRIGS (A, B)
    };
    std::function<Values()> get;
    std::function<void(const Values&)> set;
    std::function<void()> onDefault, onFromProject, onClose;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    // LEARN (as the MD's map editor): a click on a note cell (no drag) waits for a note; the editor hands it in
    std::function<void()> onLearn, onLearnCancel;
    int learning() const { return m_learn; }
    void learned(int note);
    juce::String getTooltip() override;   // the cell under the mouse
    // the second page, INPUT TRIGS (the MD's global input page): its level meters read inputLevel (0..1)
    std::function<float(int)> inputLevel;
    bool inputPage() const { return m_page == 1; }
    void setPage(int p) { m_page = p & 1; repaint(); }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress& k) override;
private:
    // cells: 0 base channel, 1 program change, 2 MIDI out, 3..18 the tracks' notes, 19 the program change channel,
    // 20 the pattern notes' mode, 21 their first note, 22 their bank, 23 START, 24 STOP
    juce::Rectangle<int> cellRect(int c) const;
    int cellAt(juce::Point<int> lcd) const;
    void change(int cell, int to);
    int cellValue(const Values& v, int c) const;
    int m_learn = -1;   // the cell waiting for a note
    int m_page = 0;     // 0 MIDI, 1 INPUT TRIGS
    bool m_moved = false;
    int m_drag = -1, m_dragY = 0, m_dragV = 0;
};

// The mixer, over the pages: the 16 tracks side by side, each with its machine, PAN, LEVEL (with its meter), MUTE and
// SOLO. Drag (or wheel) a fader or a pan, double-click one for its default; click a track's name to select it.
// Shift + click MUTE / SOLO: that track alone (the others unmuted / unsoloed).
class MdMixer : public juce::Component, public juce::SettableTooltipClient {
public:
    static constexpr int kS = 3;
    enum What { Level, Pan, Mute, Solo, Select, MuteGroup };
    // muteGroup: the track a trig of this one silences (-1 none); MuteGroup sets it (value -1..15)
    struct Strip { juce::String family, machine; int level = 100, pan = 64, muteGroup = -1; bool mute = false, solo = false, active = false, selected = false; float peak = 0; };
    std::function<Strip(int)> strip;
    std::function<void(int track, What, int value)> set;   // Mute / Solo: value 1 on, 0 off; Select: value unused
    std::function<void(int track, What, bool begin)> gesture;
    std::function<void()> onClose;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress& k) override;
    void close() { setVisible(false); if (onClose) onClose(); }
    juce::Point<int> devFaderPoint(int t, int level) const { const auto r = faderRect(t); return juce::Point<int>(r.getCentreX(), r.getBottom() - 2 - juce::roundToInt(level * (r.getHeight() - 4) / 127.0)) * kS; }   // dev/video
    juce::Point<int> devPanPoint(int t, int pan) const { const auto r = panRect(t); return juce::Point<int>(r.getX() + 1 + juce::roundToInt(pan * (r.getWidth() - 3) / 127.0), r.getCentreY()) * kS; }
    juce::Point<int> devButtonPoint(int t, bool solo) const { return buttonRect(t, solo).getCentre() * kS; }
private:
    struct Hit { int track = -1; What what = Select; };
    Hit hitAt(juce::Point<int> lcd) const;
    int colW() const { return (getWidth() / kS - 6) / 16; }
    int colX(int t) const { return 3 + t * colW(); }
    juce::Rectangle<int> panRect(int t) const;
    juce::Rectangle<int> faderRect(int t) const;
    juce::Rectangle<int> buttonRect(int t, bool solo) const;
    void stepGroup(int t, int dir);   // MUTE GROUP: -- T1..T16 (FUNCTION = Alt + click / wheel on M)
    void modifierKeysChanged(const juce::ModifierKeys&) override { repaint(); }   // Alt shows / hides the groups
    int levelAt(int t, int y) const;
    int panAt(int t, int x) const;
    Hit m_drag;
};

// The UW sample manager, over the pages (as the MD's): the 48 ROM slots with their names and lengths. Click a slot;
// RENAME (or double-click / Enter), CLEAR (or Delete); RAM 1-4 > copies that RAM machine's recording into the slot
// (the sample memory reloads, so the RAM machines start empty, as on the unit). Arrows move, Esc closes.
class MdSamplePanel : public juce::Component, public juce::SettableTooltipClient {
public:
    static constexpr int kS = 3;
    std::function<juce::String(int slot)> name;          // slot = ROM 0..47
    std::function<double(int slot)> seconds;
    std::function<double(int ram)> ramSeconds;
    std::function<double()> memoryUsed;
    std::function<void(int slot)> onRename, onClear;
    std::function<void(int ram, int slot)> onCopyRam;
    std::function<void(int slot)> onResample;   // the selected track's sound into the slot
    std::function<int()> track;
    std::function<void()> onClose;
    void open() { setVisible(true); toFront(true); grabKeyboardFocus(); repaint(); }
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress& k) override;
    int selected() const { return m_sel; }
private:
    static constexpr int kCols = 4, kRows = 12;
    juce::Rectangle<int> slotRect(int i) const;
    juce::Rectangle<int> buttonRect(int b) const;   // 0 RENAME, 1 CLEAR, 2..5 RAM 1..4 >, 6 RESAMPLE Tn
    int m_sel = 0;
};

// The SOUND POOL: 64 sounds kept with the set. STORE puts the selected track's sound in the selected slot; the slot
// selected is what a click in GRID's P (sound lock) window gives a trig.
class MdPoolPanel : public juce::Component, public juce::SettableTooltipClient {
public:
    static constexpr int kS = 3, kSlots = 64;
    std::function<juce::String(int slot)> name;   // empty: a free slot
    std::function<void(int slot)> onStore, onRename, onClear, onPlay, onSelect;
    std::function<int()> track;
    std::function<void()> onClose;
    void open() { setVisible(true); toFront(true); grabKeyboardFocus(); repaint(); }
    void select(int slot);
    int selected() const { return m_sel; }
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDoubleClick(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress& k) override;
private:
    static constexpr int kCols = 4, kRows = 16;
    juce::Rectangle<int> slotRect(int i) const;
    juce::Rectangle<int> buttonRect(int b) const;   // 0 STORE Tn, 1 RENAME, 2 CLEAR, 3 PLAY ON Tn
    int m_sel = 0;
};

class MdLibraryDrop : public juce::Component {
public:
    static constexpr int kS = 2, kRowH = 12, kHeadH = 15, kFootH = 15, kLcdW = 220;
    explicit MdLibraryDrop(MdLibrary& lib) : m_lib(lib) { setWantsKeyboardFocus(true); }
    void openKits(const juce::String& currentKey, juce::Point<int> topLeft, int maxHeight);
    void openSounds(int machine, int track, const juce::String& currentKey, juce::Point<int> topLeft, int maxHeight);
    void close() { setVisible(false); if (onClosed) onClosed(); }
    bool showingKits() const { return m_kits; }
    std::function<void()> onClosed, onImport;
    std::function<void(const KitEntry&)> onLoadKit;
    std::function<void(const SoundEntry&)> onLoadSound;
    std::function<void(const juce::String& key, bool kit)> onAudition;   // the row's glyph: play / stop
    std::function<bool(const juce::String& key)> isPlaying;
    std::function<bool()> looping;                      // the audition loops (the toggle beside a playing row's stop glyph)
    std::function<void()> toggleLoop;
    std::function<void(bool kits)> onLibrary;           // the footer's LIBRARY: the panel on the kits / sounds tab
    void rebuild();
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override { m_hover = -1; repaint(); }
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;
private:
    struct Row { bool header = false; juce::String key, name, right; bool fav = false; KitEntry kit; SoundEntry sound; };
    void open(juce::Point<int> topLeft, int maxHeight);
    int listRows() const { return (getHeight() / kS - kHeadH - kFootH) / kRowH; }
    int rowAt(juce::Point<int> lcd) const;
    MdLibrary& m_lib;
    bool m_kits = true, m_alt = false;   // alt: kits = favourites only; sounds = every machine
    int m_machine = 0, m_track = 0;
    juce::String m_current;
    std::vector<Row> m_rows;
    int m_scroll = 0, m_hover = -1, m_countA = 0, m_countB = 0;
};

class MdSaveDialog : public juce::Component {
public:
    static constexpr int kS = 2, kLcdW = 240, kLcdH = 88;
    MdSaveDialog() { setWantsKeyboardFocus(true); }
    // projectOption: "" = none, else what ticking it does ("PROJECT X, KIT 03 T2"): the item also goes into that slot
    // versionOf: the loaded item's name: ticked (the default), the save is a new version of it; else a new item
    void open(const juce::String& title, const juce::String& name, const juce::String& projectOption = {}, const juce::String& versionOf = {});
    std::function<juce::String(const juce::String& name, bool intoProject, bool asVersion)> onSave;   // returns an error, empty on success
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
private:
    void save();
    juce::Rectangle<int> box() const { return juce::Rectangle<int>(0, 0, kLcdW * kS, kLcdH * kS).withCentre(getLocalBounds().getCentre()); }
    juce::String m_title, m_name, m_error, m_project, m_versionOf;
    bool m_intoProject = false, m_asVersion = true;
    juce::Rectangle<int> m_cancel, m_save, m_option, m_version;   // LCD px inside the box
};

} // namespace mnm::plugin::md
