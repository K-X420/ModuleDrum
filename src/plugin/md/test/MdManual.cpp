// md-plugintest MD_MANUAL=<folder> <os.syx> <out.wav>: the manual's figures (docs/manual), the editor posed and drawn:
// a beat being made, a held step, the SEQ view, a song, the machine picker, the mixer. One PNG each, black on white.
#include <cmath>
#include <cstdio>
#include <juce_audio_formats/juce_audio_formats.h>
#include "MdProcessor.h"
#include "MdEditor.h"
#include "MdHands.h"
#include "MdTests.h"
#include "Skin.h"
#include "MdMachineText.h"

namespace mnm::plugin::md::test {

int mdManual(TestEnv& env, const char* folder)
{
    namespace dd = mnm::mddump;
    struct Head : juce::AudioPlayHead {
        double ppq = 0; bool playing = false;
        juce::Optional<PositionInfo> getPosition() const override { PositionInfo p; p.setPpqPosition(ppq); p.setBpm(124); p.setIsPlaying(playing); return p; }
    } head;
    auto owner = std::make_unique<MdProcessor>();
    auto& p = *owner;
    p.setFirmwarePath(juce::String(env.argv[1]), false);
    p.setPlayHead(&head);
    p.prepareToPlay(env.rate, env.block);
    const juce::File dir{juce::String(folder)};
    dir.createDirectory();
    auto set = [&](const juce::String& id, float v) { if (auto* q = p.apvts.getParameter(id)) q->setValueNotifyingHost(q->convertTo0to1(v)); };

    juce::AudioBuffer<float> hitBuf(p.getTotalNumOutputChannels(), env.block);
    auto hit = [&](int t, const juce::String& name) {   // one hit, two seconds, mono 32-bit float at env.rate: the drums' pictures are drawn from it
        juce::MemoryOutputStream out;
        const int lead = int(env.rate * 1.0 / env.block), blocks = int(env.rate * 2.0 / env.block);
        for (int b = -lead; b < blocks; ++b) {   // (what sounded before rings out first)
            juce::MidiBuffer m;
            if (b == 0) m.addEvent(juce::MidiMessage::noteOn(1, kTrackNotes[t], uint8_t(100)), 0);
            hitBuf.clear();
            p.processBlock(hitBuf, m);
            if (b >= 0) for (int i = 0; i < env.block; ++i) out.writeFloat(0.5f * (hitBuf.getSample(0, i) + hitBuf.getSample(1, i)));
        }
        dir.getChildFile(name + ".f32").replaceWithData(out.getData(), out.getDataSize());
    };
    for (int t = 0; t < kTracks; ++t) hit(t, "hit" + juce::String(t + 1).paddedLeft('0', 2));   // the default kit
    {   // every drum machine at its defaults, on track 1; and the kick with the locks of the parameter lock page
        const auto base = p.captureMdKit();
        auto load = [&](int id, int pitch = -1, int decay = -1) {
            auto k = base;
            k.models[0] = uint32_t(id);
            for (int q = 0; q < 8; ++q) k.params[0][q] = p.knobInfo().defaults[size_t(id)][size_t(q)];
            if (pitch >= 0) k.params[0][0] = uint8_t(pitch);
            if (decay >= 0) k.params[0][1] = uint8_t(decay);
            p.loadMdKit("m" + juce::String(id), k, "M");
            p.syncMachineSideEffects();
        };
        juce::String list;
        for (const auto& m : kMachines) {
            if (m.id == 0 || m.id >= 80) continue;
            load(m.id);
            hit(0, "m" + juce::String(m.id));
            juce::StringArray knobs;
            for (int q = 0; q < 8; ++q) knobs.add(juce::String(p.knobInfo().labels[size_t(m.id)][size_t(q)]).quoted());
            list << (list.isEmpty() ? "" : ",\n") << "{\"id\":" << m.id << ",\"name\":\"" << m.name << "\",\"text\":\"" << text::machineText(m.id) << "\",\"knobs\":[" << knobs.joinIntoString(",") << "]}";
        }
        dir.getChildFile("machines.json").replaceWithText("[" + list + "]");
        const int locks[5][2] = {{64, 64}, {100, 40}, {52, 118}, {112, 64}, {64, 14}};
        for (int i = 0; i < 5; ++i) { load(16, locks[i][0], locks[i][1]); hit(0, "lock" + juce::String(i + 1)); }
        // one snare through the track's effects (parameter, value), and into the delay and the reverb; GND-SN's oscillators
        struct Fx { const char* name; int id; std::vector<std::pair<int, int>> set; };
        const Fx fx[] = {{"plain", 17, {}}, {"amd", 17, {{8, 127}, {9, 60}}}, {"eq", 17, {{10, 70}, {11, 127}}}, {"lp", 17, {{12, 0}, {13, 45}}}, {"hp", 17, {{12, 90}}},
                         {"bp", 17, {{12, 60}, {13, 12}, {14, 60}}}, {"srr", 17, {{15, 105}}}, {"dist", 17, {{16, 110}}}, {"del", 17, {{19, 110}}}, {"rev", 17, {{20, 110}}},
                         {"sn1", 1, {{1, 90}}}, {"sn2", 1, {{1, 90}, {4, 45}, {5, 60}}}, {"sn3", 1, {{1, 90}, {7, 100}}}};
        for (const auto& f : fx) {
            auto k = base;
            k.models[0] = uint32_t(f.id);
            for (int q = 0; q < 8; ++q) k.params[0][q] = p.knobInfo().defaults[size_t(f.id)][size_t(q)];
            for (const auto& [q, v] : f.set) k.params[0][q] = uint8_t(v);
            p.loadMdKit(juce::String("fx") + f.name, k, "F");
            p.syncMachineSideEffects();
            hit(0, juce::String("fx-") + f.name);
        }
        p.loadMdKit("base", base, "BASE");
        p.syncMachineSideEffects();
    }
    std::printf("  hits at %g Hz\n", env.rate);
    auto kit = p.captureMdKit();
    kit.params[0][0] = 52; kit.params[0][1] = 70; kit.params[0][2] = 40; kit.params[0][3] = 34;
    p.loadMdKit("manual", kit, "FIRST KIT");
    dd::Dump d;
    auto pattern = [&](int slot, bool full) {
        dd::Pattern x;
        x.position = slot; x.length = 16; x.accentEditAll = x.slideEditAll = x.swingEditAll = 1; x.swing = 0xAAAAAAAAAAAAAAAAull; x.accentAmount = 64;
        for (auto& r : x.locks) std::fill(std::begin(r), std::end(r), uint8_t(0xFF));
        auto put = [&](int t, std::initializer_list<int> steps) { for (int s : steps) x.trigs[t] |= 1ull << (s - 1); };
        put(0, {1, 5, 9, 13});
        if (full) { put(1, {5, 13}); put(6, {3, 7, 11, 15}); put(7, {15}); put(4, {4, 12}); put(9, {1, 3, 5, 7, 9, 11, 13, 15}); put(5, {7, 10}); put(2, {14, 16}); }
        return x;
    };
    d.patterns = {pattern(0, true), pattern(1, true), pattern(2, false), pattern(3, true)};
    d.patterns[1].trigs[0] = 0x0421; d.patterns[3].trigs[1] = 0xF010;
    dd::Song song; song.name = "FIRST SONG";
    auto row = [&](int a, int times, int from, int to, int mutes = 0) { dd::SongRow r; r.bytes[0] = uint8_t(a); r.bytes[2] = uint8_t(times); r.bytes[3] = uint8_t(a == 0xFE ? from : 0); r.bytes[4] = uint8_t(mutes >> 8); r.bytes[5] = uint8_t(mutes); r.bytes[6] = r.bytes[7] = 0xFF; r.bytes[8] = uint8_t(a == 0xFE ? 0 : from); r.bytes[9] = uint8_t(to); song.rows.push_back(r); };
    row(2, 3, 0, 16); row(0, 3, 0, 16, 0x0220); row(1, 3, 0, 16); row(0xFE, 1, 1, 0); row(3, 0, 0, 16); row(0, 7, 0, 16); row(2, 1, 0, 16); row(0xFF, 0, 0, 0);
    d.songs.push_back(song);
    p.setPatternBank("manual", "MANUAL", d, 0);
    set(seqId(), 1.0f); set(patternId(), 0.0f);
    p.syncMachineSideEffects();

    std::unique_ptr<juce::AudioProcessorEditor> ed(p.createEditor());
    auto* med = dynamic_cast<MdEditor*>(ed.get());
    med->setVisible(true);
    med->devSkin(mnm::plugin::skin::presetSkin(mnm::plugin::skin::Preset::Custom, juce::Colours::black, juce::Colours::white));
    juce::AudioBuffer<float> buf(p.getTotalNumOutputChannels(), env.block);
    auto play = [&](double beats) { for (const double end = head.ppq + juce::jmax(0.001, beats); head.ppq < end;) { juce::MidiBuffer m; buf.clear(); p.processBlock(buf, m); if (!head.playing) break; /* (stopped: one block) */ head.ppq += env.block / env.rate * 124.0 / 60.0; } };
    auto shot = [&](const char* name) {
        med->refresh();
        const auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, 1.0f);
        juce::File png = dir.getChildFile(juce::String(name) + ".png");
        png.deleteFile();
        juce::PNGImageFormat pf;
        if (auto s = std::unique_ptr<juce::FileOutputStream>(png.createOutputStream())) pf.writeImageToStream(img, *s);
        std::printf("  %s\n", name);
    };
    play(0); med->refresh();
    shot("window");
    med->showGrid(-1);
    shot("grid");
    med->devHold(8);
    med->refresh();
    if (auto* q = p.apvts.getParameter(trackParamId(0, 0))) juce::ignoreUnused(q);
    p.editPattern(0, [](dd::Pattern& x) { x.setLock(0, 0, 8, 76); x.setLock(0, 1, 8, 104); });
    med->devHold(-1); med->devHold(8);
    shot("lock");
    med->devHold(-1);
    med->selectTrack(1); med->refresh(); shot("grid-sd"); med->selectTrack(6); shot("grid-ch"); med->selectTrack(0);
    med->devBarPart(MdSeqBar::Grid);
    med->devOutTab(0);
    med->devToggleSeqView();
    shot("seq");
    med->devToggleSeqView();
    med->devToggleMixer(); shot("mixer"); med->devToggleMixer();
    set(seqModeId(), 1.0f);
    head.playing = true; play(4.0 * 6 + 1.5);
    med->devOpenSong(0);
    shot("song");
    med->devSongEditor().setVisible(false);
    head.playing = false; play(0); set(seqModeId(), 0.0f);
    med->showMachinePicker(-1); shot("machines"); med->keyPressed(juce::KeyPress(juce::KeyPress::escapeKey));
    ed.reset(p.createEditor());   // (a fresh one: nothing open)
    med = dynamic_cast<MdEditor*>(ed.get());
    med->setVisible(true);
    med->devSkin(mnm::plugin::skin::presetSkin(mnm::plugin::skin::Preset::Custom, juce::Colours::black, juce::Colours::white));
    med->refresh();
    play(0); med->refresh();
    Hands hands(*med);
    auto key = [&](int k, int mods = 0) { med->keyPressed(juce::KeyPress(k, juce::ModifierKeys(mods), 0)); };
    for (const auto& [x, name] : {std::pair<int, const char*>{578, "master-del"}, {650, "master-eq"}, {715, "master-dyn"}}) { hands.click({x, 352}); shot(name); }
    med->devOpenMidi(0); shot("midi"); med->devOpenMidi(1); shot("inputs"); key(juce::KeyPress::escapeKey);
    for (auto* c : med->getChildren()) if (auto* m = dynamic_cast<MdMidiPanel*>(c)) m->setVisible(false);
    set(extrasId(), 1.0f);
    p.editPattern(0, [](dd::Pattern& x) {   // the hat with every extra; the tom with a lane of locks
        x.trigs[6] = 0x5555; x.cond[6][4] = uint8_t(dd::kCondFill); x.cond[6][12] = uint8_t(dd::kCondFill + 2); x.cond[6][2] = 11; x.cond[6][8] = uint8_t(dd::kCondFill + 6); x.cond[6][14] = uint8_t(dd::kCondRatio + 1);
        x.micro[6][2] = 6; x.micro[6][6] = -4; x.micro[6][10] = 8; x.micro[6][14] = -9;
        x.retrig[6][6] = dd::makeRetrig(1, 1); x.retrig[6][10] = dd::makeRetrig(3, 2); x.retrig[6][14] = dd::makeRetrig(5, 1); x.retrigFade[6][14] = -40;
        x.soundLock[6][4] = 1; x.soundLock[6][12] = 2;
        x.trigs[2] = 0xFFFF;
        const int lane[16] = {30, 44, 58, 70, 82, 92, 100, 106, 110, 104, 94, 80, 64, 50, 38, 28};
        for (int i = 0; i < 16; ++i) x.setLock(2, 0, i, lane[i]);
        x.accentPerTrack[0] = 0; x.accent = 0x1111; x.slide = 0x0080;
    });
    for (int i = 0; i < 6; ++i) {
        static const char* const names[6] = {"RIM TICK", "BIG CLAP", "LOW TOM", "SHAKER", "GLASS", "SUB"};
        static const int ids[6] = {20, 19, 18, 25, 61, 1};
        dd::PoolSound ps; ps.slot = i; ps.name = names[i]; ps.model = uint32_t(ids[i]); ps.track = 6; ps.lfo[0] = 6;
        for (int q = 0; q < 8; ++q) ps.params[q] = p.knobInfo().defaults[size_t(ids[i])][size_t(q)];
        p.setPoolSound(i, &ps);
    }
    med->showGrid(-1);
    med->selectTrack(6); med->refresh();
    for (const auto& [k, name] : {std::pair<int, const char*>{'C', "win-c"}, {'T', "win-t"}, {'R', "win-r"}, {'P', "win-p"}}) { key(k); shot(name); key(k); }
    med->selectTrack(0); med->refresh(); key('A'); shot("win-a"); key('A');
    med->selectTrack(2); med->refresh(); key('L'); shot("win-l"); key('L');
    med->selectTrack(5); med->refresh(); key('E'); hands.click(hands.trackKey(4)); shot("win-e"); key('E'); hands.click(hands.trackKey(0)); med->devUndo(); med->devUndo();
    med->devOutTab(1); shot("tab-ptn"); med->devOutTab(2); shot("tab-xtr"); med->devOutTab(0);
    med->devBarPart(MdSeqBar::Grid);
    med->devToggleSeqView();
    auto& view = med->devSeqView();
    auto tab = [&](int t) { hands.click(med->getLocalPoint(&view, view.devTabPoint(t))); };
    tab(7); shot("seq-cond"); tab(4); shot("seq-lock"); tab(0);
    med->devToggleSeqView();
    p.setSceneValue(0, MdProcessor::sceneSlotOf(0, 1), 20); p.setSceneValue(1, MdProcessor::sceneSlotOf(0, 1), 110); p.setSceneValue(1, MdProcessor::sceneSlotOf(1, 13), 40); p.setSceneValue(4, MdProcessor::sceneSlotOf(6, 1), 90);
    set(sceneAId(), 1.0f); set(sceneBId(), 2.0f); set(xfadeId(), 48.0f);
    med->devToggleScenes(); shot("scenes"); med->devToggleScenes();
    for (int i = 0; i < 7; ++i) { static const int from[7] = {0, 1, 3, 7, 8, 12, 15}; p.resampleTrack(from[i], i); }   // a few slots filled with our own sounds
    med->devOpenSamples(); shot("samples"); for (auto* c : med->getChildren()) if (auto* m = dynamic_cast<MdSamplePanel*>(c)) m->setVisible(false);
    med->devOpenPool(); shot("pool"); for (auto* c : med->getChildren()) if (auto* m = dynamic_cast<MdPoolPanel*>(c)) m->setVisible(false);
    if (std::getenv("MNM_LIBRARY_DIR")) {   // the library, with a few kits of our own in it (a scratch library)
        juce::SharedResourcePointer<MdLibrary> lib;
        juce::String id; juce::StringArray changes;
        lib->model().saveMdPatterns({}, p.bankDump(), "FIRST BEATS", "ModuleDrum", &id, &changes);
        for (const char* n : {"FIRST KIT", "BASEMENT", "TIN ROOF", "NIGHT BUS", "PAPER HATS", "LONG WAY DOWN"}) { auto k2 = p.captureMdKit(); k2.params[0][0] = uint8_t(k2.params[0][0] + int(std::strlen(n))); juce::String kk; lib->saveKit(n, k2, {}, &kk); }
        for (const char* n : {"WARM KICK", "SHORT KICK", "KICK IN THE HALL"}) { auto snd = p.captureSound(0); snd.params[1] = uint8_t(40 + int(std::strlen(n)) * 4); juce::String kk; lib->saveSound(n, snd, {}, &kk); }
        med->refresh();
        med->showLibrary(1); shot("library");
    }
    return 0;
}

} // namespace mnm::plugin::md::test
