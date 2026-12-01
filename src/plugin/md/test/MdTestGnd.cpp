// md-plugintest's checks of the GND machines beyond OS 1.63: GND-SN rebuilt on the host from its voice's state
// matches the DSP's own block word for word (the base GND-SW / GND-PU and GND-SN's extra oscillators stand on),
// GND-SW / PU play at GND-SN's pitch, the extra oscillators' intervals, and the machines in the editor.
#include <cmath>
#include <cstdio>
#include "MdProcessor.h"
#include "MdEditor.h"
#include "MdTests.h"

namespace mnm::plugin::md::test {

namespace {
// the period of a block of a steady tone (rising zero crossings, interpolated), in samples; 0 = none
double periodOf(const std::vector<float>& x)
{
    std::vector<double> at;
    for (size_t i = 1; i < x.size(); ++i)
        if (x[i - 1] < 0.0f && x[i] >= 0.0f) at.push_back(double(i - 1) + double(-x[i - 1]) / double(x[i] - x[i - 1]));
    if (at.size() < 4) return 0.0;
    return (at.back() - at.front()) / double(at.size() - 1);
}
}

// MD_GNDX_TEST
int mdGndXTest(TestEnv& env, const char* value)
{
    juce::ignoreUnused(value);
    int fails = 0;
    auto check = [&](bool ok, const juce::String& what) { std::printf("  %s %s\n", ok ? "ok  " : "FAIL", what.toRawUTF8()); fails += ok ? 0 : 1; };
    auto& p = env.proc;
    auto* e = p.engineForTests();
    if (!e) { std::printf("GNDX TEST FAILED (no engine)\n"); return 1; }
    auto set = [&](const juce::String& id, int v) { if (auto* q = p.apvts.getParameter(id)) q->setValueNotifyingHost(q->convertTo0to1(float(v))); };
    juce::AudioBuffer<float> buf(std::max(2, p.getTotalNumOutputChannels()), env.block);
    auto run = [&](int blocks) { for (int i = 0; i < blocks; ++i) { buf.clear(); juce::MidiBuffer none; p.processBlock(buf, none); } };
    auto machine = [&](int t, int id) { set(machineId(t), machineIndexOf(id)); p.syncMachineSideEffects(); };

    {   // GND-SN on the host = the DSP's, over trigs, knob turns and an LFO on its pitch
        e->setVerifyGnd(true);
        juce::Random r(11);
        for (int t = 0; t < 4; ++t) machine(t, 1);
        set(lfoId(0, 0), 0); set(lfoId(0, 1), 0); set(lfoId(0, 6), 90); set(lfoId(0, 5), 100);   // T1's LFO on its PTCH
        for (int i = 0; i < 3000; ++i) {
            if (i % 37 == 0) { const int t = r.nextInt(4); set(knobId(t, r.nextInt(4)), r.nextInt(128)); p.auditionTrack(t); }
            run(1);
        }
        set(lfoId(0, 6), 0);
        e->setVerifyGnd(false);
        check(e->gndChecked() > 5000 && e->gndMismatches() == 0,
              "GND-SN rebuilt from its state: " + juce::String(e->gndChecked()) + " blocks, " + juce::String(e->gndMismatches()) + " differ");
    }
    // one track at a time, its voice block (before the mixer)
    auto voice = [&](int t, int blocks) {   // the track's voice, every engine pass (before the mixer)
        std::vector<int32_t> raw;
        e->devCaptureVoice(t, &raw);
        run(blocks);
        e->devCaptureVoice(0, nullptr);
        std::vector<float> out;
        for (int32_t v : raw) out.push_back(float(v) / 8388608.0f);
        return out;
    };
    auto tone = [&](int id, std::initializer_list<std::pair<int, int>> knobs) {
        for (int t = 0; t < 16; ++t) set(levelId(t), t == 0 ? 127 : 0);
        machine(0, id);
        set(knobId(0, 0), 60); set(knobId(0, 1), 127);   // PTCH 60, DEC 127 (long)
        for (int k = 2; k < 8; ++k) set(knobId(0, k), 0);
        for (const auto& [k, v] : knobs) set(knobId(0, k), v);
        run(4);
        p.auditionTrack(0);
        run(2);
        return voice(0, 40);
    };
    const auto sn = tone(1, {}), sw = tone(4, {}), tri = tone(4, {{4, 127}}), pu = tone(5, {}), thin = tone(5, {{4, 120}});
    const double psn = periodOf(sn);
    if (std::getenv("MD_GNDX_DUMP")) {
        FILE* f = std::fopen(std::getenv("MD_GNDX_DUMP"), "w");
        for (size_t i = 0; i < 400; ++i) std::fprintf(f, "%zu %.5f %.5f %.5f %.5f\n", i, sn[i], sw[i], tri[i], pu[i]);
        std::fclose(f);
    }
    for (const auto& [name, w] : {std::pair<const char*, const std::vector<float>*>{"GND-SW saw", &sw}, {"GND-SW triangle", &tri},
                                  {"GND-PU square", &pu}, {"GND-PU narrow", &thin}}) {
        float peak = 0; for (float s : *w) peak = std::max(peak, std::abs(s));
        const double per = periodOf(*w);
        check(peak > 0.05f && per > 0 && std::abs(per / psn - 1.0) < 0.01,
              juce::String(name) + ": plays (peak " + juce::String(peak, 3) + ") at GND-SN's pitch (period " + juce::String(per, 2) + " / " + juce::String(psn, 2) + ")");
    }
    {   // a second oscillator in unison (PTC2 64) is the same wave; an octave up (88) is not, and keeps the pitch's period
        const auto same = tone(4, {{5, 64}}), oct = tone(4, {{5, 88}});
        double diff = 0; for (size_t i = 0; i < sw.size(); ++i) diff = std::max(diff, double(std::abs(same[i] - sw[i])));
        if (std::getenv("MD_GNDX_DUMP")) for (size_t i = 0; i < 80; i += 4) std::printf("    %zu sw %.4f same %.4f oct %.4f\n", i, sw[i], same[i], oct[i]);
        double diff2 = 0; for (size_t i = 0; i < sw.size(); ++i) diff2 = std::max(diff2, double(std::abs(oct[i] - sw[i])));
        check(diff < 1e-4 && diff2 > 0.01, "GND-SW PTC2: in unison the same wave (" + juce::String(diff, 6) + "), an octave up another (" + juce::String(diff2, 3) + ")");
        const auto sn3 = tone(1, {{4, 88}, {5, 78}});   // GND-SN with an octave and a fifth-ish: not the stock voice any more
        double d3 = 0; for (size_t i = 0; i < sn.size(); ++i) d3 = std::max(d3, double(std::abs(sn3[i] - sn[i])));
        check(d3 > 0.01, "GND-SN PTC2 / PTC3 add oscillators (" + juce::String(d3, 3) + ")");
    }
    {   // the editor: the SYNTHESIS labels, and TONAL's notes for GND-SW's PTCH
        machine(0, 4);
        const auto* m = p.machineInfo(4);
        check(m && m->labels[4] == "SHAP" && m->labels[7] == "UNIS", "GND-SW's knobs: " + juce::String(m ? (m->labels[4] + " " + m->labels[5] + " " + m->labels[6] + " " + m->labels[7]) : "-"));
        check(MdEditor::devPitchNames(4, 0) != nullptr, "TONAL names GND-SW's PTCH");
    }
    std::printf(fails ? "GNDX TEST FAILED (%d)\n" : "GNDX TEST OK\n", fails);
    return fails ? 1 : 0;
}

} // namespace mnm::plugin::md::test
