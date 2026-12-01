// The GND machines beyond OS 1.63's, rendered on the host from GND-SN's own voice: a track with GND-SW, GND-PU (or
// GND-SN with its extra oscillators on) runs GND-SN's DSP code, so pitch (PTCH), its ramp (RAMP, RDEC) and the decay
// (DEC) are the OS's to the bit; after each pass the block is redrawn here from that voice's state words, with
// another waveform and up to three oscillators more, then goes on to the mixer like any voice.
//
// GND-SN's render (DSP2 P:0x1000AD, its trig P:0x1000A4) on the track's block Y:0x800 + 0x40 t:
//   y:1 pitch, y:2 decay factor, y:3 ramp depth, y:4 ramp decay factor, y:6 ramp envelope,
//   y:7 / y:8 phase (48 bits; 15 bits whole into the sine table X:0x148000), y:A / y:9 amplitude envelope (48 bits)
//   once a block: inc = (pitch + ramp env x depth) >> 6, ramp env *= ramp decay
//   per frame:   phase &= 0x7FFF (whole part), sample = table[phase] >> 2, phase += inc;
//                out = sample x env, env *= decay (24 x 48 bits, as mpysu + dmac)
// A trig sets env and ramp env to 0x7FFFF8 and the phase to 0.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace mnm::md {

class GndOsc {
public:
    static constexpr int kFrames = 32;
    static bool isHostGnd(int id) { return id == kGndSw || id == kGndPu; }
    static constexpr int kGndSn = 1, kGndSw = 4, kGndPu = 5;
    // GND-SN's extras: knobs 5-8 (PTC2 PTC3 PTC4 UNIS) all 0 = the OS's voice untouched
    static bool snExtras(const std::array<int, 8>& raw) { return raw[4] >= 128 || raw[5] >= 128 || raw[6] >= 128 || raw[7] >= 128; }

    void setSineTable(std::vector<int32_t> table) { m_sine = std::move(table); }   // X:0x148000.., 32768 words
    // The voice's state words after the pass (y:1..y:A), whether it was trigged in it, the machine and its eight knobs
    // (raw 0..0x3FFF, live: LFOs and slews in): writes the block's 32 frames (24-bit)
    void render(int machine, const std::array<uint32_t, 11>& y, bool trigged, const std::array<int, 8>& raw, int32_t* out);
    // dev: GND-SN as the DSP plays it, from the same state (the reconstruction's check)
    void renderStockSine(const std::array<uint32_t, 11>& y, bool trigged, int32_t* out);

private:
    struct Start { int64_t phase; int64_t env; int32_t rampEnv; };
    Start start(const std::array<uint32_t, 11>& y, bool trigged);
    void keep(const std::array<uint32_t, 11>& y);
    std::vector<int32_t> m_sine;
    // the state at the end of the last pass (this pass starts there unless trigged)
    int64_t m_phase = 0, m_env = 0;
    int32_t m_rampEnv = 0;
    bool m_have = false;
    // the extra oscillators' phases (0..1), and the unison twins'
    std::array<double, 8> m_osc{};
    std::array<double, 8> m_blep{};
};

} // namespace mnm::md
