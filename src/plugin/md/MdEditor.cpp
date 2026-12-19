// ModuleDrum's editor: building the panels, the knob pages, the timer, the layout
#include "MdEditorInternal.h"
#include "MdPitchTable.h"
#include <map>
#include <cmath>
#include "ShnolkLogo.h"
#include "SharedSettings.h"

namespace mnm::plugin::md {

// ---------------------------------------------------------------------------------------------- editor

MdEditor::MdEditor(MdProcessor& p)
    : AudioProcessorEditor(p), m_proc((skin::apply(skin::load()), p)),   // the skin first: m_lnf reads it when it is built
      m_footerVersion(spec::kFontSmall4x5, kPluginVersion, 2),
      m_footerBy(spec::kFontSmall4x5, "BY SHNOLK - MD BY KX", 2, false, juce::Justification::centredRight),
      m_status(spec::kFontBold8, "NO MACHINEDRUM OS FILE", kScale),
      m_bpmLabel(spec::kFontBold8, "BPM", kScale, false, juce::Justification::centredRight),
      m_syn(p.apvts, "SYNTHESIS"), m_fx(p.apvts, "EFFECTS"), m_routing(p.apvts, "ROUTING"),
      m_lfo(p.apvts, "LFO"), m_master(p.apvts, "MASTER FX"), m_out(p.apvts, "OUTPUT"),
      m_missingOs([this] { chooseOsFile(); }, [] {
          OsRequirement os;
          os.device = "Machinedrum"; os.osFile = "Elektron_SPS1-1UW_OS1.63.syx"; os.zipFile = "Elektron_SPS1-1UW_OS1.63.zip";
          os.url = "https://www.elektron.se/support-downloads/machinedrum"; os.linkText = "elektron.se  -  Machinedrum support and downloads";
          os.directDownload = false;
          return os;
      }())
{
    setLookAndFeel(&m_lnf);
    m_artPath = loadSharedOsPath();   // the LCD fonts and dials come from the Monomachine OS file, when there is one
    one::loadLcdArt(m_artPath);

    addAndMakeVisible(m_machineBlock);
    m_machineBlock.onOpen = [this] {
        if (m_picker.isOpen()) { m_picker.close(); return; }
        if (m_drop.isVisible()) m_drop.close();
        if (m_panel.isOpen()) m_panel.close(false);
        m_picker.open(m_machineIndex);
        m_machineBlock.setOpen(true);
    };
    addMouseListener(this, true);   // a press anywhere else closes the picker and the list
    m_picker.onPick = [this](int idx) { setMachine(idx); };
    m_picker.onClosed = [this] { m_machineBlock.setOpen(false); };
    m_picker.sampleName = [this](int idx) { const int id = kMachines[idx].id; return isRomMachine(id) ? m_proc.sampleName(romSlotOf(id)) : juce::String(); };
    addChildComponent(m_picker);

    m_menuButton.onClick = [this] { showMenu(); };
    m_osButton.onClick = [this] { chooseOsFile(); };
    for (juce::Component* c : {static_cast<juce::Component*>(&m_menuButton), static_cast<juce::Component*>(&m_footerVersion),
                               static_cast<juce::Component*>(&m_footerBy), static_cast<juce::Component*>(&m_level),
                               static_cast<juce::Component*>(&m_strip)})
        addAndMakeVisible(c);
    wireStrip();
    wireLibrary();
    addChildComponent(m_status);
    addAndMakeVisible(m_bpmLabel);
    addAndMakeVisible(m_bpm);
    m_bpmAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(m_proc.apvts, bpmId(), m_bpm);
    addAndMakeVisible(m_bpmSync);
    m_bpmSyncAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(m_proc.apvts, bpmSyncId(), m_bpmSync);
    m_bpmSync.onStateChange = [this] { m_bpm.setSynced(m_bpmSync.getToggleState()); };
    m_bpm.setSynced(m_bpmSync.getToggleState());
    addChildComponent(m_osButton);

    for (auto* pg : {&m_syn, &m_fx, &m_routing, &m_lfo, &m_master, &m_out}) addAndMakeVisible(pg);
    m_master.setTabs({kMasterTabs[0], kMasterTabs[1], kMasterTabs[2], kMasterTabs[3]}, 0, [this](int tab) { bindMasterFx(tab); });
    for (int s = 0; s < 128; ++s) { m_ptnNames[size_t(s)] = kPatternNames[s]; m_ptnNamePtrs[size_t(s)] = m_ptnNames[size_t(s)].c_str(); }
    m_out.setTabs({"OUT", "PTN", "XTR"}, 0, [this](int tab) { bindOutPage(tab); });
    bindOutPage(0);
    wireKeys();
    wireAltTurn();
    setWantsKeyboardFocus(true);
    addAndMakeVisible(m_seqBar);
    wireSeqBar();
    addChildComponent(m_songEd);
    setTooltipsOn(loadSharedSetting("tooltips", "1") != "0");
    {   // tooltips for the knobs, the header
        int pi = 0;
        for (auto* pg : {&m_syn, &m_fx, &m_routing, &m_lfo, &m_master, &m_out}) {
            const int page = pi++;
            pg->tipFor = [this, page, pg](int, const juce::String& label) { return knobTip(label, page == 5 && pg->currentTab() == 1 ? 6 : page, familyOf(juce::jlimit(0, kNumMachines - 1, m_machineIndex))); };
        }
        m_bpm.setTooltip("The tempo (drag or wheel). With SYNC on it follows Ableton");
        m_bpmSync.setTooltip("SYNC: the tempo follows Ableton's; off: the BPM here");
        m_menuButton.setTooltip("Kits, songs, MIDI settings, the mixer, undo, kit tools, tooltips on / off, the OS file");
        m_level.setTooltip("The selected track's LEVEL, with its meter");
        m_machineBlock.setTooltip("The selected track's machine: click to choose another");
        bindOutPage(m_outTab);      // (bound before the tips were set)
        bindMasterFx(m_masterTab);
    }
    m_mixer.setTooltip("Mixer: level, pan, mute (M) and solo (S) of every track. Alt: the mute groups (Alt+click M: next)");
    m_songEd.setTooltip("Song editor. Click the song's number for the list, its name to type one, a block of the map for its row. UP / DOWN: a row. ENTER: start there (or play it next). CTRL+DOWN / UP: insert / delete a row. CTRL+C / V: copy / paste a row");
    m_midiPanel.setTooltip("MIDI settings");
    addChildComponent(m_mixer);
    m_mixer.setWantsKeyboardFocus(true);
    addChildComponent(m_seqView);
    m_seqView.setWantsKeyboardFocus(true);
    wireSeqView();
    wireMixer();
    addChildComponent(m_samplePanel);
    addChildComponent(m_poolPanel);
    for (auto* pg : {&m_syn, &m_fx, &m_routing, &m_lfo, &m_master}) {   // PAGE ACTIONS: a right-click on the title (Ctrl+Alt+Z: back)
        pg->pageActions = true;
        pg->onPageAction = [this](int) { m_kitUndo = {true, m_proc.captureMdKit(), m_proc.loadedKitKey(), m_proc.kitName()}; };
    }
    // LFO SPD: Shift + the wheel divides the speed (1/2 .. 1/128), shown in its label (the CTR pages' SPD too)
    auto lfoDiv = [this] { return juce::jlimit(0, 7, int(std::lround(m_proc.apvts.getRawParameterValue(lfoDivId(m_track))->load()))); };
    m_lfo.labelFor = [lfoDiv](int k) -> const char* { const int d = lfoDiv(); return k == 5 && d > 0 ? kLfoDivLabels[d] : nullptr; };
    m_lfo.onShiftWheel = [this, lfoDiv](int k, int steps) {
        if (k != 5) return false;
        if (auto* a = m_proc.apvts.getParameter(lfoDivId(m_track))) a->setValueNotifyingHost(a->convertTo0to1(float(juce::jlimit(0, 7, lfoDiv() - steps))));
        return true;
    };
    wireSamplePanel(); wirePoolPanel();
    addChildComponent(m_midiPanel);
    wireMidiPanel();
    wireSongEditor();
    bindMasterFx(0);

    m_sample.onClick = [this] { sampleMenu(); };
    addChildComponent(m_sample);

    addAndMakeVisible(m_keys);
    addChildComponent(m_panel);
    m_engineStatus.setFont(juce::Font(juce::FontOptions(12.0f)));
    addChildComponent(m_engineStatus);
    addChildComponent(m_about);
    m_skinDialog.onChanged = [this] { skinChanged(); };
    addChildComponent(m_skinDialog);
    addChildComponent(m_missingOs);
    addChildComponent(m_drop);
    addChildComponent(m_saveDialog);

    selectTrack(0);
    const int levW = 19 * kScale, gap = 12;
    setSize(20 + levW + 8 + 3 * KnobPage::kWidth + 2 * gap,
            16 + 16 + 48 + 6 + 36 + 2 * KnobPage::kHeight + gap + gap + MdTrackKeys::kLcdH * kScale);
    timerCallback();
    startTimerHz(20);
}

MdEditor::~MdEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void MdEditor::selectTrack(int t)
{
    if (t != m_track) {
        if (m_picker.isOpen()) m_picker.close(false);
        if (m_drop.isVisible()) m_drop.close();
    }
    if (t != m_track) { m_heldStep = -1; m_heldSet = 0; }
    m_track = t;
    if (m_markMode == 7) genBegin();   // GENERATE: a new run on this track
    m_keys.setSelected(t);
    bindTrackPages();
    refreshGrid();
}

int MdEditor::editSlot() const
{
    return juce::jlimit(0, 127, int(std::lround(m_proc.apvts.getRawParameterValue(patternId())->load())));
}

void MdEditor::bindTrackPage(one::KnobPage& page, const spec::Param* params, std::function<juce::String(int)> id, std::function<int(int)> mdParam)
{
    if (m_heldScene >= 0) {   // a held scene: the knobs show and set its locks (a knob it doesn't lock shows the track's value)
        const int t = m_track, sc = m_heldScene;
        auto paramValue = [this, id](int k) {
            if (auto* a = m_proc.apvts.getParameter(id(k))) return int(std::lround(a->convertFrom0to1(a->getValue())));
            return 0;
        };
        page.bindCustom(params,
            [this, t, sc, mdParam, paramValue](int k) {
                const int p = mdParam(k);
                const int v = p >= 0 ? m_proc.sceneValue(sc, MdProcessor::sceneSlotOf(t, p)) : -1;
                return v >= 0 ? v : paramValue(k);
            },
            [this, t, sc, mdParam, id](int k, int v) {
                const int p = mdParam(k);
                if (p < 0) { if (auto* a = m_proc.apvts.getParameter(id(k))) a->setValueNotifyingHost(a->convertTo0to1(float(v))); return; }
                const int slot = MdProcessor::sceneSlotOf(t, p);
                doEditScene(sc, "scene lock", [this, sc, slot, v] { m_proc.setSceneValue(sc, slot, v); }, slot);
                refreshGrid();
            },
            [this, t, sc, mdParam](int k) {
                const int p = mdParam(k);
                if (p >= 0) { const int slot = MdProcessor::sceneSlotOf(t, p); doEditScene(sc, "scene lock off", [this, sc, slot] { m_proc.setSceneValue(sc, slot, -1); }); }
                refreshGrid();
            },
            [this, t, sc, mdParam](int k) { const int p = mdParam(k); return p >= 0 && m_proc.sceneValue(sc, MdProcessor::sceneSlotOf(t, p)) >= 0; });
        return;
    }
    if (m_heldStep < 0) { page.bind(params, id); return; }
    const int t = m_track, step = m_heldStep, slot = editSlot();   // (the first held step: the others take its edits)
    auto paramValue = [this, id](int k) {
        if (auto* a = m_proc.apvts.getParameter(id(k))) return int(std::lround(a->convertFrom0to1(a->getValue())));
        return 0;
    };
    page.bindCustom(params,
        [this, t, step, slot, mdParam, paramValue](int k) {
            const int p = mdParam(k);
            if (p >= 0)
                if (const auto pat = m_proc.bankPattern(slot)) {
                    const int row = pat->lockRow(t, p);
                    if (row >= 0 && pat->locks[row][step] <= 127) return int(pat->locks[row][step]);
                }
            return paramValue(k);
        },
        [this, t, step, slot, id, mdParam](int k, int v) {
            const int p = mdParam(k);
            if (p < 0) {   // not lockable: the parameter itself
                if (auto* a = m_proc.apvts.getParameter(id(k))) a->setValueNotifyingHost(a->convertTo0to1(float(v)));
                return;
            }
            bool full = false;
            doEdit(slot, "lock", [&](mnm::mddump::Pattern& pat) {
                for (int s = 0; s < 64; ++s)
                    if ((m_heldSet >> s) & 1) {
                        if (!((pat.trigs[t] >> s) & 1)) (m_proc.extrasOn() ? pat.lockTrigs[t] : pat.trigs[t]) |= 1ull << s;
                        if (!pat.setLock(t, p, s, v)) full = true;
                    }
            }, 1000 + 24 * step + p);
            if (full) flash("LOCKFULL");   // all 64 lock rows are in use
            refreshGrid();
        },
        [this, t, step, slot, mdParam](int k) {   // a double-click: that parameter's lock goes (the knob shows the track's value)
            const int p = mdParam(k);
            if (p >= 0) doEdit(slot, "clear lock", [&](mnm::mddump::Pattern& pat) {
                for (int s = 0; s < 64; ++s) if ((m_heldSet >> s) & 1) { pat.clearLock(t, p, s); dropEmptyLockTrig(pat, t, s); }
            });
            refreshGrid();
        },
        [this, t, step, slot, mdParam](int k) {   // locked on this step: the value box inverted
            const int p = mdParam(k);
            if (p < 0) return false;
            const auto pat = m_proc.bankPattern(slot);
            if (!pat) return false;
            const int row = pat->lockRow(t, p);
            return row >= 0 && pat->locks[row][step] <= 127;
        });
}

void MdEditor::bindOutPage(int tab)
{
    m_outTab = tab;
    for (int k = 0; k < 8; ++k) m_out.setValuesSource(k, nullptr);
    if (tab == 0) {
        m_out.bind(kOutParams, [](int k) { return k == 0 ? masterId() : k == 1 ? velModeId() : k == 2 ? accentId() : k == 3 ? extendedId() : k == 4 ? seqId() : k == 5 ? patternId() : k == 6 ? seqModeId() : k == 7 ? songId() : juce::String(); });
        m_out.setValuesSource(5, [this] { return m_ptnNamePtrs.data(); });
        return;
    }
    static const auto names = [] {
        struct N { std::array<std::string, 64> len, kit; std::array<std::string, 31> swing; std::array<const char*, 64> lenP{}, kitP{}; std::array<const char*, 31> swingP{}; } n;
        for (int i = 0; i < 64; ++i) { n.len[size_t(i)] = std::to_string(i + 1); n.kit[size_t(i)] = (i < 9 ? "0" : "") + std::to_string(i + 1); n.lenP[size_t(i)] = n.len[size_t(i)].c_str(); n.kitP[size_t(i)] = n.kit[size_t(i)].c_str(); }
        for (int i = 0; i < 31; ++i) { n.swing[size_t(i)] = std::to_string(50 + i) + "%"; n.swingP[size_t(i)] = n.swing[size_t(i)].c_str(); }
        return n;
    }();
    if (tab == 2) { bindXtraPage(); return; }
    static const char* const kSpd[8] = {"1X", "2X", "3/4X", "3/2X", "1/2X", "1/4X", "1/8X", "3X"};   // 4-7: the plugin's extras
    static const char* const kPages[4] = {"1", "2", "3", "4"};
    static const char* const kChange[4] = {"SEQ", "START", "JUMP", "TEMP"};   // PATTERN CHANGE (GRID: its button, or G)
    const spec::Param params[8] = {readout("LEN", names.lenP.data(), 64, 15), readout("SPD", kSpd, 8), readout("SWNG", names.swingP.data(), 31), numeric("ACC", 64),
                                   readout("KIT", names.kitP.data(), 64), readout("CHNG", kChange, 4), readout("PAGE", kPages, 4), toggle("XTRA", kSeqNames)};
    m_out.bindCustom(params,
        [this](int k) {
            const auto p = m_proc.bankPattern(editSlot());
            switch (k) {
                case 0: return p ? juce::jlimit(0, 63, int(p->length) - 1) : 15;
                case 1: return p ? int(p->doubleTempo & 7) : 0;
                case 2: return p ? juce::jlimit(0, 30, p->swingPercent() - 50) : 0;
                case 3: return p ? int(p->accentAmount) : 64;
                case 4: return p ? juce::jlimit(0, 63, int(p->kit)) : 0;
                case 5: return juce::jlimit(0, 3, int(std::lround(m_proc.apvts.getRawParameterValue(ptnChangeId())->load())));
                case 6: return m_gridPage;
                default: return m_proc.extrasOn() ? 1 : 0;
            }
        },
        [this](int k, int v) {
            if (k == 5) {   // PATTERN CHANGE
                if (auto* a = m_proc.apvts.getParameter(ptnChangeId())) { a->beginChangeGesture(); a->setValueNotifyingHost(a->convertTo0to1(float(v))); a->endChangeGesture(); }
                static const char* const say[4] = {"SEQUENTIAL", "DIRECT START", "DIRECT JUMP", "TEMP JUMP"};
                flash(say[juce::jlimit(0, 3, v)]);
                return;
            }
            if (k == 6) { m_gridPage = v; refreshGrid(); return; }
            if (k == 7) {   // EXTRAS on / off (off: back to the trigs)
                if (auto* a = m_proc.apvts.getParameter(extrasId())) { a->beginChangeGesture(); a->setValueNotifyingHost(v ? 1.0f : 0.0f); a->endChangeGesture(); }
                if (!v && ((m_markMode >= 4 && m_markMode <= 6) || m_markMode == 9)) m_markMode = 0;
                flash(v ? "EXTRAS: C T R" : "EXTRAS OFF");
                return;
            }
            static const char* const what[5] = {"length", "speed", "swing", "accent", "kit"};
            doEdit(editSlot(), what[juce::jlimit(0, 4, k)], [&](mnm::mddump::Pattern& p) {
                switch (k) {
                    case 0: p.length = uint8_t(v + 1); p.scale = uint8_t(v / 16); break;   // SCALE: the pages the length needs
                    case 1: p.doubleTempo = uint8_t(v & 7); break;
                    case 2: p.swingAmount = uint32_t(v * 16384 / 50); break;
                    case 3: p.accentAmount = uint8_t(v); break;
                    case 4: p.kit = uint8_t(v); break;
                    default: break;
                }
            });
            refreshGrid();
        });
}

// The OUT panel's XTR tab (the extras that belong to the pattern and the selected track): WRAP AFTER, CHAIN AFTER, and
// the track's own condition (TCND) for its trigs without one
void MdEditor::bindXtraPage()
{
    namespace dd = mnm::mddump;
    static const auto lists = [] {
        struct L { std::vector<int> wrap, chain; std::vector<std::string> wrapN, chainN, condN; std::vector<const char*> wrapP, chainP, condP; } l;
        l.wrap = {0, dd::kWrapLongest, dd::kWrapShortest};
        for (int n = 2; n <= 64; ++n) l.wrap.push_back(n + 1);
        for (int n : {80, 96, 112, 128, 192, 256, 384, 512, 768, 1024}) l.wrap.push_back(n + 1);
        l.chain = {0, dd::kWrapLongest, dd::kWrapShortest};
        for (int n = 2; n <= 64; ++n) l.chain.push_back(n + 1);
        for (int n : {96, 128, 192, 256}) l.chain.push_back(n + 1);
        for (int v : l.wrap) l.wrapN.push_back(dd::wrapName(v));
        for (int v : l.chain) l.chainN.push_back(dd::chainName(v));
        l.condN.push_back("--");
        for (int c = 1; c < dd::kCondAlways; ++c) l.condN.push_back(dd::conditionName(c));
        for (auto& s : l.wrapN) l.wrapP.push_back(s.c_str());
        for (auto& s : l.chainN) l.chainP.push_back(s.c_str());
        for (auto& s : l.condN) l.condP.push_back(s.c_str());
        return l;
    }();
    const spec::Param params[8] = {readout("WRAP", lists.wrapP.data(), int(lists.wrapP.size())), readout("CHAIN", lists.chainP.data(), int(lists.chainP.size())),
                                   readout("TCND", lists.condP.data(), int(lists.condP.size())), blank(), blank(), blank(), blank(), blank()};
    auto indexOf = [](const std::vector<int>& v, int x) { for (size_t i = 0; i < v.size(); ++i) if (v[i] == x) return int(i); return 0; };
    m_out.bindCustom(params,
        [this, indexOf](int k) {
            const auto p = m_proc.bankPattern(editSlot());
            if (!p) return 0;
            if (k == 0) return indexOf(lists.wrap, p->wrapAfter);
            if (k == 1) return indexOf(lists.chain, p->chainAfter);
            if (k == 2) return int(p->trackCond[m_track]);
            return 0;
        },
        [this](int k, int v) {
            if (k > 2) return;
            if (!m_proc.extrasOn()) flash("XTRA IS OFF");   // (kept; plays once XTRA is on)
            static const char* const what[3] = {"wrap after", "chain after", "track condition"};
            const int t = m_track;
            doEdit(editSlot(), what[k], [&](dd::Pattern& p) {
                if (k == 0) p.wrapAfter = uint16_t(lists.wrap[size_t(juce::jlimit(0, int(lists.wrap.size()) - 1, v))]);
                else if (k == 1) p.chainAfter = uint16_t(lists.chain[size_t(juce::jlimit(0, int(lists.chain.size()) - 1, v))]);
                else p.trackCond[t] = uint8_t(juce::jlimit(0, dd::kCondAlways - 1, v));
            }, 48000 + k);
            refreshGrid();
        });
}

void MdEditor::swapTrack(int dir)
{
    const int a = m_track, b = (m_track + dir + kTracks) % kTracks;
    const int slot = editSlot();
    const auto cur = m_proc.bankPattern(slot);
    const int kit = cur ? int(cur->kit) : -1;
    int patterns = 0;
    for (int s = 0; s < 128; ++s) {   // every pattern on this kit (and the one shown)
        const auto p = m_proc.bankPattern(s);
        if (!p || (s != slot && int(p->kit) != kit)) continue;
        m_proc.editPattern(s, [a, b](mnm::mddump::Pattern& x) { x.swapTracks(a, b); });
        ++patterns;
    }
    for (int s = 0; s < 32; ++s) {   // the songs' row mutes
        if (!m_proc.bankSong(s)) continue;
        m_proc.editSong(s, [a, b](mnm::mddump::Song& song) {
            for (auto& r : song.rows) {
                if (r.bytes[0] >= 128) continue;
                uint16_t m = uint16_t((r.bytes[4] << 8) | r.bytes[5]);
                const bool ba = (m >> a) & 1, bb = (m >> b) & 1;
                m = uint16_t((m & ~((1u << a) | (1u << b))) | (ba ? 1u << b : 0u) | (bb ? 1u << a : 0u));
                r.bytes[4] = uint8_t(m >> 8); r.bytes[5] = uint8_t(m & 0xFF);
            }
        });
    }
    m_proc.swapTrackSounds(a, b);
    m_undo.clear(); m_redo.clear();   // (the pattern steps before the swap would undo it halfway: the swap again is its undo)
    m_track = b;
    bindTrackPages();
    refreshGrid();
    flash("T" + juce::String(a + 1) + " <> T" + juce::String(b + 1) + (patterns > 1 ? " (" + juce::String(patterns) + " PTNS)" : juce::String()));
}

// TONAL's names of a pitch knob (MdPitchTable.h: the Hz each value plays): the nearest quarter tone, as Ableton names
// notes (60 = C3), "+" a quarter tone up. Null: the knob was not measured as pitched.
const char* const* MdEditor::pitchNames(int machine, int knob)
{
    if (machine == 4 || machine == 5) machine = 1;   // GND-SW / PU: GND-SN's voice, its PTCH
    static const auto tables = [] {
        std::map<std::pair<int, int>, std::pair<std::array<std::string, 128>, std::array<const char*, 128>>> t;
        static const char* const notes[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        for (const auto& pt : kPitchTables) {
            auto& e = t[{pt.machine, pt.knob}];
            for (int v = 0; v < 128; ++v) {
                const double midi = 69.0 + 12.0 * std::log2(double(pt.hz[v]) / 440.0);
                const int q = int(std::lround(midi * 2.0));   // quarter tones
                const int n = juce::jlimit(0, 127, q / 2);
                e.first[size_t(v)] = std::string(notes[n % 12]) + std::to_string(n / 12 - 2) + (q % 2 ? "+" : "");
            }
            for (int v = 0; v < 128; ++v) e.second[size_t(v)] = e.first[size_t(v)].c_str();
        }
        return t;
    }();
    const auto it = tables.find({machine, knob});
    return it != tables.end() ? it->second.second.data() : nullptr;
}

bool MdEditor::trackTonal(int t) const { return m_proc.apvts.getRawParameterValue(tonalId(t))->load() >= 0.5f; }

void MdEditor::toggleTonal()
{
    const bool on = !trackTonal(m_track);
    if (auto* a = m_proc.apvts.getParameter(tonalId(m_track))) a->setValueNotifyingHost(on ? 1.0f : 0.0f);
    bool any = false;
    for (int k = 0; k < 8; ++k) any = any || pitchNames(m_proc.machineIdOf(m_track), k) != nullptr;
    m_shownMachineId = -2;
    rebuildSynPage();
    flash(on ? (any ? "TONAL ON" : "TONAL: NO PITCH KNOB") : juce::String("TONAL OFF"));
}

void MdEditor::clonePattern()
{
    const int src = editSlot(), dst = (src + 1) % 128;
    const auto p = m_proc.bankPattern(src);
    if (!p) { flash("EMPTY PATTERN"); return; }
    // the kit slot: an empty one, else one no pattern uses
    int kit = -1;
    for (int k = 0; k < 64 && kit < 0; ++k) if (!m_proc.bankHasKit(k)) kit = k;
    if (kit < 0) {
        std::array<bool, 64> used{};
        for (int s = 0; s < 128; ++s) if (const auto q = m_proc.bankPattern(s)) used[size_t(q->kit & 63)] = true;
        for (int k = 0; k < 64 && kit < 0; ++k) if (!used[size_t(k)]) kit = k;
    }
    if (kit >= 0) {
        auto k = m_proc.captureMdKit();
        juce::String name(k.name);   // KIT026 -> KIT027, TEST -> TEST2
        int end = name.length();
        while (end > 0 && juce::CharacterFunctions::isDigit(name[end - 1])) --end;
        name = end < name.length() ? name.substring(0, end) + juce::String(name.substring(end).getIntValue() + 1) : name + "2";
        if (name.length() > 16) name = name.substring(0, 15) + "2";
        std::memset(k.nameRaw, 0, sizeof(k.nameRaw));
        std::memcpy(k.nameRaw, name.toRawUTF8(), size_t(juce::jmin(16, name.length())));
        k.name = name.toStdString();
        m_proc.setBankKit(kit, k);
    }
    auto copy = *p;
    copy.position = dst;
    if (kit >= 0) copy.kit = uint8_t(kit);
    m_undo.push_back({dst, m_proc.bankPattern(dst), std::make_shared<const mnm::mddump::Pattern>(copy), "clone pattern"});
    m_redo.clear(); m_lastCoalesce = -1;
    m_proc.setBankPattern(dst, std::make_shared<const mnm::mddump::Pattern>(copy));
    if (auto* a = m_proc.apvts.getParameter(patternId())) a->setValueNotifyingHost(a->convertTo0to1(float(dst)));   // queued (or at once, stopped)
    flash("CLONED > " + juce::String(mnm::mddump::patternSlotName(dst)) + (kit >= 0 ? " KIT " + juce::String(kit + 1).paddedLeft('0', 2) : juce::String()));
    refreshGrid();
}

void MdEditor::insertPattern(int dir)
{
    const int cur = editSlot();
    int gap = -1;
    for (int s = cur + dir; s >= 0 && s < 128; s += dir) if (!m_proc.bankHasPattern(s)) { gap = s; break; }
    if (gap < 0) { flash("NO EMPTY SLOT"); return; }
    // the patterns between the gap and the shown one move one toward the gap (the shown one stays)
    auto moved = [&](int s) { return dir > 0 ? (s > cur && s < gap) : (s < cur && s > gap); };
    for (int s = gap - dir; moved(s); s -= dir) {
        auto p = m_proc.bankPattern(s);
        if (p) { auto q = *p; q.position = s + dir; m_proc.setBankPattern(s + dir, std::make_shared<const mnm::mddump::Pattern>(q)); }
        else m_proc.setBankPattern(s + dir, nullptr);
    }
    m_proc.setBankPattern(cur + dir, nullptr);
    for (int i = 0; i < 32; ++i) {   // the songs' rows go with their patterns
        if (!m_proc.bankSong(i)) continue;
        m_proc.editSong(i, [&](mnm::mddump::Song& song) {
            for (auto& r : song.rows) if (r.bytes[0] < 128 && (moved(r.bytes[0]) || r.bytes[0] == cur + dir)) r.bytes[0] = uint8_t(r.bytes[0] + dir);
        });
    }
    m_undo.clear(); m_redo.clear();
    flash("INSERTED " + juce::String(mnm::mddump::patternSlotName(cur + dir)));
    refreshGrid();
}

void MdEditor::stretchTrack(bool twice)
{
    const int t = m_track, slot = editSlot();
    const auto p = m_proc.bankPattern(slot);
    if (!p || !(p->trigs[t] | p->lockTrigs[t])) { flash("NO TRIGS"); return; }
    doEdit(slot, twice ? "double spacing" : "halve spacing", [&](mnm::mddump::Pattern& x) {
        const auto old = x;
        const int len = juce::jlimit(1, 64, x.trackLen[t] > 0 ? int(x.trackLen[t]) : int(x.length));
        x.clearSteps(0, 64, t);
        x.lockTrigs[t] = 0;
        std::array<bool, 64> taken{};
        for (int s = 0; s < 64; ++s) {
            if (!(((old.trigs[t] | old.lockTrigs[t]) >> s) & 1)) continue;
            const int pos = s * 24 + int(old.micro[t][s]);   // in 24ths of a step
            const int np = twice ? pos * 2 : (pos >= 0 ? pos / 2 : -((-pos + 1) / 2));
            const int ns = int(std::floor(double(np) / 24.0 + 0.5));
            if (ns < 0 || ns >= len || taken[size_t(ns)]) continue;   // past the end, or a trig there already
            taken[size_t(ns)] = true;
            x.copySteps(old, s, ns, 1, t, t);
            if ((old.lockTrigs[t] >> s) & 1) x.lockTrigs[t] |= 1ull << ns;
            x.micro[t][ns] = int8_t(juce::jlimit(-23, 23, np - ns * 24));
        }
    });
    flash(twice ? "DOUBLED" : "HALVED");
    refreshGrid();
}

void MdEditor::setTooltipsOn(bool on)
{
    if (on && !m_tips) m_tips = std::make_unique<juce::TooltipWindow>(this, 700);
    if (!on) m_tips.reset();
}

void MdEditor::toggleGrid()
{
    m_gridOn = !m_gridOn;
    if (!m_gridOn) holdStep(-1);
    if (m_outTab == 1) m_out.pull();
    refreshGrid();
}

void MdEditor::toggleSeqView()
{
    if (m_seqView.isVisible()) { m_seqView.close(); return; }
    m_mixer.setVisible(false); m_midiPanel.setVisible(false); m_songEd.setVisible(false); m_samplePanel.setVisible(false); m_poolPanel.setVisible(false);
    holdStep(-1);   // (its edits are GRID's: on the touched track, with no step held)
    m_seqView.setBounds(m_syn.getX(), m_syn.getY(), m_routing.getRight() - m_syn.getX(), m_out.getBottom() - m_syn.getY());
    m_seqView.open();
    refreshGrid();
}

void MdEditor::toggleMixer()
{
    if (m_mixer.isVisible()) { m_mixer.close(); return; }
    m_seqView.setVisible(false);
    m_midiPanel.setVisible(false);
    m_songEd.setVisible(false);
    m_mixer.setBounds(m_syn.getX(), m_syn.getY(), m_routing.getRight() - m_syn.getX(), m_out.getBottom() - m_syn.getY());
    m_mixer.setVisible(true);
    m_mixer.toFront(true);
    m_mixer.grabKeyboardFocus();
}

void MdEditor::openPoolPanel()
{
    m_seqView.setVisible(false);
    m_mixer.setVisible(false); m_midiPanel.setVisible(false); m_songEd.setVisible(false); m_samplePanel.setVisible(false);
    m_poolPanel.setBounds(m_syn.getX(), m_syn.getY(), m_routing.getRight() - m_syn.getX(), m_out.getBottom() - m_syn.getY());
    m_poolPanel.open();
}

void MdEditor::openSamplePanel()
{
    m_seqView.setVisible(false);
    m_mixer.setVisible(false); m_midiPanel.setVisible(false); m_songEd.setVisible(false);
    m_samplePanel.setBounds(m_syn.getX(), m_syn.getY(), m_routing.getRight() - m_syn.getX(), m_out.getBottom() - m_syn.getY());
    m_samplePanel.open();
}

void MdEditor::openMidiPanel()
{
    m_seqView.setVisible(false);
    m_mixer.setVisible(false);
    m_midiPanel.setBounds(m_syn.getX(), m_syn.getY(), m_routing.getRight() - m_syn.getX(), m_out.getBottom() - m_syn.getY());
    m_midiPanel.setVisible(true);
    m_midiPanel.toFront(true);
    m_midiPanel.grabKeyboardFocus();
    m_midiPanel.repaint();
}

void MdEditor::seqOn()
{
    if (auto* a = m_proc.apvts.getParameter(seqId()); a && a->getValue() < 0.5f) {   // sequencing: SEQ on (the host's play then runs it)
        a->beginChangeGesture(); a->setValueNotifyingHost(1.0f); a->endChangeGesture();
    }
}

void MdEditor::openSongEditor()
{
    m_seqView.setVisible(false);
    m_mixer.setVisible(false);
    m_songEd.setBounds(m_syn.getX(), m_syn.getY(), m_routing.getRight() - m_syn.getX(), m_out.getBottom() - m_syn.getY());
    m_songEd.open(juce::jlimit(0, 31, int(std::lround(m_proc.apvts.getRawParameterValue(songId())->load()))));
    m_songEd.grabKeyboardFocus();
}

void MdEditor::refreshGrid()
{
    {   // GRID follows the playing page of the pattern it shows (unless a page was picked while playing)
        const bool playingHere = m_proc.seqPlaying() && m_proc.seqPattern() == editSlot();
        if (!m_proc.seqPlaying()) m_pagePinned = false;
        else if (playingHere && !m_pagePinned && m_heldStep < 0 && m_proc.seqStep() >= 0) m_gridPage = m_proc.seqStep() / 16;
    }
    {   // the bar
        MdSeqBar::State s;
        const int slot = editSlot();
        const auto p = m_proc.bankPattern(slot);
        s.playing = m_proc.seqPlaying() || m_proc.internalPlay();
        s.hostPlaying = m_proc.hostPlaying();
        s.grid = m_gridOn;
        s.mark = m_gridOn ? m_markMode : 0;
        s.beat = m_proc.beatPhase() < 0.5f;
        {   // the chain, as the PTN box shows it
            const auto ch = m_proc.chain();
            juce::String c;
            for (size_t i = 0; i < ch.size(); ++i) c << (i ? ">" : "") << kPatternNames[juce::jlimit(0, 127, ch[i])];
            s.chain = c;
        }
        s.mix = m_mixer.isVisible();
        s.seq = m_seqView.isVisible();
        s.track = m_track;
        s.muted = m_proc.apvts.getRawParameterValue(muteId(m_track))->load() >= 0.5f;
        s.rec = m_proc.recordArmed();
        s.recording = m_proc.recording();
        const int mi = juce::jlimit(0, kNumMachines - 1, int(std::lround(m_proc.apvts.getRawParameterValue(machineId(m_track))->load())));
        s.machine = shortOf(mi) == "---" ? familyOf(mi) : shortOf(mi);
        if (p && m_proc.extrasOn() && p->trackSpeed[m_track]) s.machine << " " << juce::String(mnm::mddump::trackSpeedName(p->trackSpeed[m_track]));
        s.pattern = slot;
        s.empty = p == nullptr;
        s.length = p ? juce::jlimit(1, 64, int(p->length)) : 16;
        s.page = juce::jlimit(0, (s.length - 1) / 16, m_gridPage);
        s.step = m_proc.seqPlaying() && m_proc.seqPattern() == slot ? m_proc.seqStep() : -1;
        s.row = m_proc.seqPlaying() ? m_proc.seqSongRow() : -1;
        s.seqOff = m_proc.apvts.getRawParameterValue(seqId())->load() < 0.5f;
        if (m_flash.isNotEmpty() && juce::Time::getMillisecondCounter() > m_flashUntil) m_flash.clear();
        s.flash = m_flash;
        if (s.flash.isEmpty() && m_proc.fill()) s.flash = "FILL";
        s.scenes = m_sceneMode;
        s.sceneA = m_proc.sceneOf(false); s.sceneB = m_proc.sceneOf(true); s.xfade = m_proc.xfade();
        m_seqBar.setState(s);
    }
    {   // SCENES on the keys
        MdTrackKeys::Scenes sc;
        sc.on = m_sceneMode;
        sc.a = m_proc.sceneOf(false); sc.b = m_proc.sceneOf(true); sc.held = m_heldScene; sc.x = m_proc.xfade();
        for (int i = 0; i < kScenes; ++i) sc.locks[size_t(i)] = m_proc.sceneLocks(i);
        m_keys.setScenes(sc);
    }
    MdTrackKeys::Grid g;
    g.on = m_gridOn;
    if (!m_gridOn) m_markMode = 0;
    g.mark = m_markMode;
    if (m_gridOn) {
        const int slot = editSlot(), t = m_track;
        const auto p = m_proc.bankPattern(slot);
        g.length = p ? juce::jlimit(1, 64, int(p->length)) : 16;
        m_gridPage = juce::jlimit(0, (g.length - 1) / 16, m_gridPage);
        g.page = m_gridPage;
        g.held = m_heldStep;
        g.heldSet = m_heldSet;
        if (p) {
            g.trigs = p->trigs[t];
            g.accent = p->accentEditAll ? p->accent : p->accentPerTrack[t];
            g.slide = p->slideEditAll ? p->slide : p->slidePerTrack[t];
            g.swing = p->swingEditAll ? p->swing : p->swingPerTrack[t];
            for (int s = 0; s < 64; ++s) { g.cond[size_t(s)] = p->cond[t][s]; g.micro[size_t(s)] = p->micro[t][s]; g.retrig[size_t(s)] = p->retrig[t][s]; g.fade[size_t(s)] = p->retrigFade[t][s]; g.sound[size_t(s)] = p->soundLock[t][s]; g.condMode[size_t(s)] = p->condMode[t][s]; }
            g.trackCond = p->trackCond[t];
            g.lockTrigs = p->lockTrigs[t];
            if (m_markMode == 7) { g.eu1 = m_gen.mode == 1 ? m_gen.n : 0; g.eu2 = m_gen.mode == 1 ? m_gen.n2 : 0; }
            g.trackLen = m_proc.extrasOn() && p->trackLen[t] > 0 && p->trackLen[t] < g.length ? int(p->trackLen[t]) : 0;
            const int laneRow = p->lockRow(t, m_laneParam);
            for (int s = 0; s < 64; ++s) g.lane[size_t(s)] = int16_t(laneRow >= 0 && p->locks[laneRow][s] <= 127 ? p->locks[laneRow][s] : -1);
            for (int q = 0; q < 24; ++q) {
                const int row = p->lockRow(t, q);
                if (row < 0) continue;
                for (int s = 0; s < 64; ++s) if (p->locks[row][s] <= 127) g.locks |= 1ull << s;
            }
        }
        if (!p) g.lane.fill(-1);
        g.laneKit = laneKitValue();
        if (m_proc.seqPattern() == slot) g.play = m_proc.seqStep();
        if (g.play >= 0 && p && m_proc.extrasOn() && (g.trackLen > 0 || p->trackSpeed[t] || p->trackDir[t]) && m_proc.seqPosition() >= 0) {   // the track's own loop / speed / direction
            const double sc = mnm::md::PatternPlayer::trackStepClocks(*p, t, true);
            const auto k = int64_t(std::floor(m_proc.seqPosition() / sc + 1e-9));
            g.play = mnm::md::PatternPlayer::directed(k, g.trackLen > 0 ? g.trackLen : g.length, p->trackDir[t], t);
        }
    }
    m_keys.setGrid(g);
}

// Binds the LEV column and the track pages to the selected track
void MdEditor::bindTrackPages()
{
    const int t = m_track;
    m_levelAttach.reset();
    m_levelAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(m_proc.apvts, levelId(t), m_level);
    m_level.setDoubleClickReturnValue(true, 100.0);
    m_shownMachineId = -2; m_pagesMachineId = -2;
    rebuildSynPage();
}

// The SYNTHESIS page follows the machine: its labels and defaults from the OS file's descriptor
void MdEditor::rebuildSynPage()
{
    const int id = m_proc.machineIdOf(m_track);
    int shown = id;   // CTR-8P: its knob labels also follow the TRK / PAR assignments
    if (id == kCtr8p)
        for (int p = 8; p < 24; ++p) shown = (shown * 131 + int(std::lround(m_proc.apvts.getRawParameterValue(trackParamId(m_track, p))->load()))) & 0x7FFFFF;
    const bool tonal = m_proc.apvts.getRawParameterValue(tonalId(m_track))->load() >= 0.5f;
    if (tonal) shown ^= 0x400000;   // (TONAL shows another page)
    if (shown == m_shownMachineId) return;
    m_shownMachineId = shown;
    const auto* m = m_proc.machineInfo(id);
    for (int k = 0; k < 8; ++k) {
        m_synLabels[size_t(k)] = m ? m->labels[size_t(k)] : std::string();
        auto& p = m_synParams[size_t(k)];
        p = m_synLabels[size_t(k)].empty() ? blank() : numeric("", m ? m->defaults[size_t(k)] : 0);
        p.label = m_synLabels[size_t(k)].c_str();
    }
    {   // the GND machines' extra oscillators: their interval to the first (OFF, 0, +7 = seven semitones, +7Q = and a quarter tone)
        static const auto names = [] {
            static std::array<std::string, 128> s;
            std::array<const char*, 128> n{};
            for (int v = 0; v < 128; ++v) {
                const int q = v - 64, semis = std::abs(q) / 2;
                s[size_t(v)] = v == 0 ? "OFF" : q == 0 ? "0" : std::string(q > 0 ? "+" : "-") + (semis ? std::to_string(semis) : "") + (std::abs(q) % 2 ? "Q" : "");
                n[size_t(v)] = s[size_t(v)].c_str();
            }
            return n;
        }();
        for (int k = 0; k < 8; ++k) {
            const juce::String l(m_synParams[size_t(k)].label);
            if ((id == 1 || id == 4 || id == 5) && (l == "PTC2" || l == "PTC3" || l == "PTC4"))
                m_synParams[size_t(k)] = readout(m_synParams[size_t(k)].label, names.data(), 128, 0);
        }
    }
    if (tonal) {   // TONAL: a pitch knob the plugin has measured shows the note each value plays (+ a quarter tone up)
        for (int k = 0; k < 8; ++k)
            if (const auto* names = pitchNames(id, k)) m_synParams[size_t(k)] = readout(m_synParams[size_t(k)].label, names, 128, m_synParams[size_t(k)].defaultRaw);
    }
    if (isMidMachine(id)) {   // NOTE as a note, N2 N3 PB centred
        m_synParams[0] = named(m_synParams[0].label, 0, 64);
        for (int k : {1, 2, 5}) { const auto* l = m_synParams[size_t(k)].label; m_synParams[size_t(k)] = bipolar(l); }
    }
    if (id == kCtr8p)   // P1..P8 show the parameter they turn
        for (int k = 0; k < 8; ++k) {
            const int tt = juce::jmin(15, int(std::lround(m_proc.apvts.getRawParameterValue(trackParamId(m_track, 8 + 2 * k))->load())));
            const int tp = juce::jmin(23, int(std::lround(m_proc.apvts.getRawParameterValue(trackParamId(m_track, 9 + 2 * k))->load())));
            static const char* const code[24] = {"S1", "S2", "S3", "S4", "S5", "S6", "S7", "S8", "AMD", "AMF", "EQF", "EQG",
                                                 "FF", "FW", "FQ", "SRR", "DIS", "VOL", "PAN", "DEL", "REV", "LS", "LD", "LM"};
            m_synLabels[size_t(k)] = (juce::String(tt + 1) + code[tp]).toStdString();   // "5S1" = track 5 SYN1, "16VOL"
            m_synParams[size_t(k)].label = m_synLabels[size_t(k)].c_str();
        }
    const int t = m_track;
    bindTrackPage(m_syn, m_synParams.data(), [t](int k) { return knobId(t, k); }, [](int k) { return k; });
    // the other pages follow the machine family (rebound on a machine change only: a turn of an 8P TRK / PAR is not one)
    if (id == m_pagesMachineId) return;
    m_pagesMachineId = id;
    const bool mid = isMidMachine(id), master = ctrMasterFx(id) >= 0;
    bindTrackPage(m_fx, mid ? kMidFx : id == kCtr8p ? kCtr8pFx : master ? kBlankPage : kFxParams, [t](int k) { return fxId(t, k); }, [](int k) { return 8 + k; });
    bindTrackPage(m_routing, mid ? kMidRouting : id == kCtr8p ? kCtr8pRouting : master ? kGroupsOnly : id == kCtrAll ? kCtrAllRouting : kRoutingParams, [t](int k) {
        static juce::String (* const ids[8])(int) = {distId, volId, panId, delId, revId, routeId, trigGroupId, muteGroupId};
        return ids[k](t);
    }, [](int k) { return k < 5 ? 16 + k : -1; });
    bindTrackPage(m_lfo, id == kCtr8p ? kCtr8pLfo : id == kCtrAll ? kCtrAllLfo : kLfoParams, [t](int k) { return lfoId(t, k); }, [](int k) { return k >= 5 ? 21 + (k - 5) : -1; });
}

void MdEditor::bindMasterFx(int fx)
{
    m_masterTab = fx;
    std::array<spec::Param, 8> params{};
    for (int k = 0; k < 8; ++k) params[size_t(k)] = masterParam(fx, k);
    if (m_heldScene < 0) { m_master.bind(params.data(), [fx](int k) { return masterFxId(fx, k); }); return; }
    const int sc = m_heldScene;   // a held scene: the master effects' knobs lock into it too
    auto paramValue = [this, fx](int k) {
        if (auto* a = m_proc.apvts.getParameter(masterFxId(fx, k))) return int(std::lround(a->convertFrom0to1(a->getValue())));
        return 0;
    };
    m_master.bindCustom(params.data(),
        [this, sc, fx, paramValue](int k) { const int v = m_proc.sceneValue(sc, MdProcessor::sceneFxSlotOf(fx, k)); return v >= 0 ? v : paramValue(k); },
        [this, sc, fx](int k, int v) {
            const int slot = MdProcessor::sceneFxSlotOf(fx, k);
            doEditScene(sc, "scene lock", [this, sc, slot, v] { m_proc.setSceneValue(sc, slot, v); }, slot);
            refreshGrid();
        },
        [this, sc, fx](int k) {
            const int slot = MdProcessor::sceneFxSlotOf(fx, k);
            doEditScene(sc, "scene lock off", [this, sc, slot] { m_proc.setSceneValue(sc, slot, -1); });
            refreshGrid();
        },
        [this, sc, fx](int k) { return m_proc.sceneValue(sc, MdProcessor::sceneFxSlotOf(fx, k)) >= 0; });
}

void MdEditor::toggleScenes()
{
    m_sceneMode = !m_sceneMode;
    holdStep(-1);
    if (!m_sceneMode) holdScene(-1);
    flash(m_sceneMode ? "SCENES" : "TRACKS");
    refreshGrid();
}

// A scene held for editing (-1: none): it plays whole, and the track pages and the master effects lock into it
void MdEditor::holdScene(int s)
{
    if (s == m_heldScene) return;
    m_heldScene = s;
    m_proc.setSceneAudition(s);
    const juce::String badge = s >= 0 ? "SCN" + juce::String(s + 1) : juce::String();   // (the master page's tabs leave no room for one)
    for (auto* pg : {&m_syn, &m_fx, &m_routing, &m_lfo}) pg->setBadge(s >= 0 ? badge.toRawUTF8() : nullptr);
    m_shownMachineId = -2;
    m_pagesMachineId = -2;
    rebuildSynPage();
    bindMasterFx(m_masterTab);
    refreshGrid();
}

void MdEditor::sceneMenu(int s)
{
    const int n = m_proc.sceneLocks(s);
    juce::PopupMenu m;
    m.addSectionHeader("SCENE " + juce::String(s + 1) + (n ? " - " + juce::String(n) + (n == 1 ? " LOCK" : " LOCKS") : juce::String(" - EMPTY")));
    m.addItem(1, m_heldScene == s ? "Release (stop editing)" : "Hold to edit (turn the knobs)");
    m.addItem(2, "Put on A", true, m_proc.sceneOf(false) == s);
    m.addItem(3, "Put on B", true, m_proc.sceneOf(true) == s);
    m.addSeparator();
    m.addItem(4, "Copy", n > 0);
    m.addItem(5, "Paste", !m_sceneClip.empty());
    m.addItem(6, "Clear", n > 0);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&m_keys), [this, s](int r) {
        auto setSide = [this](const juce::String& id, int v) { if (auto* a = m_proc.apvts.getParameter(id)) a->setValueNotifyingHost(a->convertTo0to1(float(v))); };
        if (r == 1) holdScene(m_heldScene == s ? -1 : s);
        else if (r == 2) setSide(sceneAId(), s + 1);
        else if (r == 3) setSide(sceneBId(), s + 1);
        else if (r == 4) { m_sceneClip = m_proc.sceneData(s); flash("COPIED SCN " + juce::String(s + 1)); }
        else if (r == 5) { doEditScene(s, "paste scene", [this, s] { m_proc.setSceneData(s, m_sceneClip); }); flash("PASTED"); }
        else if (r == 6) { doEditScene(s, "clear scene", [this, s] { m_proc.setSceneData(s, {}); }); flash("CLEARED"); }
        if (r >= 4) { for (auto* pg : {&m_syn, &m_fx, &m_routing, &m_lfo, &m_master}) pg->pull(); }
        refreshGrid();
    });
}

void MdEditor::setMachine(int index)
{
    if (auto* p = m_proc.apvts.getParameter(machineId(m_track))) {
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(float(index)));
        p->endChangeGesture();
    }
    timerCallback();
}

void MdEditor::showMenu()
{
    juce::PopupMenu skins;
    const auto current = skin::current().preset;
    for (int i = 0; i < skin::kNumPresets; ++i)
        skins.addItem(100 + i, i == int(skin::Preset::Custom) ? juce::String("CUSTOM...") : juce::String(skin::kPresetNames[i]), true, int(current) == i);
    juce::PopupMenu m;
    m.addItem(5, "INIT KIT");
    m.addItem(1, "SELECT MACHINEDRUM OS FILE...");
    m.addItem(6, "CLEAR OS FILE SELECTION", m_proc.firmwarePath().isNotEmpty());
    m.addSeparator();
    m.addItem(2, "IMPORT MACHINEDRUM .SYX...");
    m.addItem(9, "LIBRARY", true, m_panel.isOpen());
    m.addSeparator();
    juce::PopupMenu outputs;   // as Monomodule Six's Plugin Outputs
    const int outMode = int(std::lround(m_proc.apvts.getRawParameterValue(outputModeId())->load()));
    outputs.addItem(40, "HARDWARE (MAIN A/B, OUT C/D, OUT E/F)", true, outMode == int(OutputMode::Hardware));
    outputs.addItem(41, "PER TRACK (TRACK 1-16, WHERE ENABLED)", true, outMode == int(OutputMode::Tracks));
    m.addSubMenu("PLUGIN OUTPUTS", outputs);
    m.addItem(16, "MIXER  (M)", true, m_mixer.isVisible());
    m.addItem(31, "SEQ: ALL 16 TRACKS' STEPS  (Q)", true, m_seqView.isVisible());
    m.addItem(17, "TOOLTIPS", true, m_tips != nullptr);
    m.addSeparator();
    m.addItem(18, "UNDO KIT CHANGE  (CTRL+ALT+Z)", m_kitUndo.valid);
    m.addItem(19, "RELOAD KIT  (CTRL+R)", m_proc.loadedKitKey().isNotEmpty());
    m.addItem(20, "COPY T" + juce::String(m_track + 1) + " MACHINE  (CTRL+SHIFT+C)");
    m.addItem(21, "PASTE MACHINE ONTO T" + juce::String(m_track + 1) + "  (CTRL+SHIFT+V)", m_soundClip.has_value());
    m.addItem(22, "CLEAR T" + juce::String(m_track + 1) + " MACHINE  (CTRL+SHIFT+DEL)");
    m.addItem(25, "SWAP T" + juce::String(m_track + 1) + " WITH T" + juce::String((m_track + 15) % 16 + 1) + "  (CTRL+ALT+LEFT)");
    m.addItem(26, "SWAP T" + juce::String(m_track + 1) + " WITH T" + juce::String((m_track + 1) % 16 + 1) + "  (CTRL+ALT+RIGHT)");
    m.addItem(30, "TONAL T" + juce::String(m_track + 1) + " (PITCH AS NOTES)", true, trackTonal(m_track));
    m.addItem(27, "CLONE PATTERN TO " + juce::String(mnm::mddump::patternSlotName((editSlot() + 1) % 128)) + "  (CTRL+SHIFT+D)");
    m.addItem(28, "INSERT EMPTY PATTERN BEFORE");
    m.addItem(29, "INSERT EMPTY PATTERN AFTER");
    m.addItem(11, "MIDI SETTINGS...");
    m.addItem(23, "SAMPLES...");
    m.addItem(24, "SOUND POOL...");
    m.addSeparator();
    {
        const int sl = juce::jlimit(0, 31, int(std::lround(m_proc.apvts.getRawParameterValue(songId())->load())));
        m.addItem(12, "EDIT SONG " + juce::String(sl + 1).paddedLeft('0', 2) + "...");
    }
    m.addItem(13, m_proc.bankProjectId().isNotEmpty() ? "SAVE PATTERNS + SONGS TO LIBRARY (" + m_proc.bankName().toUpperCase() + ")"
                                                      : juce::String("SAVE PATTERNS + SONGS TO LIBRARY (NEW PROJECT)"));
    m.addItem(14, m_undo.empty() ? juce::String("UNDO") : "UNDO " + m_undo.back().label.toUpperCase() + "  (CTRL+Z)", !m_undo.empty());
    m.addItem(15, m_redo.empty() ? juce::String("REDO") : "REDO " + m_redo.back().label.toUpperCase() + "  (CTRL+SHIFT+Z)", !m_redo.empty());
    m.addItem(10, "SYNC BPM TO HOST", true, m_bpmSync.getToggleState());
    m.addSubMenu("SKIN", skins);
    m.addItem(7, "SHOW ENGINE STATUS", true, m_showStatus);
    m.addItem(4, juce::String("SAMPLE MEMORY USED ") + juce::String(int(std::lround(m_proc.sampleMemoryUsed() * 100.0))) + "%", false);
    m.addSeparator();
    m.addItem(8, "PLUGIN INFO...");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&m_menuButton), [this](int r) {
        if (r == 11) { openMidiPanel(); return; }
        if (r == 23) { openSamplePanel(); return; }
        if (r == 24) { openPoolPanel(); return; }
        if (r == 25 || r == 26) { swapTrack(r == 25 ? -1 : 1); return; }
        if (r == 27) { clonePattern(); return; }
        if (r == 30) { toggleTonal(); return; }
        if (r == 28 || r == 29) { insertPattern(r == 28 ? -1 : 1); return; }
        if (r == 16) { toggleMixer(); return; }
        if (r == 31) { toggleSeqView(); return; }
        if (r == 18) { undoKit(); return; }
        if (r == 19) { reloadKit(); return; }
        if (r == 20) { copyMachine(); return; }
        if (r == 21) { pasteMachine(); return; }
        if (r == 22) { clearMachine(); return; }
        if (r == 17) { setTooltipsOn(m_tips == nullptr); saveSharedSetting("tooltips", m_tips ? "1" : "0"); return; }
        if (r == 12) { openSongEditor(); return; }
        if (r == 13) { saveBankToLibrary(); return; }
        if (r == 14) { undo(); return; }
        if (r == 15) { redo(); return; }
        if (r == 1) chooseOsFile();
        else if (r == 2) importSyx();
        else if (r == 5) { m_proc.initKit(); selectTrack(m_track); timerCallback(); }
        else if (r == 6) { m_proc.clearFirmware(); timerCallback(); }
        else if (r == 7) { m_showStatus = !m_showStatus; resized(); timerCallback(); }
        else if (r == 8) { m_about.setVisible(true); m_about.toFront(false); }
        else if (r == 9) { if (m_panel.isOpen()) m_panel.close(); else m_panel.open(); }
        else if (r == 10) m_bpmSync.setToggleState(!m_bpmSync.getToggleState(), juce::sendNotificationSync);
        else if (r == 40 || r == 41) { if (auto* p = m_proc.apvts.getParameter(outputModeId())) p->setValueNotifyingHost(p->convertTo0to1(float(r - 40))); }
        else if (r == 100 + int(skin::Preset::Custom)) { m_skinDialog.setBounds(getLocalBounds()); m_skinDialog.open(); }
        else if (r >= 100) applySkin(skin::presetSkin(skin::Preset(r - 100)));
    });
}

void MdEditor::skinChanged()
{
    m_lnf.applySkin();
    sendLookAndFeelChange();
    repaint();
}

void MdEditor::applySkin(const skin::Skin& s)
{
    skin::apply(s);
    skin::save(s);
    m_lnf.applySkin();
    sendLookAndFeelChange();
    repaint();
}

void MdEditor::mouseDown(const juce::MouseEvent& e)
{
    auto* c = e.eventComponent;
    if (m_drop.isVisible() && c != &m_drop && !m_drop.isParentOf(c) && c != &m_strip) m_drop.close();
    if (m_picker.isOpen() && c != &m_picker && !m_picker.isParentOf(c) && c != &m_machineBlock) m_picker.close();
    int page = 0;   // a track knob touched: the parameter LANE shows
    for (auto* pg : {&m_syn, &m_fx, &m_routing, &m_lfo}) {
        const int k = pg->cellIndexOf(c);
        const int q = k < 0 ? -1 : page == 0 ? k : page == 1 ? 8 + k : page == 2 ? (k < 5 ? 16 + k : -1) : (k >= 5 ? 16 + k : -1);
        if (q >= 0 && q != m_laneParam) { m_laneParam = q; if (m_markMode == 8) flash(laneName()); else refreshGrid(); }
        ++page;
    }
}

void MdEditor::timerCallback()
{
    if (m_muteQueue != 0 && !juce::ModifierKeys::currentModifiers.isShiftDown()) applyMuteQueue();   // Shift let go: the queued mutes flip together
    if (m_midiPanel.learning() >= 0) if (const int n = m_proc.takeLearned(); n >= 0) m_midiPanel.learned(n);
    if (m_midiPanel.isVisible() && m_midiPanel.inputPage()) m_midiPanel.repaint();   // the input meters   // LEARN: the note played
    // the LCD artwork follows the Monomachine OS file the other Monomodule plugins use
    if (const auto path = loadSharedOsPath(); path != m_artPath) {
        m_artPath = path;
        if (one::loadLcdArt(path)) { resized(); repaint(); }
    }
    m_bpm.setHostBpm(float(m_proc.hostBpm()));
    if (--m_osPoll <= 0) { m_osPoll = 40; m_proc.refreshSharedOsPath(); }   // an OS file picked in another instance (every ~2 s)
    const bool ready = m_proc.engineReady();
    if (ready != m_ready) m_shownMachineId = -2;   // the labels come from the OS file
    m_ready = ready;
    m_status.setVisible(false);
    m_osButton.setVisible(false);
    if (m_missingOs.isVisible() == ready) { m_missingOs.setVisible(!ready); if (!ready) m_missingOs.toFront(false); }
    if (!ready) m_missingOs.setStatusMessage(m_proc.firmwarePath().isNotEmpty() ? m_proc.statusText() : juce::String());
    m_engineStatus.setVisible(m_showStatus);
    if (m_showStatus) m_engineStatus.setText(m_proc.statusText() + (m_proc.firmwarePath().isNotEmpty() ? "   " + m_proc.firmwarePath() : juce::String()), juce::dontSendNotification);
    if (--m_skinPoll <= 0) {   // a skin chosen in another Monomodule window
        m_skinPoll = 40;
        if (!m_skinDialog.isVisible()) if (const auto s = skin::load(); s != skin::current()) { skin::apply(s); skinChanged(); }
    }
    {   // EXTRAS: FILL while F is held (Shift+F latches it); off: no extras windows, no fill
        const bool on = m_proc.extrasOn();
        if (!on) { m_fillLatch = false; if ((m_markMode >= 4 && m_markMode <= 6) || m_markMode == 9) m_markMode = 0; }
        const bool held = on && hasKeyboardFocus(true) && juce::KeyPress::isKeyCurrentlyDown('F') && !juce::ModifierKeys::currentModifiers.isAnyModifierKeyDown();
        m_proc.setFill(on && (held || m_fillLatch));
    }
    // machines: the block, the keys, and the SYNTHESIS page when the selected track's machine changed
    for (int t = 0; t < kTracks; ++t) {
        const int idx = juce::jlimit(0, kNumMachines - 1, int(std::lround(m_proc.apvts.getRawParameterValue(machineId(t))->load())));
        m_keys.setMachine(t, idx);
        m_keys.setActive(t, m_proc.trackActivity(t) > 0.012f);
        if (t == 0) {
            const bool seq = m_proc.apvts.getRawParameterValue(seqId())->load() >= 0.5f && m_proc.seqPattern() >= 0;   // an empty pattern runs too
            m_keys.setSeq(m_proc.seqStep(), seq ? m_proc.seqLength() : 0, m_proc.seqTrigs(m_track));
            refreshGrid();
            {   // a finished recording run: one undo step
                MdProcessor::RecordedEdit re;
                while (m_proc.takeRecordedEdit(re)) { m_undo.push_back({re.slot, re.before, re.after, "recording"}); m_redo.clear(); m_lastCoalesce = -1; }
                if (m_proc.recording()) m_seqBar.repaint();   // the blinking dot
                if (m_songEd.isVisible()) {   // the SONG knob's song, as it plays
                    const int sl = juce::jlimit(0, 31, int(std::lround(m_proc.apvts.getRawParameterValue(songId())->load())));
                    if (sl != m_songEd.slot()) m_songEd.show(sl); else m_songEd.repaint();
                }
                if (m_mixer.isVisible()) m_mixer.repaint();   // the meters
                m_seqView.follow();   // the playing steps (and the page, playing)
            }
            if (m_outTab == 1) m_out.pull();
            if (m_heldStep >= 0) for (auto* pg : {&m_syn, &m_fx, &m_routing, &m_lfo}) pg->pull();
            if (m_heldScene >= 0) for (auto* pg : {&m_syn, &m_fx, &m_routing, &m_lfo, &m_master}) pg->pull();
            if (--m_ptnPoll <= 0) {   // the bank: its name on the panel, its empty slots marked
                m_ptnPoll = 10;
                const auto bn = m_proc.bankName();
                const auto badge = bn.isEmpty() ? juce::String("--") : bn == "PLUGIN" ? juce::String("NEW") : bn.toUpperCase().removeCharacters(" ");   // the bank's name, cut to the room the tabs leave
                if (badge != m_bankBadge) { m_bankBadge = badge; m_out.setBadge(m_bankBadge.toRawUTF8()); }
                bool changed = false;
                for (int s = 0; s < 128; ++s) {
                    const std::string want = std::string(kPatternNames[s]) + (m_proc.bankHasPattern(s) ? "" : " --");
                    if (want != m_ptnNames[size_t(s)]) { m_ptnNames[size_t(s)] = want; m_ptnNamePtrs[size_t(s)] = m_ptnNames[size_t(s)].c_str(); changed = true; }
                }
                if (changed) m_out.repaint();
            }
        }
        m_keys.setFlags(t, m_proc.apvts.getRawParameterValue(muteId(t))->load() >= 0.5f, m_proc.trackLocked(t));
        if (t == m_track && idx != m_machineIndex) { m_machineIndex = idx; m_machineBlock.setMachine(idx); }
    }
    rebuildSynPage();
    m_level.setMeter(m_proc.trackPeak(m_track));
    // ROM machines: their sample slot in the SYNTHESIS title bar
    const int id = m_proc.machineIdOf(m_track);
    const bool rom = isRomMachine(id);
    if (rom) {
        // as much of the sample's name as fits beside the page title
        const int room = KnobPage::kLcdW - LcdCanvas::textWidth(spec::kFontBold8, "SYNTHESIS") - 2 - 6 - 5;
        juce::String text = m_proc.sampleName(romSlotOf(id)).toUpperCase();
        if (text.isEmpty()) text = "LOAD SAMPLE";
        while (text.length() > 1 && LcdCanvas::textWidth(spec::kFontSmall4x5, text.toRawUTF8()) > room) text = text.dropLastCharacters(1);
        if (m_sample.getButtonText() != text) { m_sample.setButtonText(text); resized(); }
    }
    if (m_sample.isVisible() != rom) { m_sample.setVisible(rom); resized(); }
    if (m_proc.previewPoll()) { m_drop.repaint(); m_panel.repaint(); }   // an audition ended
    m_panel.refreshIfChanged();
    if ((m_tick++ % 5) == 0) {   // the modified marks: a few times a second
        m_strip.setKit(m_proc.kitName(), m_proc.kitModified());
        m_strip.setSound(m_track, soundDisplayName(m_track), m_proc.soundModified(m_track));
    }
    m_strip.setVisible(ready);
}

void MdEditor::paint(juce::Graphics& g)
{
    g.fillAll(lcd::paper);
    drawShnolkLogo(g, m_logoBounds.toFloat(), lcd::ink);
}

void MdEditor::resized()
{
    auto r = getLocalBounds().reduced(10, 8);
    auto footer = r.removeFromBottom(16);
    m_footerVersion.setBounds(footer.removeFromLeft(200));
    m_footerBy.setBounds(footer.removeFromRight(240));

    const int levW = 19 * kScale, top = r.getY(), gap = 12;
    auto header = r.removeFromTop(48);
    m_logoBounds = header.removeFromLeft(levW).withY(top).withHeight(18 * kScale);
    header.removeFromLeft(8);
    m_machineBlock.setBounds(header.getX(), top, m_machineBlock.preferredWidth(), MdMachineBlock::kLcdH * kScale);
    auto headerTop = header.removeFromTop(30);
    const int barGap = 8;   // the one gap between the header's separate controls (MdKitStrip / MdSeqBar's kGap at 2x)
    headerTop.removeFromRight((headerTop.getRight() - (m_machineBlock.getRight() + 12)) % MdSeqBar::kS);   // MENU and SYNC on whole bar pixels, so STEP and GRID|MIX line up under them exactly
    m_menuButton.setBounds(headerTop.removeFromRight(32 * kScale));
    headerTop.removeFromRight(barGap);
    m_bpmSync.setBounds(headerTop.removeFromRight(28 * kScale));
    headerTop.removeFromRight(barGap);
    m_bpm.setBounds(headerTop.removeFromRight(LcdCanvas::tallDigitsWidth("888.8") * kScale));   // as wide as the widest tempo
    headerTop.removeFromRight(2 * kScale);
    m_bpmLabel.setBounds(headerTop.removeFromRight((LcdCanvas::textWidth(spec::kFontBold8, "BPM") + 2) * kScale));   // +2: the last glyph can draw past its advance
    {   // the kit strip: from the machine block to BPM (the sound selector takes what is left)
        const int x0 = m_machineBlock.getRight() + 12, x1 = m_bpmLabel.getX() - barGap;   // from where the sequencer bar starts
        const int w = m_strip.preferredWidth(juce::jmax(0, x1 - x0)) / MdKitStrip::kS * MdKitStrip::kS;
        m_strip.setBounds(x0, top, w, MdKitStrip::kLcdH * MdKitStrip::kS);
    }
    {   // without an OS file: the notice and its button beside the machine block
        auto s = headerTop.withLeft(m_machineBlock.getRight() + 16);
        m_status.setBounds(s.removeFromLeft(LcdCanvas::textWidth(spec::kFontBold8, "NO MACHINEDRUM OS FILE") * kScale + 6));
        s.removeFromLeft(10);
        m_osButton.setBounds(s.removeFromLeft((LcdCanvas::textWidth(spec::kFontBold8, "SELECT OS FILE") + 8) * kScale));
    }
    {   // the sequencer bar: under the kit strip, from the machine block to the right edge
        const int x0 = m_machineBlock.getRight() + 12;
        m_seqBar.setBounds(x0, m_strip.getBottom() + 6, (r.getRight() - x0) / MdSeqBar::kS * MdSeqBar::kS, MdSeqBar::kLcdH * MdSeqBar::kS);
        auto col = [&](MdKitStrip::Part p, bool right) { const auto b = m_strip.partBounds(p) + m_strip.getPosition(); return ((right ? b.getRight() : b.getX()) - x0) / MdSeqBar::kS; };
        m_seqBar.setAnchors({(m_bpmSync.getX() - x0) / MdSeqBar::kS, m_bpmSync.getWidth() / MdSeqBar::kS,
                             (m_menuButton.getX() - x0) / MdSeqBar::kS, (m_menuButton.getRight() - x0) / MdSeqBar::kS - (m_menuButton.getX() - x0) / MdSeqBar::kS,
                             col(MdKitStrip::KitPrev, false), col(MdKitStrip::KitSave, true), col(MdKitStrip::SoundPrev, false), col(MdKitStrip::Library, true)});
    }
    r.removeFromTop(6);

    auto body = r;
    auto lev = body.removeFromLeft(levW);
    body.removeFromLeft(8);
    body.removeFromTop(36);   // the machine block's lower part and the gap under it
    auto keys = body.removeFromBottom(MdTrackKeys::kLcdH * kScale);
    body.removeFromBottom(gap);
    // the track keys run from the LEV column's left edge to the pages' right edge (the LEV column ends above them)
    {   // ... at a whole number of LCD pixels (the keys paint in LCD pixels; a remainder would stay unpainted)
        const int right = keys.getX() + 3 * KnobPage::kWidth + 2 * gap;
        const int w = (right - lev.getX()) / kScale * kScale;
        m_keys.setBounds(keys.withLeft(right - w).withRight(right));
    }
    lev = lev.withTop(body.getY() - 11 * kScale).withBottom(body.getY() + 2 * KnobPage::kHeight + gap);
    m_level.setBounds(lev.withHeight((lev.getHeight() / kScale) * kScale));

    auto place = [](juce::Rectangle<int> b, KnobPage& page) { page.setBounds(b.withTop(b.getY() - page.overhangPx())); };   // tabs stand above the page
    auto placeRow = [&](juce::Rectangle<int> row, KnobPage& a, KnobPage& b, KnobPage& c) {
        place(row.removeFromLeft(KnobPage::kWidth), a); row.removeFromLeft(gap);
        place(row.removeFromLeft(KnobPage::kWidth), b); row.removeFromLeft(gap);
        place(row.removeFromLeft(KnobPage::kWidth), c);
    };
    placeRow(body.removeFromTop(KnobPage::kHeight), m_syn, m_fx, m_routing);
    body.removeFromTop(gap);
    placeRow(body.removeFromTop(KnobPage::kHeight), m_lfo, m_master, m_out);

    // the sample slot stands in the SYNTHESIS title bar, right-aligned like a page badge
    const int bw = m_sample.preferredWidth();
    m_sample.setBounds(m_syn.getRight() - bw - kScale, m_syn.getY() + m_syn.overhangPx() + kScale, bw, (KnobPage::kTitleH - 2) * kScale);
    m_saveDialog.setBounds(getLocalBounds());
    m_missingOs.setBounds(getLocalBounds());
    m_about.setBounds(getLocalBounds());
    m_skinDialog.setBounds(getLocalBounds());
    m_engineStatus.setBounds(m_machineBlock.getRight() + 12, m_strip.getBottom() + 1, getWidth() - m_machineBlock.getRight() - 22, 16);
    m_picker.setTargetBounds(juce::Rectangle<int>(m_syn.getX(), m_syn.getY(), m_routing.getRight() - m_syn.getX(), m_out.getBottom() - m_syn.getY()));
    m_panel.setTargetBounds(juce::Rectangle<int>(m_syn.getX(), m_syn.getY(), m_routing.getRight() - m_syn.getX(), m_out.getBottom() - m_syn.getY()));
}

} // namespace mnm::plugin::md
