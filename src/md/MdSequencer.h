// The Machinedrum's pattern sequencer, as the OS runs it (MainOS 0x239762, called once per audio block from the
// control task at 0x20BAA4), for the plugin's pattern playback and the library previews.
//
// Time is counted in MIDI clocks (24 per quarter note). The OS's step timer is 30,000,000 / (BPM x 24) timer units
// per clock (0x23B8F0) times the clocks of a step, which the pattern's tempo multiplier picks from the table at
// 0x247E4C: 1x = 6, 2x = 3, 3/4x = 8, 3/2x = 4 clocks. A swung step's trigs come late by step x amount / 16384
// (0x23BA56; the amount is (percent - 50) x 16384 / 50). Which steps are swung, accented or slid is the pattern's
// global mask, or the track's own when the pattern's "edit all" flag for it is off.
//
// Locks (0x23B342..0x23B7D8): at a trig, every parameter locked on that step jumps to the lock value (target and live
// word, no slew); a parameter the track's last trig locked and this one does not jumps back to the kit value. A
// parameter keeps its lock until the track's next trig.
//
// Slides (0x23B49C..0x23B70A, applied per clock at 0x23AC7C): on a slide step, every parameter locked on it glides
// from the lock toward its value at the track's next trig (that trig's lock, else the kit value). The glide adds
// delta / clocks to the raw word (value << 7) once per clock, where clocks = the steps to the next trig x the step's
// clocks, less the swing delay (in whole clocks) when only this step is swung, plus it when only the next one is.
// It stops before it would pass the end. The slid value is the knob's target: the OS's slew smooths it.
#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include "MdDump.h"

namespace mnm::md {

struct SeqTrig {
    double clock = 0;                      // when (clocks from the sequence origin), swing included
    int64_t stepIndex = 0;                 // steps from the origin (the pattern's step = stepIndex % length)
    int step = 0, track = 0;
    bool accent = false;
    std::array<int16_t, 24> locks{};       // this step's lock per parameter, -1 = not locked
    uint32_t slideMask = 0;                // the parameters that slide from this trig
    std::array<int16_t, 24> slideTo{};     // their end: the next trig's lock, -1 = the kit value
    std::array<int32_t, 24> slideClocks{}; // their duration in clocks (the OS's integer count)
    bool retrig = false;                   // a retrig's later hit: the voice again, its locks already set
    bool lockOnly = false;                 // a trigless lock: its locks are set, no voice
    double gain = 1.0;                     // the hit's level against the trig's (a retrig's fade)
    int soundLock = 0;                     // 0 none, else the sound pool slot + 1 it plays (an extra)
};

// Monomodule's extras as the player plays them (all off by default, as a real MD): trig conditions, micro-timing,
// retrigs (MdDump.h). fill = FILL mode; seed makes the probabilities (a pass replays the same way for one seed).
struct TrigContext {
    bool extras = false, fill = false;
    uint32_t seed = 0;
};

class PatternPlayer {
public:
    // clocks (24 a quarter note) per step: the unit's 0 1x, 1 2x, 2 3/4x, 3 3/2x; then the plugin's own 4 1/2x, 5 1/4x,
    // 6 1/8x, 7 3x (kept in the same byte; a real MD knows only 0-3)
    static int stepClocks(int multiplier) { static const int t[8] = {6, 3, 8, 4, 12, 24, 48, 2}; return t[multiplier & 7]; }

    PatternPlayer() = default;
    explicit PatternPlayer(const mddump::Pattern& p) { set(p); }
    void set(const mddump::Pattern& p);
    // A song row plays steps [start, end) of its pattern (0x1001F48 / 0x1001F4C; a slide's next trig wraps in there too)
    void setRange(int start, int end);
    const mddump::Pattern& pattern() const { return m_p; }
    int length() const { return m_len; }
    int rangeStart() const { return m_start; }
    int span() const { return m_span; }        // the steps of one pass (the range)
    int clocksPerStep() const { return m_step; }
    double lengthClocks() const { return double(m_span) * m_step; }
    int stepOf(int64_t stepIndex) const { return m_start + int(stepIndex % m_span); }
    // With the extras, a track with its own length (shorter than the pass) loops there
    int spanOf(int track, bool extras) const { const int l = m_p.trackLen[track]; return extras && l > 0 && l < m_span ? l : m_span; }
    // stepIndex here counts the track's own steps (with the extras a track can have its own speed, trackStep); with
    // WRAP AFTER every track starts over at step 1 each wrap
    // (and the track's direction: its steps backward, back and forth or at random)
    int stepOf(int64_t stepIndex, int track, bool extras) const
    {
        return m_start + directed(localStep(stepIndex, track, extras), spanOf(track, extras), extras ? m_p.trackDir[track] : 0, track);
    }
    // The step (0..span - 1) a track plays at its n-th step of a run in a direction (RANDOM: the same for the same n)
    static int directed(int64_t n, int span, int dir, int track);
    // The track's step counted from the start of its wrap (WRAP AFTER; without one: the step itself), and which wrap
    int64_t localStep(int64_t stepIndex, int track, bool extras, int64_t* wrap = nullptr) const;
    // A track's loop in clocks (its length at its speed); WRAP AFTER's period (0 = none) and CHAIN AFTER's (when a
    // queued pattern can take over: the pass, every n steps, or the longest / shortest track's loop)
    double loopClocks(int track, bool extras) const { return double(spanOf(track, extras)) * trackStep(track, extras); }
    double wrapClocks(bool extras) const { return extras ? m_wrapClocks : 0.0; }
    double chainClocks(bool extras) const;
    // The condition a trig (or a trigless lock) plays by: its own, else (a trig) its track's; kCondAlways: none
    int condOf(int track, int step) const;
    // A step of the track in clocks: the pattern's, or with the extras the track's own speed of it
    double trackStep(int track, bool extras) const { return trackStepClocks(m_p, track, extras); }
    static double trackStepClocks(const mddump::Pattern& p, int track, bool extras);
    double swingClocks() const { return m_swing; }    // the delay of a swung step
    // How far after its step a trig can still sound: the swing; with the extras also a micro-timing nudge and retrigs
    // up to 8 steps on (of the slowest track). A pattern that ended keeps playing its trigs this long past its end.
    double tailClocks(bool extras) const;

    bool swung(int track, int step) const { return bit(m_p.swingEditAll, m_p.swing, m_p.swingPerTrack[track], step); }
    bool accented(int track, int step) const { return bit(m_p.accentEditAll, m_p.accent, m_p.accentPerTrack[track], step); }
    bool slid(int track, int step) const { return bit(m_p.slideEditAll, m_p.slide, m_p.slidePerTrack[track], step); }
    bool hasTrig(int track, int step) const { return step >= 0 && step < 64 && ((m_p.trigs[track] >> step) & 1); }
    bool hasLockTrig(int track, int step) const { return step >= 0 && step < 64 && ((m_p.lockTrigs[track] >> step) & 1) && !hasTrig(track, step); }
    int lock(int track, int param, int step) const;   // -1 = none

    // The trigs that fire in [from, to) (clocks from the origin, where the first pass starts), in time order, of the
    // steps 0 .. maxSteps - 1 counted from the origin (-1 = no end). A swung step's trigs belong to it even when they
    // come after the last step's end (a pattern change, a song row's end).
    // With ctx.extras, a trig plays when its condition does (conditionPlays), at its micro-timing, then its retrigs.
    void trigs(double from, double to, std::vector<SeqTrig>& out, int64_t maxSteps = -1, const TrigContext& ctx = {}) const;
    SeqTrig trigAt(int64_t stepIndex, int track, bool extras = false) const;   // the trig of that step (it must have one)
    // Does the trig of (stepIndex, track) pass its condition? Passes count from the origin; PRE / NEI look back at the
    // last trig with another kind of condition on the track / the track before (none: false). No condition: true.
    bool conditionPlays(int64_t stepIndex, int track, const TrigContext& ctx) const;
    double microClocks(int track, int step, double stepClocks) const { return double(m_p.micro[track][step]) * stepClocks / 24.0; }

private:
    static bool bit(uint32_t editAll, uint64_t global, uint64_t perTrack, int step) { return ((editAll ? global : perTrack) >> step) & 1; }
    bool plainCondition(int64_t stepIndex, int track, const TrigContext& ctx) const;   // any but PRE / NEI
    bool lastCondition(int64_t stepIndex, int track, bool inclusive, const TrigContext& ctx) const;   // PRE / NEI's look back
    int64_t neighbourStep(int64_t stepIndex, int track) const;   // NEI: the step of the track before at the same time (speeds)
    mddump::Pattern m_p;
    int m_len = 16, m_step = 6, m_start = 0, m_span = 16;
    double m_swing = 0;
    double m_wrapClocks = 0;   // WRAP AFTER's period in clocks (with the extras), 0 = none
    double extremeLoop(bool longest) const;   // the longest / shortest loop of the tracks that play
    int m_swingWhole = 0;   // the OS's integer clocks of the swing delay (slide durations)
    std::array<std::array<int16_t, 24>, 16> m_row{};   // lock row per (track, param), -1 = not locked
};

// One parameter's glide (the OS keeps its value, rate and end per track and parameter; 0x2AE996 / 0x2AFD4A / limits)
struct Glide {
    bool active = false;
    int32_t value = 0, rate = 0, end = 0;   // raw words (value << 7)
    double nextClock = 0;                   // the clock of its next step
    // start: the lock value (0..127) at the trig's clock; to: the end value (0..127)
    void start(int from, int to, int32_t clocks, double trigClock);
    // Steps it to the clock `now`; returns true when its value (>> 7) changed
    bool advance(double now);
    int target() const { return value >> 7; }
};

} // namespace mnm::md
