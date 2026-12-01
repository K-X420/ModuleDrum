#include "MdControl.h"
#include <array>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include "MdFirmware.h"

extern "C" {
#include "m68k.h"
}

// Musashi keeps one CPU in globals: one call at a time across every ControlCpu (and plugin instance).
namespace {
std::mutex g_cpuLock;
std::vector<uint8_t>* g_ram = nullptr;
uint32_t g_tempo = 0;
bool g_returned = false;

constexpr uint32_t kRamSize   = 0x800000;     // 8 MB flat: MainOS image, its globals and RAM, our frame
constexpr uint32_t kReturnPc  = 0x7F0000;     // the handler returns here (a NOP)
constexpr uint32_t kRawAddr   = 0x7F0100;     // u16 raw[8]
constexpr uint32_t kPacketAddr= 0x7F0200;     // u32 packet[kMaxPacket]
constexpr uint32_t kStackTop  = 0x7FFFF0;
constexpr uint32_t kSramBase  = 0x1000000;    // ColdFire internal SRAM (8 KB): copied code, DSP parameter mirrors
constexpr uint32_t kSramSize  = 0x2000;
constexpr uint32_t kSramShadow= 0x7E0000;     // where the SRAM lives inside m_ram
constexpr uint32_t kTempoAddr = 0x100150C;    // in SRAM: tempo = BPM x 24
constexpr int kMaxCycles = 2'000'000;
uint32_t g_stopPc = 0;

void ensureCpu()   // under g_cpuLock
{
    static bool initialised = false;
    if (!initialised) { m68k_init(); m68k_set_cpu_type(M68K_CPU_TYPE_68020); initialised = true; }
}

uint8_t rd8(uint32_t a)
{
    a &= 0xFFFFFFFF;
    if (a >= kTempoAddr && a < kTempoAddr + 4) return uint8_t(g_tempo >> (8 * (3 - (a - kTempoAddr))));
    if (a >= kSramBase && a < kSramBase + kSramSize) return (*g_ram)[kSramShadow + (a - kSramBase)];
    if (a < kRamSize) return (*g_ram)[a];
    return 0;   // unmapped (peripherals, flash aliases): reads as zero
}
void wr8(uint32_t a, uint8_t v)
{
    if (a >= kSramBase && a < kSramBase + kSramSize) { (*g_ram)[kSramShadow + (a - kSramBase)] = v; return; }
    if (a < kRamSize && a >= mnm::md::kMainOsBase) (*g_ram)[a] = v;   // vectors below the OS stay ours
}

// The same map for a whole word or long at once (the interpreter's every fetch and access comes through here): where
// the n bytes at a live, or null when they need the byte-by-byte way above (the tempo, unmapped space, an edge).
inline const uint8_t* readAt(uint32_t a, uint32_t n)
{
    if (a <= kRamSize - n) return g_ram->data() + a;
    const uint32_t o = a - kSramBase;
    if (o <= kSramSize - n && (a + n <= kTempoAddr || a >= kTempoAddr + 4)) return g_ram->data() + kSramShadow + o;
    return nullptr;
}
inline uint8_t* writeAt(uint32_t a, uint32_t n)
{
    if (a >= mnm::md::kMainOsBase && a <= kRamSize - n) return g_ram->data() + a;
    const uint32_t o = a - kSramBase;
    if (o <= kSramSize - n) return g_ram->data() + kSramShadow + o;
    return nullptr;
}
} // namespace

extern "C" {
unsigned int m68k_read_memory_8(unsigned int a) { return rd8(a); }
unsigned int m68k_read_memory_16(unsigned int a)
{
    if (const uint8_t* p = readAt(a, 2)) return (unsigned(p[0]) << 8) | p[1];
    return (unsigned(rd8(a)) << 8) | rd8(a + 1);
}
unsigned int m68k_read_memory_32(unsigned int a)
{
    if (const uint8_t* p = readAt(a, 4)) return (unsigned(p[0]) << 24) | (unsigned(p[1]) << 16) | (unsigned(p[2]) << 8) | p[3];
    return (unsigned(rd8(a)) << 24) | (unsigned(rd8(a + 1)) << 16) | (unsigned(rd8(a + 2)) << 8) | rd8(a + 3);
}
unsigned int m68k_read_disassembler_8(unsigned int a) { return m68k_read_memory_8(a); }
unsigned int m68k_read_disassembler_16(unsigned int a) { return m68k_read_memory_16(a); }
unsigned int m68k_read_disassembler_32(unsigned int a) { return m68k_read_memory_32(a); }
void m68k_write_memory_8(unsigned int a, unsigned int v) { wr8(a, uint8_t(v)); }
void m68k_write_memory_16(unsigned int a, unsigned int v)
{
    if (uint8_t* p = writeAt(a, 2)) { p[0] = uint8_t(v >> 8); p[1] = uint8_t(v); return; }
    wr8(a, uint8_t(v >> 8)); wr8(a + 1, uint8_t(v));
}
void m68k_write_memory_32(unsigned int a, unsigned int v)
{
    if (uint8_t* p = writeAt(a, 4)) { p[0] = uint8_t(v >> 24); p[1] = uint8_t(v >> 16); p[2] = uint8_t(v >> 8); p[3] = uint8_t(v); return; }
    wr8(a, uint8_t(v >> 24)); wr8(a + 1, uint8_t(v >> 16)); wr8(a + 2, uint8_t(v >> 8)); wr8(a + 3, uint8_t(v));
}
void md_m68k_instruction_hook(unsigned int pc)
{
    if (pc == kReturnPc || (g_stopPc && pc == g_stopPc)) { g_returned = true; m68k_end_timeslice(); }
}
}

namespace mnm::md {

ControlCpu::ControlCpu(const std::vector<uint8_t>& mainOs) : m_ram(kRamSize, 0)
{
    if (mainOs.size() > kReturnPc - kMainOsBase - 0x100000) throw std::runtime_error("MainOS image too large");
    std::memcpy(m_ram.data() + kMainOsBase, mainOs.data(), mainOs.size());
    // reset vectors (SSP, PC) and the return trampoline: NOP
    auto put32 = [&](uint32_t a, uint32_t v) { for (int k = 0; k < 4; ++k) m_ram[a + uint32_t(k)] = uint8_t(v >> (8 * (3 - k))); };
    put32(0, kStackTop);
    put32(4, kReturnPc);
    m_ram[kReturnPc] = 0x4E; m_ram[kReturnPc + 1] = 0x71;
    // the boot copy: MainOS 0x26237C.. -> SRAM 0x1000088..0x1000A2A (hot routines and initialised data)
    constexpr uint32_t kCopySrc = 0x26237C, kCopyDst = 0x1000088, kCopyEnd = 0x1000A2A;
    if (kCopySrc - kMainOsBase + (kCopyEnd - kCopyDst) <= mainOs.size())
        std::memcpy(m_ram.data() + kSramShadow + (kCopyDst - kSramBase), mainOs.data() + (kCopySrc - kMainOsBase), kCopyEnd - kCopyDst);
}

const ControlCpu::MasterFxSection& ControlCpu::masterFxSection(MasterFx fx)
{
    static const MasterFxSection sections[kNumMasterFx] = {
        {0x20B940, 0x1000D9C, 0x1001B74, 0x185, 8},    // reverb (Gate Box)
        {0x20B4AE, 0x1000DAC, 0x1001AF4, 0x150, 9},    // delay (Rhythm Echo)
        {0x20B74E, 0x1000DBC, 0x1001B44, 0x170, 10},   // EQ
        {0x20B604, 0x1000DCC, 0x1001B18, 0x17A, 11},   // dynamics
    };
    return sections[int(fx)];
}

int ControlCpu::disassemble(uint32_t pc, std::string& text)
{
    std::lock_guard<std::mutex> lock(g_cpuLock);
    g_ram = &m_ram;
    ensureCpu();
    char buf[256];
    const unsigned n = m68k_disassemble(buf, pc, M68K_CPU_TYPE_68020);
    text = buf;
    return int(n);
}

bool ControlCpu::call(uint32_t fn, uint32_t stopPc)
{
    // caller holds g_cpuLock; a C call with no arguments returning to the trampoline (or stopping at stopPc)
    g_ram = &m_ram;
    g_tempo = m_tempo;
    auto put32 = [&](uint32_t a, uint32_t v) { for (int k = 0; k < 4; ++k) m_ram[a + uint32_t(k)] = uint8_t(v >> (8 * (3 - k))); };
    const uint32_t sp = kStackTop - 0x100;
    put32(sp, kReturnPc);
    ensureCpu();
    m68k_pulse_reset();
    m68k_set_reg(M68K_REG_SP, sp);
    m68k_set_reg(M68K_REG_PC, fn);
    g_returned = false;
    g_stopPc = stopPc;
    int cycles = 0;
    while (!g_returned && cycles < kMaxCycles) cycles += m68k_execute(10000);
    g_stopPc = 0;
    m_lastCycles = cycles;
    m_lastPc = m68k_get_reg(nullptr, M68K_REG_PC);
    g_ram = nullptr;
    return g_returned;
}

bool ControlCpu::convertMasterFx(MasterFx fx, const std::array<uint16_t, 8>& raw, std::array<uint32_t, 16>& words)
{
    const auto& s = masterFxSection(fx);
    for (int k = 0; k < 8; ++k) { sram(s.rawAddr)[2 * k] = uint8_t(raw[size_t(k)] >> 8); sram(s.rawAddr)[2 * k + 1] = uint8_t(raw[size_t(k)]); }
    return convertMasterFxFromTick(fx, words);
}

bool ControlCpu::convertMasterFxFromTick(MasterFx fx, std::array<uint32_t, 16>& words)
{
    constexpr uint32_t kJoin = 0x20BA4C;
    const auto& s = masterFxSection(fx);
    bool ok;
    {
        std::lock_guard<std::mutex> lock(g_cpuLock);
        ok = call(s.entry, kJoin);
    }
    for (int k = 0; k < s.words && k < 16; ++k) {
        const uint8_t* p = sram(s.mirror + 4 * uint32_t(k));
        words[size_t(k)] = ((uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]) & 0xFFFFFF;
    }
    m_error = ok ? "" : "master FX section did not finish";
    return ok;
}

// ---- control tick ------------------------------------------------------------------------------------------

namespace {
constexpr uint32_t kTargets = 0x1000DDC, kLevelTargets = 0x1000F5C, kLfos = 0x1000F8C;
constexpr uint32_t kBase = 0x1000A4C, kLive = 0x10011CC, kLevelLive = 0x1000D7C;
constexpr uint32_t kFnLfoUpdate = 0x1000088, kFnSlewParams = 0x10002E0, kFnApplyLfos = 0x1000332, kFnSlewLevels = 0x100029E;
}

void ControlCpu::setTargets(const TrackParams& params, const std::array<uint8_t, 16>& levels, const std::array<std::array<uint8_t, 8>, 4>& masterFx)
{
    uint8_t* t = sram(kTargets);
    for (int tr = 0; tr < 16; ++tr)
        for (int k = 0; k < 24; ++k) t[24 * tr + k] = params[size_t(tr)][size_t(k)];
    uint8_t* l = sram(kLevelTargets);
    for (int tr = 0; tr < 16; ++tr) l[tr] = levels[size_t(tr)];
    for (int fx = 0; fx < 4; ++fx)
        for (int k = 0; k < 8; ++k) l[16 + 8 * fx + k] = masterFx[size_t(fx)][size_t(k)];
}

void ControlCpu::snapToTargets()
{
    auto put16 = [](uint8_t* p, uint16_t v) { p[0] = uint8_t(v >> 8); p[1] = uint8_t(v); };
    const uint8_t* t = sram(kTargets);
    for (int i = 0; i < 16 * 24; ++i) { put16(sram(kBase) + 2 * i, uint16_t(t[i] << 7)); put16(sram(kLive) + 2 * i, uint16_t(t[i] << 7)); }
    const uint8_t* l = sram(kLevelTargets);
    for (int i = 0; i < 48; ++i) put16(sram(kLevelLive) + 2 * i, uint16_t(l[i] << 7));
}

void ControlCpu::setLfo(int track, const uint8_t* lfo36)
{
    if (track < 0 || track > 15) return;
    std::memcpy(sram(kLfos + 36 * uint32_t(track)), lfo36, 36);
}

void ControlCpu::setLfoConfig(int track, const uint8_t* first5)
{
    if (track < 0 || track > 15) return;
    std::memcpy(sram(kLfos + 36 * uint32_t(track)), first5, 5);
}

void ControlCpu::lfoTrig(int track)
{
    if (track >= 0 && track <= 15) sram(kLfos + 36 * uint32_t(track))[5] = 1;   // the OS's trig flag (0x20CE1C)
}

namespace {
inline uint32_t be32(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }
inline void putBe32(uint8_t* p, uint32_t v) { p[0] = uint8_t(v >> 24); p[1] = uint8_t(v >> 16); p[2] = uint8_t(v >> 8); p[3] = uint8_t(v); }
inline uint32_t be16(const uint8_t* p) { return (uint32_t(p[0]) << 8) | p[1]; }
inline void putBe16(uint8_t* p, uint32_t v) { p[0] = uint8_t(v >> 8); p[1] = uint8_t(v); }
constexpr uint32_t kLfoSaved = 0x26545A;      // MainOS RAM: the 16 words the LFOs' destinations held (put back after)
constexpr uint32_t kTickScratch = 0x1001D2C;  // SRAM: where the OS's routine parks its registers meanwhile (48 bytes)
}

// MainOS 0x262592 / 0x2625D4: two raw words at a time, cur = (3 cur + (target << 7)) / 4, as one 32-bit sum (the
// lower word's carry goes into the upper one's, as it does there)
void ControlCpu::slewLongs(uint32_t liveAddr, uint32_t targetAddr, int longs)
{
    uint8_t* live = sram(liveAddr);
    const uint8_t* target = sram(targetAddr);
    for (int i = 0; i < longs; ++i, live += 4, target += 2) {
        const uint32_t cur = be32(live);
        const uint32_t v = ((((uint32_t(target[0]) << 16) | target[1]) << 7) + cur * 3u) >> 2;
        putBe32(live, v & 0x3FFF3FFFu);
    }
}

// MainOS 0x262626: each LFO's part goes onto its destination's base word, one LFO after the other (so an LFO on
// another's depth or mix acts on it), the 16 x 24 words are copied to the live ones, and the base words are put back
bool ControlCpu::applyLfosNative()
{
    const uint8_t* lfos = sram(kLfos);
    for (int t = 0; t < 16; ++t)
        if (lfos[36 * t] > 15 || lfos[36 * t + 1] > 23) return false;
    uint8_t* base = sram(kBase);
    uint8_t* saved = m_ram.data() + kLfoSaved;
    for (int t = 0; t < 16; ++t) {
        const uint8_t* l = lfos + 36 * t;
        const int index = 24 * l[0] + l[1];
        const uint32_t mix = be16(base + 48 * t + 46), depth = be16(base + 48 * t + 44);   // the track's own LFO MIX, DEP
        int32_t v = int32_t((0x3F80u - mix) * be32(l + 0x10) - mix * be32(l + 0x14));     // the two shapes, blended
        v >>= 14;
        const uint32_t was = be16(base + 2 * index);
        putBe16(saved + 2 * t, was);
        v = int32_t(uint32_t(v) * depth);
        v >>= 14;
        v += int32_t(was);
        if (v > 0x3FFF) v = 0x3FFF;
        if (v < 0) v = 0;
        putBe16(base + 2 * index, uint32_t(v));
    }
    std::memcpy(sram(kLive), base, 16 * 48);
    for (int t = 15; t >= 0; --t) {
        const uint8_t* l = lfos + 36 * t;
        std::memcpy(base + 2 * (24 * l[0] + l[1]), saved + 2 * t, 2);
    }
    return true;
}

// ---- the LFOs' phases and shapes (MainOS 0x26237C) -----------------------------------------------------------
// Per track t, the kit's LFO struct at kLfos + 36 t: +0 dest track, +1 dest param, +2 shape 1, +3 shape 2, +4 type
// (bit 0 TRIG restarts the phase, bit 1 HOLD keeps the last value until a trig), +5 the trig flag, +6/+7 RND's last
// step per shape, +8/+C each shape's value, +10/+14 the values the LFO sum uses (copied from +8/+C), +18/+1C RND's
// two-term sum, +20 the phase (0..0x7FFF). The OS updates every LFO every 4th block.
namespace {
constexpr uint32_t kLfoIncScratch = 0x265456;   // MainOS RAM: the OS keeps the phase increment here
inline int32_t mul32(int32_t a, int32_t b) { return int32_t(uint32_t(int64_t(a) * int64_t(b))); }
int32_t sineOf(uint32_t phase)
{
    static const auto table = [] {
        std::array<int16_t, 1024> t{};
        for (int i = 0; i < 1024; ++i) t[size_t(i)] = int16_t(std::lround(std::sin(6.283185307179586 * i / 1024.0) * 16384.0 * 0.99994));
        return t;
    }();
    return table[(phase >> 5) & 1023];
}
}

bool ControlCpu::lfosNeedNative() const
{
    for (int t = 0; t < 16; ++t) {
        const uint8_t* l = sram(kLfos + 36 * uint32_t(t));
        if (m_lfoDiv[t] != 0 || (l[2] >= 6 && l[2] < kLfoShapes) || (l[3] >= 6 && l[3] < kLfoShapes)) return true;
    }
    return false;
}

void ControlCpu::updateLfosNative()
{
    const int32_t rate = int32_t(m_tempo);   // the tempo (BPM x 24), which the OS reads at 0x100150C
    for (int t = 0; t < 16; ++t) {
        uint8_t* l = sram(kLfos + 36 * uint32_t(t));
        // the increment, from the track's LFO speed word (0x26239A..0x262408)
        const int32_t spd = int32_t(be16(sram(kLive) + 48 * t + 42));
        int32_t inc;
        if (spd <= 0x1FFF) {
            inc = (mul32((spd << 4) + 0x10, rate) + 0x3C8FE) / 0x791FD;
        } else {
            int32_t v = mul32(spd, spd) >> 13;
            v = mul32(v, spd);
            if (v < 0) v += 0x1FFFF;
            v >>= 17;
            v = mul32(v, spd) >> 10;
            inc = mul32(v, rate) / 0x4099;
        }
        if (m_lfoDiv[t] > 0) {   // a slower LFO: whole steps of inc / 2^div, the remainder carried
            m_lfoAcc[t] += uint32_t(inc);
            inc = int32_t(m_lfoAcc[t] >> m_lfoDiv[t]);
            m_lfoAcc[t] &= (1u << m_lfoDiv[t]) - 1u;
        }
        putBe32(m_ram.data() + kLfoIncScratch, uint32_t(inc));
        putBe32(l + 0x20, (be32(l + 0x20) + uint32_t(inc)) & 0x7FFF);
        // 0x204C94: a trig on a TRIG-type LFO restarts its phase; each shape is evaluated; the values are taken
        // unless the LFO HOLDs and was not trigged
        const bool trig = l[5] != 0;
        if ((l[4] & 1) && trig) putBe32(l + 0x20, 0);
        const int32_t phase = int32_t(be32(l + 0x20));
        for (int w = 0; w < 2; ++w) {
            const int shape = l[2 + w];
            uint8_t* out = l + 8 + 4 * w;
            switch (shape) {
            case 0:   // TRI 0x204D78
                putBe32(out, uint32_t(phase <= 0x1FFF ? 2 * phase : phase <= 0x5FFF ? 0x8000 - 2 * phase : 2 * phase - 0x10000));
                break;
            case 1:   // SAW 0x204E0A (falling)
                putBe32(out, uint32_t((phase <= 0x3FFF ? 0x4000 : 0xC000) - 2 * phase));
                break;
            case 2:   // SQR 0x204E7A
                putBe32(out, uint32_t(phase <= 0x3FFF ? 0x4000 : -0x4000));
                break;
            case 3: case 4:   // LIN / EXP 0x204EDA / 0x204F06: full on a trig, decaying after (below)
                if (trig) putBe32(out, 0x4000);
                break;
            case 5: {   // RND 0x204F32: a new value from the two-term sum on each eighth of the cycle (or a trig)
                const int32_t step = phase >> 12;
                bool next = false;
                if ((l[4] & 1) && trig) { l[6 + w] = uint8_t(step); next = true; }
                else if (int8_t(l[6 + w]) != int8_t(step)) { l[6 + w] = uint8_t(step); next = true; }
                if (next) {
                    const uint32_t s = be32(l + 0x18) + be32(l + 0x1C);
                    putBe32(out, uint32_t(int32_t(s & 0x3FFF) - 0x2000));
                    putBe32(l + 0x1C, be32(l + 0x18));
                    putBe32(l + 0x18, s);
                }
                break;
            }
            case 6: case 7:   // REV-LIN / REV-EXP: LIN / EXP upside down, rising from 0 on a trig to full
                if (trig) m_lfoEnv[t][w] = 0x4000;
                putBe32(out, uint32_t(0x4000 - m_lfoEnv[t][w]));
                break;
            case 8:   // SINE, in phase with TRI
                putBe32(out, uint32_t(sineOf(uint32_t(phase))));
                break;
            case 9:   // STEP: a rising staircase of eight steps
                putBe32(out, uint32_t(-0x4000 + (phase >> 12) * 0x8000 / 7));
                break;
            case 10: {   // NOTCH: full, but for a V down to the bottom in the first eighth of the cycle
                const int32_t d = phase < 0x1000 ? -0x4000 + std::abs(phase - 0x800) * 16 : 0x4000;
                putBe32(out, uint32_t(d));
                break;
            }
            default:   // as the OS: past its table, the value stays
                break;
            }
        }
        if (trig) { std::memcpy(l + 0x10, l + 8, 8); l[5] = 0; }
        else if (!(l[4] & 2)) std::memcpy(l + 0x10, l + 8, 8);
        // the envelopes decay (0x26242C..0x2624BA)
        for (int w = 0; w < 2; ++w) {
            const int shape = l[2 + w];
            auto decay = [&](int32_t v, bool exp) {
                if (v == 0) return v;
                v = exp ? mul32(0x8000 - (inc >> 1), v) >> 15 : v - (inc >> 3);
                return v < 0 ? 0 : v;
            };
            if (shape == 3 || shape == 4) putBe32(l + 8 + 4 * w, uint32_t(decay(int32_t(be32(l + 8 + 4 * w)), shape == 4)));
            if (shape == 6 || shape == 7) m_lfoEnv[t][w] = decay(m_lfoEnv[t][w], shape == 7);
        }
    }
}

bool ControlCpu::tickRoutines(bool native)
{
    bool ok = true;
    if (native) {
        slewLongs(kBase, kTargets, 192);
        if (!applyLfosNative()) { std::lock_guard<std::mutex> lock(g_cpuLock); ok = call(kFnApplyLfos); }
        slewLongs(kLevelLive, kLevelTargets, 24);
        return ok;
    }
    std::lock_guard<std::mutex> lock(g_cpuLock);
    ok = call(kFnSlewParams) && ok; m_tickCycles[1] = m_lastCycles;
    ok = call(kFnApplyLfos) && ok; m_tickCycles[2] = m_lastCycles;
    ok = call(kFnSlewLevels) && ok; m_tickCycles[3] = m_lastCycles;
    return ok;
}

bool ControlCpu::tick(bool lfoUpdate)
{
    bool ok = true;
    if (lfoUpdate) {
        if (m_verifyTick) {   // the OS's update and this one from the same state: the same LFO structs and increment
            const std::vector<uint8_t> before(sram(kLfos), sram(kLfos) + 16 * 36);
            uint8_t inc[4]; std::memcpy(inc, m_ram.data() + kLfoIncScratch, 4);
            { std::lock_guard<std::mutex> lock(g_cpuLock); ok = call(kFnLfoUpdate); }
            const std::vector<uint8_t> os(sram(kLfos), sram(kLfos) + 16 * 36);
            uint8_t osInc[4]; std::memcpy(osInc, m_ram.data() + kLfoIncScratch, 4);
            std::memcpy(sram(kLfos), before.data(), before.size());
            std::memcpy(m_ram.data() + kLfoIncScratch, inc, 4);
            updateLfosNative();
            if (!lfosNeedNative() && (std::memcmp(os.data(), sram(kLfos), os.size()) != 0 || std::memcmp(osInc, m_ram.data() + kLfoIncScratch, 4) != 0))
                ++m_tickMismatches;
        } else if (m_interpretTick && !lfosNeedNative()) {
            std::lock_guard<std::mutex> lock(g_cpuLock); ok = call(kFnLfoUpdate); m_tickCycles[0] = m_lastCycles;
        } else {
            updateLfosNative();
        }
    }
    if (m_verifyTick) {   // both ways from the same state: the same SRAM (but the OS routine's register scratch) and saved words
        const std::vector<uint8_t> before(sram(kSramBase), sram(kSramBase) + kSramSize);
        ok = tickRoutines(false) && ok;
        std::vector<uint8_t> interpreted(sram(kSramBase), sram(kSramBase) + kSramSize);
        uint8_t savedWords[32];
        std::memcpy(savedWords, m_ram.data() + kLfoSaved, 32);
        std::memcpy(sram(kSramBase), before.data(), kSramSize);
        ok = tickRoutines(true) && ok;
        std::memset(interpreted.data() + (kTickScratch - kSramBase), 0, 48);
        std::vector<uint8_t> native(sram(kSramBase), sram(kSramBase) + kSramSize);
        std::memset(native.data() + (kTickScratch - kSramBase), 0, 48);
        if (interpreted != native || std::memcmp(savedWords, m_ram.data() + kLfoSaved, 32) != 0) ++m_tickMismatches;
    } else {
        ok = tickRoutines(!m_interpretTick) && ok;
    }
    if (!ok) m_error = "control tick did not finish";
    return ok;
}

void ControlCpu::jumpParam(int track, int k, uint8_t value)
{
    if (track < 0 || track >= 16 || k < 0 || k >= 24) return;
    const uint32_t i = uint32_t(24 * track + k);
    const uint16_t raw = uint16_t((value & 0x7F) << 7);
    sram(kTargets)[i] = uint8_t(value & 0x7F);
    for (uint32_t base : {kBase, kLive}) { uint8_t* p = sram(base + 2 * i); p[0] = uint8_t(raw >> 8); p[1] = uint8_t(raw); }
}

uint16_t ControlCpu::liveParam(int track, int k) const
{
    const uint8_t* p = sram(kLive + 2 * uint32_t(24 * track + k));
    return uint16_t((p[0] << 8) | p[1]);
}

uint16_t ControlCpu::baseParam(int track, int k) const
{
    const uint8_t* p = sram(kBase + 2 * uint32_t(24 * track + k));
    return uint16_t((p[0] << 8) | p[1]);
}

uint16_t ControlCpu::liveLevel(int track) const
{
    const uint8_t* p = sram(kLevelLive + 2 * uint32_t(track));
    return uint16_t((p[0] << 8) | p[1]);
}

void ControlCpu::setLiveLevel(int index, uint16_t raw)
{
    if (index < 0 || index >= 48) return;
    uint8_t* p = sram(kLevelLive + 2 * uint32_t(index));
    p[0] = uint8_t(raw >> 8); p[1] = uint8_t(raw);
}

void ControlCpu::setLevelTarget(int index, uint8_t value)
{
    if (index >= 0 && index < 48) sram(kLevelTargets)[index] = value;
}

ControlCpu::~ControlCpu() = default;

int ControlCpu::convertInPlace(uint32_t handler, uint32_t slot0, const std::array<uint16_t, 8>& raw, std::array<uint32_t, kMaxPacket>& buffer)
{
    if (handler < kMainOsBase || handler >= kReturnPc) return 0;
    std::lock_guard<std::mutex> lock(g_cpuLock);
    g_ram = &m_ram;
    g_tempo = m_tempo;
    auto put16 = [&](uint32_t a, uint16_t v) { m_ram[a] = uint8_t(v >> 8); m_ram[a + 1] = uint8_t(v); };
    auto put32 = [&](uint32_t a, uint32_t v) { for (int k = 0; k < 4; ++k) m_ram[a + uint32_t(k)] = uint8_t(v >> (8 * (3 - k))); };
    auto get32 = [&](uint32_t a) { return (uint32_t(m_ram[a]) << 24) | (uint32_t(m_ram[a + 1]) << 16) | (uint32_t(m_ram[a + 2]) << 8) | m_ram[a + 3]; };
    for (int k = 0; k < 8; ++k) put16(kRawAddr + 2 * uint32_t(k), raw[size_t(k)]);
    for (int k = 0; k < kMaxPacket; ++k) put32(kPacketAddr + 4 * uint32_t(k), buffer[size_t(k)]);
    put32(kPacketAddr, slot0);
    const uint32_t sp = kStackTop - 12;
    put32(sp, kReturnPc);
    put32(sp + 4, kPacketAddr);
    put32(sp + 8, kRawAddr);
    ensureCpu();
    m68k_pulse_reset();
    m68k_set_reg(M68K_REG_SP, sp);
    m68k_set_reg(M68K_REG_PC, handler);
    g_returned = false;
    int cycles = 0;
    while (!g_returned && cycles < kMaxCycles) cycles += m68k_execute(10000);
    g_ram = nullptr;
    if (!g_returned) { m_error = "handler did not return"; return 0; }
    for (int k = 0; k < kMaxPacket; ++k) buffer[size_t(k)] = get32(kPacketAddr + 4 * uint32_t(k));
    return int(m68k_get_reg(nullptr, M68K_REG_D0));
}

int ControlCpu::convert(uint32_t handler, bool trig, const std::array<uint16_t, 8>& raw, std::array<uint32_t, kMaxPacket>& packet)
{
    if (handler < kMainOsBase || handler >= kReturnPc) return 0;
    std::lock_guard<std::mutex> lock(g_cpuLock);
    g_ram = &m_ram;
    g_tempo = m_tempo;
    auto put16 = [&](uint32_t a, uint16_t v) { m_ram[a] = uint8_t(v >> 8); m_ram[a + 1] = uint8_t(v); };
    auto put32 = [&](uint32_t a, uint32_t v) { for (int k = 0; k < 4; ++k) m_ram[a + uint32_t(k)] = uint8_t(v >> (8 * (3 - k))); };
    auto get32 = [&](uint32_t a) { return (uint32_t(m_ram[a]) << 24) | (uint32_t(m_ram[a + 1]) << 16) | (uint32_t(m_ram[a + 2]) << 8) | m_ram[a + 3]; };
    for (int k = 0; k < 8; ++k) put16(kRawAddr + 2 * uint32_t(k), raw[size_t(k)]);
    for (int k = 0; k < kMaxPacket; ++k) put32(kPacketAddr + 4 * uint32_t(k), 0);
    put32(kPacketAddr, trig ? 1u : 0u);
    // C call frame: return address, packet, raw
    const uint32_t sp = kStackTop - 12;
    put32(sp, kReturnPc);
    put32(sp + 4, kPacketAddr);
    put32(sp + 8, kRawAddr);

    ensureCpu();
    m68k_pulse_reset();   // SSP/PC from our vectors; supervisor mode
    m68k_set_reg(M68K_REG_SP, sp);
    m68k_set_reg(M68K_REG_PC, handler);
    g_returned = false;
    int cycles = 0;
    while (!g_returned && cycles < kMaxCycles) cycles += m68k_execute(10000);
    g_ram = nullptr;
    m_lastPc = m68k_get_reg(nullptr, M68K_REG_PC);
    if (!g_returned) { m_error = "handler did not return"; return 0; }
    const int n = int(m68k_get_reg(nullptr, M68K_REG_D0));
    if (n == 0) { m_error = ""; return 0; }   // nothing to send this tick
    if (n < 1 || n > kMaxPacket) { m_error = "bad packet word count"; m_lastPc = uint32_t(n); return 0; }
    m_error = "";
    for (int k = 0; k < n; ++k) packet[size_t(k)] = get32(kPacketAddr + 4 * uint32_t(k)) & 0xFFFFFF;
    return n;
}

} // namespace mnm::md
