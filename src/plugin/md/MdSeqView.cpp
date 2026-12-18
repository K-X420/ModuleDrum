// The SEQ view: every track's steps, a row each (see MdSeqView.h)
#include "MdSeqView.h"
#include "one/Lcd.h"
#include "one/LcdDraw.h"

namespace mnm::plugin::md {

using namespace one;   // LcdCanvas and the LcdDraw helpers
namespace spec = mnm::uispec;
namespace dd = mnm::mddump;

namespace {
void arrow(LcdCanvas& cv, int x, int y, bool left, bool on)   // a 3 x 5 triangle (the small font has no < >)
{
    for (int i = 0; i < 3; ++i) for (int yy = i; yy < 5 - i; ++yy) cv.set(left ? x + 2 - i : x + i, y + yy, on);
}
void dotted(LcdCanvas& cv, int x, int y, int w, int h)   // an empty step: its outline dotted
{
    cv.dotsH(x, x + w - 1, y); cv.dotsH(x, x + w - 1, y + h - 1);
    cv.dotsV(x, y, y + h - 1); cv.dotsV(x + w - 1, y, y + h - 1);
}
const char* const kTabNames[MdSeqView::kTabs] = {"TRIG", "ACC", "SLD", "SWG", "LOCK", "TIME", "RTRG", "COND", "SND"};
// what a step does on each tab (its tooltip)
const char* const kHints[MdSeqView::kTabs] = {
    "Click or drag: paint trigs (down across tracks too). Right-drag: erase",
    "Click or drag: accents. Right-drag: off",
    "Click or drag: slides. Right-drag: off",
    "Click or drag: swing. Right-drag: off",
    "Click a trig: lock the knob (pick it at the top right). Drag up / down or wheel: its value (Shift: 8 at a time). Right-click: off",
    "Click a trig: nudge it. Drag up / down or wheel: earlier / later. Right-click: off",
    "Click a trig: a retrig. Drag or wheel: its rate. Shift+wheel: its length. Alt+wheel: its fade. Right-click: off",
    "Click a trig: a condition. Drag or wheel: which. Shift+wheel: the track's condition. Alt+wheel: what it decides (trig / locks). Right-click: off",
    "Click a trig: the pool sound selected. Drag or wheel: which. Right-click: off",
};
// the row's columns (LCD px)
constexpr int kNameX = 1, kNameW = 35, kMuteX = 37, kSoloX = 45, kBtnW = 7, kLenX = 54, kLenW = 12, kSpdX = 67, kSpdW = 15, kDirX = 83, kDirW = 18;
int kindOf(int tab) { return tab == MdSeqView::Cond ? 0 : tab == MdSeqView::Time ? 1 : tab == MdSeqView::Retrig ? 2 : 3; }
bool markOn(const dd::Pattern& p, int t, int s, int f)
{
    const uint32_t all[3] = {p.accentEditAll, p.slideEditAll, p.swingEditAll};
    const uint64_t global[3] = {p.accent, p.slide, p.swing}, own[3] = {p.accentPerTrack[t], p.slidePerTrack[t], p.swingPerTrack[t]};
    return ((all[f] ? global[f] : own[f]) >> s) & 1;
}
bool anyLock(const dd::Pattern& p, int t, int s)
{
    for (int q = 0; q < 24; ++q) if (const int r = p.lockRow(t, q); r >= 0 && p.locks[r][s] <= 127) return true;
    return false;
}
}

std::shared_ptr<const dd::Pattern> MdSeqView::current() const
{
    if (auto p = pattern ? pattern() : nullptr) return p;
    static const auto empty = [] {
        auto e = std::make_shared<dd::Pattern>();
        e->accentEditAll = e->slideEditAll = e->swingEditAll = 1;
        return std::shared_ptr<const dd::Pattern>(e);
    }();
    return empty;
}

int MdSeqView::lengthOf(const dd::Pattern& p, int t) const
{
    const int len = juce::jlimit(1, 64, int(p.length));
    return extrasOn() && p.trackLen[t] > 0 && p.trackLen[t] < len ? int(p.trackLen[t]) : len;
}

int MdSeqView::pages() const
{
    const auto p = current();
    return p ? juce::jlimit(1, 4, (juce::jlimit(1, 64, int(p->length)) + 15) / 16) : 1;
}

juce::Rectangle<int> MdSeqView::tabRect(int i) const
{
    int x = 92;
    for (int k = 0; k < i; ++k) x += LcdCanvas::textWidth(spec::kFontTiny3x5, kTabNames[k]) + 6;
    return {x, 1, LcdCanvas::textWidth(spec::kFontTiny3x5, kTabNames[i]) + 5, kTitleH - 1};
}

bool MdSeqView::valueOf(const dd::Pattern& p, int t, int s, juce::String& text) const
{
    switch (m_tab) {
    case Lock: {
        const int r = lockParam ? p.lockRow(t, lockParam()) : -1;
        if (r < 0 || p.locks[r][s] > 127) return false;
        text = juce::String(int(p.locks[r][s]));
        return true;
    }
    case Time: if (!p.micro[t][s]) return false; text = (p.micro[t][s] > 0 ? "+" : "") + juce::String(int(p.micro[t][s])); return true;
    case Retrig: {
        const uint8_t r = p.retrig[t][s];
        if (!r) return false;
        text = "X" + juce::String(dd::retrigHits(r)) + (dd::retrigSteps(r) > 1 ? "/" + juce::String(dd::retrigSteps(r)) : juce::String());
        return true;
    }
    case Cond: if (!p.cond[t][s]) return false; text = juce::String(dd::conditionName(p.cond[t][s])).toUpperCase(); return true;
    case Sound: if (!p.soundLock[t][s]) return false; text = "P" + juce::String(int(p.soundLock[t][s])); return true;
    default: return false;
    }
}

void MdSeqView::follow()
{
    if (!isVisible()) return;
    const int s = playStep ? playStep() : -1;
    if (s < 0) m_pinned = false;
    else if (!m_pinned) m_page = juce::jlimit(0, pages() - 1, s / 16);
    m_page = juce::jlimit(0, pages() - 1, m_page);
    repaint();
}

void MdSeqView::paint(juce::Graphics& g)
{
    const int ex = gridX() - kGridX;   // the track column's share of the width left over
    const int w = lcdW(), h = lcdH();
    LcdCanvas cv(w, h);
    cv.fillRect(0, 0, w, h, false);
    frame(cv, {0, 0, w, h});
    const auto p = current();
    const bool xtra = extrasOn();
    {   // the title: SEQ, the pattern, its pages, the tabs, X
        cv.fillRect(0, 0, w, kTitleH, true);
        cv.text(spec::kFontBold8, "SEQ", 4, 1, false);
        cv.text(spec::kFontTiny3x5, (patternName ? patternName() : juce::String()).toRawUTF8(), 28, 3, false);
        arrow(cv, 48, 3, true, false);
        for (int i = 0; i < 4; ++i) {
            const int x = 54 + 6 * i;
            if (i >= pages()) { cv.set(x + 1, 5, false); continue; }
            if (i == m_page) cv.fillRect(x, 3, 4, 5, false);
            else { cv.fillRect(x, 3, 4, 1, false); cv.fillRect(x, 7, 4, 1, false); cv.fillRect(x, 3, 1, 5, false); cv.fillRect(x + 3, 3, 1, 5, false); }
        }
        arrow(cv, 80, 3, false, false);
        for (int i = 0; i < kTabs; ++i) {
            const auto r = tabRect(i);
            const bool off = needsExtras(i) && !xtra;
            if (i == m_tab) cv.fillRect(r.getX(), r.getY(), r.getWidth(), r.getHeight(), false);
            cv.text(spec::kFontTiny3x5, kTabNames[i], r.getX() + 3, 3, i == m_tab);
            if (off) for (int x = r.getX() + 2; x < r.getRight() - 2; x += 2) cv.set(x, 6, i != m_tab);   // XTRA off: struck through
        }
        if (m_tab == Lock) {   // the knob LOCK edits: < PTCH >
            const int x = lockPickerX();
            const juce::String n = lockName ? lockName() : juce::String();
            arrow(cv, x, 3, true, false);
            cv.text(spec::kFontTiny3x5, n.toRawUTF8(), x + 6, 3, false);
            arrow(cv, x + 6 + LcdCanvas::textWidth(spec::kFontTiny3x5, n.toRawUTF8()) + 3, 3, false, false);
        }
        cv.text(spec::kFontBold8, "X", w - 10, 1, false);
    }
    {   // the column heads and the step numbers
        cv.text(spec::kFontTiny3x5, "TRACK", kNameX + 1, kHeadY, true);
        cv.text(spec::kFontTiny3x5, "M", (kMuteX + ex) + 2, kHeadY, true);
        cv.text(spec::kFontTiny3x5, "S", (kSoloX + ex) + 2, kHeadY, true);
        cv.textCentred(spec::kFontTiny3x5, "LEN", (kLenX + ex), kLenW, kHeadY, true);
        cv.textCentred(spec::kFontTiny3x5, "SPD", (kSpdX + ex), kSpdW, kHeadY, true);
        cv.textCentred(spec::kFontTiny3x5, "DIR", (kDirX + ex), kDirW, kHeadY, true);
        for (int i = 0; i < 16; ++i) {
            const int s = m_page * 16 + i;
            cv.textCentred(spec::kFontTiny3x5, juce::String(s + 1).toRawUTF8(), cellX(i), cellW() - 1, kHeadY, true);
            if (i % 4 == 0) cv.fillRect(cellX(i), kHeadY + 6, cellW() - 1, 1, true);   // the beats: under the number, a row clear of the steps
        }
    }
    const int rh = rowH(), cw = cellW() - 1;
    for (int t = 0; t < 16; ++t) {
        const auto r = row ? row(t) : Row{};
        const int y = rowY(t), bh = rh - 1;
        {   // the track: number and machine (inverted: selected), M, S
            if (r.selected) cv.fillRect(kNameX, y, (kNameW + ex), bh, true);
            cv.text(spec::kFontTiny3x5, juce::String(t + 1).toRawUTF8(), kNameX + 1 + (t < 9 ? 4 : 0), y + (bh - 5) / 2, !r.selected);
            cv.text(spec::kFontTiny3x5, fit(spec::kFontTiny3x5, r.family + " " + r.machine, (kNameW + ex) - 11).toRawUTF8(), kNameX + 10, y + (bh - 5) / 2, !r.selected);
            for (const bool solo : {false, true}) {
                const int x = solo ? (kSoloX + ex) : (kMuteX + ex);
                const bool on = solo ? r.solo : r.mute;
                if (on) cv.fillRect(x, y, kBtnW, bh, true);
                const int gy = y + (bh - 5) / 2;
                if (solo) cv.text(spec::kFontTiny3x5, "S", x + 2, gy, !on);
                else {
                    static const char* const glyphM[5] = {"#...#", "##.##", "#.#.#", "#...#", "#...#"};
                    for (int yy = 0; yy < 5; ++yy) for (int xx = 0; xx < 5; ++xx) if (glyphM[yy][xx] == '#') cv.set(x + 1 + xx, gy + yy, !on);
                }
            }
        }
        if (!p) continue;
        {   // LEN SPD DIR: inverted where the track has its own; dotted with XTRA off (the sequencer ignores them)
            const int len = lengthOf(*p, t);
            const struct { int x, w; juce::String text; bool own; } box[3] = {
                {(kLenX + ex), kLenW, juce::String(len), xtra && p->trackLen[t] > 0},
                {(kSpdX + ex), kSpdW, juce::String(dd::trackSpeedName(xtra ? p->trackSpeed[t] : 0)), xtra && p->trackSpeed[t] != 0},
                {(kDirX + ex), kDirW, juce::String(dd::trackDirName(xtra ? p->trackDir[t] : 0)), xtra && p->trackDir[t] != 0}};
            for (const auto& b : box) {
                if (b.own) cv.fillRect(b.x, y, b.w, bh, true);
                if (!xtra) cv.dotsH(b.x, b.x + b.w - 1, y + bh - 1);
                cv.textCentred(spec::kFontTiny3x5, fit(spec::kFontTiny3x5, b.text, b.w - 2).toRawUTF8(), b.x, b.w, y + (bh - 5) / 2, !b.own);
            }
        }
        const int len = lengthOf(*p, t);
        for (int i = 0; i < 16; ++i) {
            const int s = m_page * 16 + i, x = cellX(i);
            if (s >= len) { cv.set(x + cw / 2, y + bh / 2, true); continue; }   // past the track's length
            const bool trig = (p->trigs[t] >> s) & 1, lockTrig = (p->lockTrigs[t] >> s) & 1;
            switch (m_tab) {
            case Trigs:
                if (trig) {
                    cv.fillRect(x, y, cw, bh, true);
                    // what else the step has, in paper: locks (the top right corner), a condition (a dot bottom left),
                    // a timing nudge (a tick where it lands), a retrig (dots across), a sound lock (a dot top left)
                    if (anyLock(*p, t, s)) { cv.set(x + cw - 1, y, false); cv.set(x + cw - 2, y, false); cv.set(x + cw - 1, y + 1, false); }
                    if (p->cond[t][s]) { cv.set(x + 1, y + bh - 2, false); cv.set(x + 2, y + bh - 2, false); }
                    if (p->micro[t][s]) cv.fillRect(juce::jlimit(x + 1, x + cw - 2, x + cw / 2 + p->micro[t][s] * cw / 48), y + bh - 3, 1, 2, false);
                    if (p->retrig[t][s]) for (int xx = x + 2; xx < x + cw - 2; xx += 2) cv.set(xx, y + bh / 2, false);
                    if (p->soundLock[t][s]) cv.set(x + 1, y + 1, false);
                } else if (lockTrig) {
                    frame(cv, {x, y, cw, bh});
                    cv.fillRect(x + cw / 2 - 1, y + bh / 2 - 1, 2, 2, true);
                } else {
                    dotted(cv, x, y, cw, bh);
                }
                break;
            case Accent: case Slide: case Swing: {
                const bool mark = markOn(*p, t, s, m_tab - Accent);
                if (mark && trig) cv.fillRect(x, y, cw, bh, true);
                else if (mark) { frame(cv, {x, y, cw, bh}); for (int yy = y + 2; yy < y + bh - 1; yy += 2) for (int xx = x + 2 + (yy & 1); xx < x + cw - 1; xx += 2) cv.set(xx, yy, true); }
                else if (trig) frame(cv, {x, y, cw, bh});
                else dotted(cv, x, y, cw, bh);
                break;
            }
            default: {   // a value per trig (LOCK and COND: a trigless lock's too)
                const bool owner = trig || ((m_tab == Lock || m_tab == Cond) && lockTrig);
                if (!owner) { dotted(cv, x, y, cw, bh); break; }
                juce::String text;
                if (valueOf(*p, t, s, text)) {
                    cv.fillRect(x, y, cw, bh, true);
                    cv.textCentred(spec::kFontTiny3x5, fit(spec::kFontTiny3x5, text, cw - 1).toRawUTF8(), x, cw, y + (bh - 5) / 2, false);
                } else {
                    frame(cv, {x, y, cw, bh});
                    if (lockTrig && !trig) cv.fillRect(x + cw / 2 - 1, y + bh / 2 - 1, 2, 2, true);
                }
                break;
            }
            }
            if (r.play == s) {   // the step it plays now: outlined outside the cell
                cv.fillRect(x - 1, y - 1, cw + 2, 1, true);
                cv.fillRect(x - 1, y + bh, cw + 2, 1, true);
                cv.invertRect(x, y + bh - 1, cw, 1);
            }
        }
    }
    cv.draw(g, 0, 0, kS);
}

int MdSeqView::lockPickerX() const
{
    const int nw = LcdCanvas::textWidth(spec::kFontTiny3x5, (lockName ? lockName() : juce::String("PTCH")).toRawUTF8());
    return juce::jmax(tabRect(kTabs - 1).getRight() + 6, lcdW() - 18 - (6 + nw + 6));
}

MdSeqView::Hit MdSeqView::hitAt(juce::Point<int> p) const
{
    const int ex = gridX() - kGridX;   // the track column's share of the width left over
    const int w = lcdW(), h = lcdH();
    if (p.y < kTitleH) {
        if (p.x >= w - 14) return {Close};
        if (p.x >= 46 && p.x < 53) return {PagePrev};
        if (p.x >= 78 && p.x < 86) return {PageNext};
        if (p.x >= 53 && p.x < 78) return {PageDot, -1, -1, (p.x - 54) / 6};
        for (int i = 0; i < kTabs; ++i) if (tabRect(i).contains(p.x, 2)) return {Tabs, -1, -1, i};
        if (m_tab == Lock && p.x >= lockPickerX() - 2) {   // < name >: the arrows step, the name takes the wheel
            const int nx = lockPickerX() + 6 + LcdCanvas::textWidth(spec::kFontTiny3x5, (lockName ? lockName() : juce::String()).toRawUTF8());
            if (p.x < lockPickerX() + 5) return {LockPrev};
            if (p.x < nx + 2) return {LockNext, -1, -1, 0};
            if (p.x < nx + 8) return {LockNext};
        }
        return {};
    }
    const int t = rowAt(p.y);
    if (t < 0) return {};
    if (p.x < (kMuteX + ex)) return {Name, t};
    if (p.x < (kSoloX + ex)) return {Mute, t};
    if (p.x < (kSoloX + ex) + kBtnW + 1) return {Solo, t};
    if (p.x >= (kLenX + ex) && p.x < (kLenX + ex) + kLenW) return {Len, t};
    if (p.x >= (kSpdX + ex) && p.x < (kSpdX + ex) + kSpdW) return {Spd, t};
    if (p.x >= (kDirX + ex) && p.x < (kDirX + ex) + kDirW) return {Dir, t};
    for (int i = 0; i < 16; ++i)
        if (p.x >= cellX(i) && p.x < cellX(i) + cellW()) return {Cell, t, m_page * 16 + i};
    return {};
}

void MdSeqView::cellDown(const Hit& h, bool right, bool shift)
{
    juce::ignoreUnused(shift);
    const auto p = current();
    if (!p || h.step >= lengthOf(*p, h.track)) return;
    if (needsExtras(m_tab) && !extrasOn()) { if (say) say("XTRA OFF"); return; }
    if (touch) touch(h.track);
    const int t = h.track, s = h.step;
    const bool trig = (p->trigs[t] >> s) & 1;
    m_stroke = {};
    m_stroke.active = true;
    m_stroke.track = t; m_stroke.step = s;
    m_stroke.seen[t] |= 1ull << s;
    switch (m_tab) {
    case Trigs:
        m_stroke.on = !right && !trig;
        if (onPaint) onPaint(s, m_stroke.on, true);
        break;
    case Accent: case Slide: case Swing:
        m_stroke.on = !right && !markOn(*p, t, s, m_tab - Accent);
        if (onMarkPaint) onMarkPaint(s, m_tab - Accent, m_stroke.on, true);
        break;
    default: {
        juce::String text;
        const bool has = valueOf(*p, t, s, text);
        if (!right && has) { m_stroke.value = true; break; }   // a value there: dragging turns it
        m_stroke.on = !right;
        if (m_tab == Lock) {
            if (right) { if (onLockClear) onLockClear(s, true); }
            else if (onLockSet) onLockSet(s, lockKit ? lockKit(t) : 64, true);
        } else if (onExtraPaint) onExtraPaint(s, kindOf(m_tab), m_stroke.on, true);
        break;
    }
    }
    repaint();
}

void MdSeqView::cellDrag(const Hit& h)
{
    if (h.part != Cell || h.track < 0 || ((m_stroke.seen[h.track] >> h.step) & 1)) return;
    const auto p = current();
    if (!p || h.step >= lengthOf(*p, h.track)) return;
    m_stroke.seen[h.track] |= 1ull << h.step;
    if (h.track != m_stroke.track && touch) { touch(h.track); m_stroke.track = h.track; }
    const int s = h.step;
    switch (m_tab) {
    case Trigs: if (onPaint) onPaint(s, m_stroke.on, false); break;
    case Accent: case Slide: case Swing: if (onMarkPaint) onMarkPaint(s, m_tab - Accent, m_stroke.on, false); break;
    case Lock:
        if (m_stroke.on) { if (onLockSet) onLockSet(s, lockKit ? lockKit(h.track) : 64, false); }
        else if (onLockClear) onLockClear(s, false);
        break;
    default: if (onExtraPaint) onExtraPaint(s, kindOf(m_tab), m_stroke.on, false); break;
    }
    repaint();
}

void MdSeqView::devCell(int track, int step, bool right)
{
    Hit h{Cell, track, step};
    cellDown(h, right, false);
    m_stroke.active = false;
}

juce::Point<int> MdSeqView::devSettingPoint(int track, int what) const
{
    static const Part parts[4] = {Len, Spd, Dir, Name};
    int x0 = -1, x1 = 0;
    const int y = rowY(track) + rowH() / 2;
    for (int x = 0; x < lcdW(); ++x) if (hitAt({x, y}).part == parts[what & 3]) { if (x0 < 0) x0 = x; x1 = x; }
    return juce::Point<int>((x0 + x1) / 2, y) * kS;
}

void MdSeqView::devStroke(const std::vector<std::pair<int, int>>& cells, bool right)
{
    if (cells.empty()) return;
    cellDown({Cell, cells[0].first, cells[0].second}, right, false);
    for (size_t i = 1; i < cells.size(); ++i) cellDrag({Cell, cells[i].first, cells[i].second});
    m_stroke.active = false;
}

void MdSeqView::mouseDown(const juce::MouseEvent& e)
{
    const auto h = hitAt(e.getPosition() / kS);
    const bool right = e.mods.isPopupMenu();
    switch (h.part) {
    case Close: close(); return;
    case Tabs:
        setTab(h.index);
        if (needsExtras(h.index) && !extrasOn() && say) say("XTRA OFF");
        return;
    case PagePrev: m_pinned = true; setPage(juce::jmax(0, m_page - 1)); return;
    case PageNext: m_pinned = true; setPage(juce::jmin(pages() - 1, m_page + 1)); return;
    case PageDot: if (h.index < pages()) { m_pinned = true; setPage(h.index); } return;
    case LockPrev: if (onLockParam) onLockParam(-1); repaint(); return;
    case LockNext: if (h.index != 0 && onLockParam) onLockParam(1); repaint(); return;
    case Name: if (onToggle) onToggle(h.track, 2); repaint(); return;
    case Mute: if (onToggle) onToggle(h.track, 0); repaint(); return;
    case Solo: if (onToggle) onToggle(h.track, 1); repaint(); return;
    case Len: case Spd: case Dir: {
        if (!extrasOn()) { if (say) say("XTRA OFF"); return; }
        const int what = h.part == Len ? 0 : h.part == Spd ? 1 : 2;
        if (touch) touch(h.track);
        if (right) { if (onSetting) onSetting(h.track, what, 0); }   // back to the pattern's
        else if (what == 2) { if (onSetting) onSetting(h.track, 2, 1); }   // DIR: the next one
        else { m_stroke = {}; m_stroke.active = true; m_stroke.value = true; m_stroke.track = h.track; m_stroke.step = -1 - what; m_stroke.y0 = e.y; }
        repaint();
        return;
    }
    case Cell:
        cellDown(h, right, e.mods.isShiftDown());
        m_stroke.y0 = e.y;
        return;
    default: return;
    }
}

void MdSeqView::mouseDrag(const juce::MouseEvent& e)
{
    if (!m_stroke.active) return;
    if (m_stroke.value) {   // a value turned: up = more, one step per 6 screen px
        const int steps = (m_stroke.y0 - e.y) / 6;
        const int delta = steps - m_stroke.turned;
        if (delta == 0) return;
        m_stroke.turned = steps;
        const int t = m_stroke.track, s = m_stroke.step;
        if (s < 0) { if (onSetting) onSetting(t, -1 - s, delta); }   // LEN / SPD
        else if (m_tab == Lock) { if (onLockWheel) onLockWheel(s, delta); }
        else if (onExtraWheel) onExtraWheel(s, kindOf(m_tab), delta, false);
        repaint();
        return;
    }
    cellDrag(hitAt(e.getPosition() / kS));
}

void MdSeqView::mouseUp(const juce::MouseEvent&) { m_stroke.active = false; }

void MdSeqView::mouseMove(const juce::MouseEvent& e)
{
    const auto h = hitAt(e.getPosition() / kS);
    if (h.part == m_hover.part && h.track == m_hover.track && h.index == m_hover.index) return;
    m_hover = h;
    switch (h.part) {
    case Name: setTooltip("Click: select the track and play it"); break;
    case Mute: setTooltip("Mute"); break;
    case Solo: setTooltip("Solo"); break;
    case Len: setTooltip("The track's own length (drag or wheel; right-click: the pattern's)"); break;
    case Spd: setTooltip("The track's own speed (drag or wheel; right-click: the pattern's)"); break;
    case Dir: setTooltip("The order the track's steps play in: FWD, REV, PING (back and forth), RND (click or wheel; right-click: FWD)"); break;
    case Tabs: setTooltip("What the steps show and what a click does"); break;
    case Cell: setTooltip(needsExtras(m_tab) && !extrasOn() ? juce::String("XTRA is off: turn it on in the PTN tab") : juce::String(kHints[m_tab])); break;
    case LockPrev: case LockNext: setTooltip("The knob LOCK edits (click the arrows or wheel here)"); break;
    case PagePrev: case PageNext: case PageDot: setTooltip("The page (16 steps) shown"); break;
    default: setTooltip({}); break;
    }
}

void MdSeqView::mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float d = (std::abs(w.deltaY) >= std::abs(w.deltaX) ? w.deltaY : -w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
    static juce::uint32 last = 0;
    const auto now = juce::Time::getMillisecondCounter();
    if (d == 0.0f || (w.isSmooth && now - last < 60)) return;
    last = now;
    const int dir = d > 0.0f ? 1 : -1;
    const auto h = hitAt(e.getPosition() / kS);
    switch (h.part) {
    case Tabs: setTab((m_tab - dir + kTabs) % kTabs); return;
    case PagePrev: case PageNext: case PageDot: m_pinned = true; setPage(juce::jlimit(0, pages() - 1, m_page - dir)); return;
    case LockPrev: case LockNext: if (onLockParam) onLockParam(-dir); repaint(); return;
    case Len: case Spd: case Dir:
        if (!extrasOn()) { if (say) say("XTRA OFF"); return; }
        if (touch) touch(h.track);
        if (onSetting) onSetting(h.track, h.part == Len ? 0 : h.part == Spd ? 1 : 2, dir);
        repaint();
        return;
    case Cell: {
        if (m_tab == Trigs || m_tab == Accent || m_tab == Slide || m_tab == Swing) return;
        if (needsExtras(m_tab) && !extrasOn()) { if (say) say("XTRA OFF"); return; }
        if (touch) touch(h.track);
        if (m_tab == Lock) { if (onLockWheel) onLockWheel(h.step, dir * (e.mods.isShiftDown() ? 8 : 1)); }
        else if (e.mods.isAltDown()) { if (onExtraAltWheel) onExtraAltWheel(h.step, kindOf(m_tab), dir); }
        else if (onExtraWheel) onExtraWheel(h.step, kindOf(m_tab), dir, e.mods.isShiftDown());
        repaint();
        return;
    }
    default: return;
    }
}

bool MdSeqView::keyPressed(const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { close(); return true; }
    if (k == juce::KeyPress::leftKey) { m_pinned = true; setPage(juce::jmax(0, m_page - 1)); return true; }
    if (k == juce::KeyPress::rightKey) { m_pinned = true; setPage(juce::jmin(pages() - 1, m_page + 1)); return true; }
    if (k == juce::KeyPress::tabKey) { setTab((m_tab + (k.getModifiers().isShiftDown() ? kTabs - 1 : 1)) % kTabs); return true; }
    return false;
}

} // namespace mnm::plugin::md
