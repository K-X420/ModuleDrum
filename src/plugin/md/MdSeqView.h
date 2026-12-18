// The SEQ view, over the pages (as the mixer): the 16 tracks' steps at once, a row each, a page of 16 steps at a time.
// A row: its machine, M / S, and its own length (LEN), speed (SPD) and direction (DIR); then its steps. The tabs pick
// what the steps show and what a click or a drag does: TRIG paints trigs, ACC / SLD / SWG the marks, LOCK one
// knob's locks (the bottom line picks the knob), TIME micro-timing, RTRG retrigs, COND conditions, SND sound locks.
// The edits are GRID's own (the editor's track keys do them on the touched row's track, which becomes the selected one),
// so their undo, their rules and their messages are the same.
#pragma once
#include <array>
#include <functional>
#include <memory>
#include <vector>
#include <juce_gui_basics/juce_gui_basics.h>
#include "MdDump.h"

namespace mnm::plugin::md {

class MdSeqView : public juce::Component, public juce::SettableTooltipClient {
public:
    static constexpr int kS = 3;
    enum Tab { Trigs, Accent, Slide, Swing, Lock, Time, Retrig, Cond, Sound, kTabs };
    struct Row {
        juce::String family, machine;
        bool mute = false, solo = false, selected = false;
        int play = -1;   // the step it plays now (-1: not playing)
    };
    std::function<Row(int track)> row;
    std::function<std::shared_ptr<const mnm::mddump::Pattern>()> pattern;   // the pattern shown (GRID's)
    std::function<juce::String()> patternName;
    std::function<bool()> extras;              // XTRA on (lengths, speeds, directions, TIME / RTRG / COND / SND)
    std::function<int()> playStep;             // the pattern's playing step (-1: stopped), for the page to follow
    // edits: touch(t) first (the row's track becomes the selected one), then GRID's own, on that track
    std::function<void(int track)> touch;
    std::function<void(int track, int what)> onToggle;   // 0 mute, 1 solo, 2 select and play
    std::function<void(int track, int what, int delta)> onSetting;   // 0 LEN, 1 SPD, 2 DIR; delta 0: back to the pattern's
    std::function<void(int s, bool on, bool first)> onPaint;
    std::function<void(int s, int mark, bool on, bool first)> onMarkPaint;
    std::function<void(int s, int v, bool first)> onLockSet;
    std::function<void(int s, bool first)> onLockClear;
    std::function<void(int s, int delta)> onLockWheel;
    std::function<int()> lockParam;            // 0..23, the knob LOCK shows
    std::function<juce::String()> lockName;    // "FLTF"
    std::function<int(int track)> lockKit;     // that knob's value on the track (a new lock starts there)
    std::function<void(int dir)> onLockParam;
    std::function<void(int s, int kind, bool on, bool first)> onExtraPaint;   // kind 0 COND, 1 TIME, 2 RTRG, 3 SND
    std::function<void(int s, int kind, int delta, bool shift)> onExtraWheel;
    std::function<void(int s, int kind, int delta)> onExtraAltWheel;
    std::function<void(const juce::String&)> say;   // a short message (the bar's STEP box)
    std::function<void()> onClose;

    void open() { m_pinned = false; setVisible(true); toFront(true); grabKeyboardFocus(); repaint(); }
    void close() { setVisible(false); if (onClose) onClose(); }
    void setTab(int t) { m_tab = juce::jlimit(0, kTabs - 1, t); repaint(); }
    int tab() const { return m_tab; }
    int page() const { return m_page; }
    void setPage(int p) { m_page = juce::jlimit(0, 3, p); repaint(); }
    void follow();   // the editor's timer: the page follows the playing step (unless one was picked)

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseWheelMove(const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed(const juce::KeyPress&) override;

    // dev / tests: a click or a drag at a cell, as the mouse would
    void devCell(int track, int step, bool right = false);
    void devStroke(const std::vector<std::pair<int, int>>& cells, bool right = false);   // a drag over (track, step) cells
    // dev / video: where things are (the component's px): a step's cell, a row's LEN / SPD / DIR / name (0..3), a tab
    juce::Point<int> devCellPoint(int track, int step) const { return juce::Point<int>(cellX(step & 15) + cellW() / 2, rowY(track) + rowH() / 2) * kS; }
    juce::Point<int> devSettingPoint(int track, int what) const;
    juce::Point<int> devTabPoint(int t) const { return tabRect(t).getCentre() * kS; }
    void devSetting(int track, int what, int delta) { if (touch) touch(track); if (onSetting) onSetting(track, what, delta); repaint(); }

private:
    enum Part { None, Tabs, PagePrev, PageNext, PageDot, Close, Name, Mute, Solo, Len, Spd, Dir, Cell, LockPrev, LockNext };
    struct Hit { Part part = None; int track = -1, step = -1, index = -1; };
    Hit hitAt(juce::Point<int> lcd) const;
    int lcdW() const { return getWidth() / kS; }
    int lcdH() const { return getHeight() / kS; }
    // the rows: as tall as fits (cells rowH() - 1 tall), spread down the whole height (the pixels left over go
    // between rows here and there)
    int rowH() const { return juce::jmax(7, (lcdH() - kRow0 - kFootH) / 16); }
    int rowY(int t) const { return kRow0 + t * (lcdH() - kRow0 - kFootH) / 16; }
    int rowAt(int y) const { for (int t = 0; t < 16; ++t) if (y >= rowY(t) && y < rowY(t) + rowH()) return t; return -1; }
    int lockPickerX() const;   // LOCK: the knob picker, in the title bar left of X
    int cellW() const { return juce::jmax(6, (lcdW() - kGridX - 2 - 3) / 16); }
    // the steps end at the right edge: what the cells' whole width leaves over goes to the track column on the left
    int gridX() const { return juce::jmax(kGridX, lcdW() - 2 - 3 - 16 * cellW()); }
    int cellX(int i) const { return gridX() + i * cellW() + i / 4; }
    juce::Rectangle<int> tabRect(int i) const;
    int pages() const;
    int lengthOf(const mnm::mddump::Pattern& p, int t) const;   // the steps the track plays (its own length, else the pattern's)
    bool extrasOn() const { return extras && extras(); }
    // the pattern shown, or (an empty slot) an empty one: the first trig painted there makes it
    std::shared_ptr<const mnm::mddump::Pattern> current() const;
    bool needsExtras(int tab) const { return tab == Time || tab == Retrig || tab == Cond || tab == Sound; }
    bool valueOf(const mnm::mddump::Pattern& p, int t, int s, juce::String& text) const;   // the tab's value there (false: none)
    void cellDown(const Hit& h, bool right, bool shift);
    void cellDrag(const Hit& h);
    static constexpr int kTitleH = 10, kHeadY = 11, kRow0 = 19, kFootH = 2, kGridX = 103;
    int m_tab = Trigs, m_page = 0;
    bool m_pinned = false;
    // a stroke: the cells it went over, painting on or off; or a value dragged (its start and the turns so far)
    struct Stroke { bool active = false, on = true, value = false; int track = -1, step = -1, y0 = 0, turned = 0; uint64_t seen[16] = {}; };
    Stroke m_stroke;
    Hit m_hover;
};

} // namespace mnm::plugin::md
