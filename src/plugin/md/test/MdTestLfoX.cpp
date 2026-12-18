// md-plugintest's checks of the LFO beyond the MD: the five shapes past its six (REV-LIN, REV-EXP, SINE, STEP, NOTCH),
// the speed division (1/2 .. 1/128) and SPD's Shift + wheel on the LFO page. The six stock shapes are the OS's own,
// checked word for word against its code by the TICK suite.
#include <cmath>
#include <cstdio>
#include <set>
#include "MdProcessor.h"
#include "MdEditor.h"
#include "one/SpecData.h"
#include "MdTests.h"

namespace mnm::plugin::md::test {

// MD_LFOX_TEST
int mdLfoXTest(TestEnv& env, const char* value)
{
    juce::ignoreUnused(value);
    int fails = 0;
    auto check = [&](bool ok, const juce::String& what) { std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); fails += ok ? 0 : 1; };
    auto& p = env.proc;
    auto* e = p.engineForTests();
    if (!e) { std::printf("LFOX TEST FAILED (no engine)\n"); return 1; }
    auto set = [&](const juce::String& id, int v) { if (auto* q = p.apvts.getParameter(id)) q->setValueNotifyingHost(q->convertTo0to1(float(v))); };
    juce::AudioBuffer<float> buf(std::max(2, p.getTotalNumOutputChannels()), env.block);
    auto run = [&](int blocks) { for (int i = 0; i < blocks; ++i) { buf.clear(); juce::MidiBuffer none; p.processBlock(buf, none); } };
    // T1's LFO on its own track, FREE, SPD 64, depth 0 (nothing moves; only the LFO's values are looked at)
    auto shape = [&](int s1, int type = 0, int div = 0) {
        set(lfoId(0, 0), 0); set(lfoId(0, 1), 0); set(lfoId(0, 2), s1); set(lfoId(0, 3), s1); set(lfoId(0, 4), type);
        set(lfoId(0, 5), 64); set(lfoId(0, 6), 0); set(lfoDivId(0), div);
        run(8);
    };
    auto& cpu = e->cpu();
    {   // SINE follows sin(phase), in step with TRI
        shape(8);
        double worst = 0;
        for (int i = 0; i < 400; ++i) {
            run(1);
            const double ph = cpu.lfoPhase(0) / 32768.0, v = cpu.lfoValue(0, 0) / 16384.0;
            worst = std::max(worst, std::abs(v - std::sin(6.283185307179586 * ph)));
        }
        check(worst < 0.06, "SINE is a sine of the phase (worst " + juce::String(worst, 3) + ", one update behind at most)");
    }
    {   // STEP: eight levels, rising
        shape(9);
        std::set<int> levels;
        for (int i = 0; i < 600; ++i) { run(1); levels.insert(cpu.lfoValue(0, 0)); }
        check(levels.size() == 8 && *levels.begin() == -0x4000 && *levels.rbegin() == 0x4000, "STEP: eight levels, bottom to top (" + juce::String(int(levels.size())) + ")");
    }
    {   // NOTCH: at the top most of the cycle, down to the bottom once
        shape(10);
        int top = 0, low = 0, n = 0;
        for (int i = 0; i < 600; ++i) { run(1); const int v = cpu.lfoValue(0, 0); top += v == 0x4000; low = std::min(low, v); ++n; }
        check(top > n * 3 / 4 && low <= -0x3000, "NOTCH: at the top " + juce::String(100 * top / n) + "% of the time, down to " + juce::String(low));
    }
    for (int s : {6, 7}) {   // REV-LIN / REV-EXP: 0 on a trig, rising to full
        shape(s, 1);
        p.auditionTrack(0);
        run(8);
        const int first = cpu.lfoValue(0, 0);
        run(400);
        const int later = cpu.lfoValue(0, 0);
        check(first < 0x2000 && later > first && later <= 0x4000, juce::String(s == 6 ? "REV-LIN" : "REV-EXP") + ": low after the trig (" + juce::String(first) + "), rising (" + juce::String(later) + ")");
    }
    {   // the division: 1/8 the speed is 1/8 the phase travelled
        auto travelled = [&](int div) {
            shape(0, 0, div);
            int64_t sum = 0;
            int last = cpu.lfoPhase(0);
            for (int i = 0; i < 2000; ++i) { run(1); const int ph = cpu.lfoPhase(0); sum += (ph - last + 0x8000) & 0x7FFF; last = ph; }
            return double(sum);
        };
        const double whole = travelled(0), eighth = travelled(3), slowest = travelled(7);
        check(whole > 0 && std::abs(eighth * 8.0 / whole - 1.0) < 0.02, "1/8 speed: " + juce::String(eighth / whole, 4) + " of the phase");
        check(slowest > 0 && std::abs(slowest * 128.0 / whole - 1.0) < 0.05, "1/128 speed still moves: " + juce::String(slowest / whole, 5));
    }
    {   // the page: Shift + wheel on SPD sets the division, and its label shows it; the new shapes have icons
        std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
        auto* med = dynamic_cast<MdEditor*>(ed.get());
        set(lfoDivId(0), 0);
        auto& page = med->devLfoPage();
        page.devShiftWheel(5, -1); page.devShiftWheel(5, -1);   // down twice: 1/4
        const int div = int(std::lround(p.apvts.getRawParameterValue(lfoDivId(0))->load()));
        const char* label = page.labelFor ? page.labelFor(5) : nullptr;
        check(div == 2 && label && juce::String(label) == "S/4", "Shift+wheel on SPD: 1/4, labelled " + juce::String(label ? label : "-"));
        page.devShiftWheel(5, 1); page.devShiftWheel(5, 1); page.devShiftWheel(5, 1);
        check(int(std::lround(p.apvts.getRawParameterValue(lfoDivId(0))->load())) == 0 && !page.labelFor(5), "back up to whole speed: SPD again");
        bool icons = true;
        for (int s = 0; s < kLfoShapeCount; ++s) icons = icons && mnm::uispec::icon(mnm::uispec::Icons::MdWave1, s) && mnm::uispec::icon(mnm::uispec::Icons::MdWave2, s);
        check(icons, "every shape has its icon, both ways up");
    }
    {   // a kit keeps the shapes past the MD's six (loading one, and taking it back)
        auto kit = p.captureMdKit();
        kit.lfos[0][2] = 8; kit.lfos[0][3] = 10;
        p.loadMdKit("lfox", kit, "LFOX");
        p.syncMachineSideEffects();
        const auto back = p.captureMdKit();
        check(int(std::lround(p.apvts.getRawParameterValue(lfoId(0, 2))->load())) == 8 && back.lfos[0][2] == 8 && back.lfos[0][3] == 10,
              "a loaded kit keeps SINE and NTCH (" + juce::String(int(back.lfos[0][2])) + ", " + juce::String(int(back.lfos[0][3])) + ")");
    }
    std::printf(fails ? "LFOX TEST FAILED (%d)\n" : "LFOX TEST OK\n", fails);
    return fails ? 1 : 0;
}

} // namespace mnm::plugin::md::test
