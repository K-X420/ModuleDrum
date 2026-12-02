// md-plugintest's checks of a track's DIRECTION (the sequencer, the extras message) and of the SEQ view (the 16 tracks'
// steps: painting, the marks, locks, the extras, LEN / SPD / DIR), done through the view as the mouse does them.
#include <cstdio>
#include <cstring>
#include <set>
#include "MdProcessor.h"
#include "MdEditor.h"
#include "MdSequencer.h"
#include "MdTests.h"

namespace mnm::plugin::md::test {

// MD_SEQV_TEST
int mdSeqViewTest(TestEnv& env, const char* value)
{
    juce::ignoreUnused(value);
    namespace dd = mnm::mddump;
    int fails = 0;
    auto check = [&](bool ok, const juce::String& what) { std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); fails += ok ? 0 : 1; };

    {   // DIRECTION in the sequencer: a 4-step track, each way
        dd::Pattern p;
        p.length = 16; p.trackLen[0] = 4;
        for (auto& row : p.locks) std::memset(row, 0xFF, sizeof(row));
        auto order = [&](int dir, int n) {
            p.trackDir[0] = uint8_t(dir);
            mnm::md::PatternPlayer pl(p);
            juce::String s;
            for (int k = 0; k < n; ++k) s << pl.stepOf(k, 0, true);
            return s;
        };
        check(order(dd::kDirForward, 8) == "01230123", "FWD: " + order(dd::kDirForward, 8));
        check(order(dd::kDirReverse, 8) == "32103210", "REV: " + order(dd::kDirReverse, 8));
        check(order(dd::kDirPingPong, 10) == "0123210123", "PING: " + order(dd::kDirPingPong, 10));
        const auto rnd = order(dd::kDirRandom, 32);
        std::set<juce::juce_wchar> seen;
        for (auto c : rnd) seen.insert(c);
        check(rnd == order(dd::kDirRandom, 32) && seen.size() == 4, "RND: every step, the same each time from the start (" + rnd + ")");
        p.trackDir[0] = dd::kDirForward;
        mnm::md::PatternPlayer plain(p);
        check(plain.stepOf(5, 0, false) == 5, "without the extras a track plays forward over the pattern");
        // the extras message keeps it (and an older reader's fields stay where they were)
        p.position = 3; p.trackDir[0] = dd::kDirPingPong; p.trackDir[5] = dd::kDirRandom;
        const auto msg = dd::encodePatternExtras(p);
        dd::Pattern back; int pos = -1;
        check(dd::decodePatternExtras(msg.data(), msg.size(), pos, back) && back.trackDir[0] == dd::kDirPingPong && back.trackDir[5] == dd::kDirRandom && back.trackLen[0] == 4,
              "the extras message carries each track's direction");
        // a slide goes to the next trig in the order the track plays: backward, from step 2 to step 0
        dd::Pattern s;
        s.length = 16; s.trackLen[0] = 4; s.trackDir[0] = dd::kDirReverse;
        for (auto& row : s.locks) std::memset(row, 0xFF, sizeof(row));
        s.trigs[0] = 0b101; s.slideEditAll = 1; s.slide = 0b100;
        s.setLock(0, 0, 2, 20); s.setLock(0, 0, 0, 100);
        mnm::md::PatternPlayer ps(s);
        int64_t k2 = 0;
        while (ps.stepOf(k2, 0, true) != 2) ++k2;
        const auto e = ps.trigAt(k2, 0, true);
        check(e.slideMask == 1 && e.slideTo[0] == 100, "REV: a slide from step 3 goes to step 1's lock (" + juce::String(e.slideTo[0]) + ")");
    }

    auto& p = env.proc;
    if (auto* a = p.apvts.getParameter(extrasId())) a->setValueNotifyingHost(1.0f);
    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    auto* med = dynamic_cast<MdEditor*>(ed.get());
    med->devToggleSeqView();
    auto& v = med->devSeqView();
    check(v.isVisible(), "SEQ opens over the pages");
    const int slot = med->devEditSlot();
    auto pat = [&] { return p.bankPattern(slot); };
    auto trig = [&](int t, int s) { const auto x = pat(); return x && ((x->trigs[t] >> s) & 1); };

    v.setTab(MdSeqView::Trigs);
    v.devCell(0, 0);
    check(trig(0, 0), "TRIG: a click places a trig (on an empty pattern too)");
    v.devStroke({{2, 0}, {2, 1}, {3, 1}, {4, 1}, {4, 2}});
    check(trig(2, 0) && trig(2, 1) && trig(3, 1) && trig(4, 1) && trig(4, 2), "TRIG: one drag paints across steps and down the tracks");
    v.devStroke({{2, 0}, {2, 1}}, true);
    check(!trig(2, 0) && !trig(2, 1) && trig(3, 1), "TRIG: a right-drag erases");
    v.devCell(0, 0);
    check(!trig(0, 0), "TRIG: a click on a trig takes it off");
    for (int s : {4, 12}) v.devCell(1, s);
    v.setTab(MdSeqView::Accent);
    v.devCell(1, 12);
    {
        const auto x = pat();
        const bool acc = x && (((x->accentEditAll ? x->accent : x->accentPerTrack[1]) >> 12) & 1);
        check(acc && trig(1, 12), "ACC: a click marks the step (its trig stays)");
    }
    v.setTab(MdSeqView::Retrig);
    v.devCell(1, 12);
    check(pat() && pat()->retrig[1][12] != 0 && trig(1, 12), "RTRG: a click gives the trig a retrig (it stays a trig)");
    v.devCell(1, 5);
    check(pat() && pat()->retrig[1][5] == 0, "RTRG: none on a step without a trig");
    v.setTab(MdSeqView::Cond);
    v.devCell(1, 4);
    check(pat() && pat()->cond[1][4] != 0, "COND: a click gives the trig a condition (" + juce::String(dd::conditionName(pat() ? pat()->cond[1][4] : 0)) + ")");
    v.devCell(1, 4, true);
    check(pat() && pat()->cond[1][4] == 0, "COND: a right-click takes it off");
    v.setTab(MdSeqView::Lock);
    v.devCell(1, 4);
    {
        const auto x = pat();
        const int row = x ? x->lockRow(1, med->devLaneParamValue()) : -1;
        check(row >= 0 && x->locks[row][4] <= 127, "LOCK: a click locks the knob on the trig, at its value now");
    }
    v.setTab(MdSeqView::Trigs);
    check(trig(1, 4) && trig(1, 12), "the snare's trigs are all still there after the other tabs' clicks");
    // LEN / SPD / DIR
    v.devSetting(3, 0, -10);
    v.devSetting(3, 2, 2);
    v.devSetting(5, 1, -1);
    check(pat() && pat()->trackLen[3] == 6 && pat()->trackDir[3] == dd::kDirPingPong && pat()->trackSpeed[5] == 3,
          "LEN 6, DIR PING, SPD 3/4 set from the rows");
    v.devSetting(3, 0, 0); v.devSetting(3, 2, 0);
    check(pat() && pat()->trackLen[3] == 0 && pat()->trackDir[3] == 0, "right-click: back to the pattern's");
    v.devSetting(3, 2, -1);
    check(pat() && pat()->trackDir[3] == dd::kDirRandom, "DIR goes round (FWD back to RND)");
    // one drag is one undo step
    v.devStroke({{8, 0}, {8, 1}, {8, 2}, {8, 3}});
    med->devUndo();
    check(!trig(8, 0) && !trig(8, 3), "a drag is undone in one step");
    v.close();
    check(!v.isVisible(), "SEQ closes");
    std::printf(fails ? "SEQV TEST FAILED (%d)\n" : "SEQV TEST OK\n", fails);
    return fails ? 1 : 0;
}

} // namespace mnm::plugin::md::test
