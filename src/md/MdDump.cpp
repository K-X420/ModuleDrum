#include "MdDump.h"
#include <algorithm>
#include <array>
#include <cstring>

namespace mnm::mddump {

namespace {

constexpr size_t kHeader = 10;   // F0 00 20 3C 02 00 id version revision position
constexpr uint8_t kDevice = 0x02;

bool isMdHeader(const uint8_t* m, size_t n)
{
    return n >= kHeader + 5 && m[0] == 0xF0 && m[1] == 0x00 && m[2] == 0x20 && m[3] == 0x3C && m[4] == kDevice && m[n - 1] == 0xF7;
}

bool checksumOk(const uint8_t* m, size_t n)
{
    unsigned sum = 0;
    for (size_t i = 9; i < n - 5; ++i) sum += m[i];
    sum &= 0x3FFF;
    const unsigned len = unsigned(n - 10);
    return m[n - 5] == ((sum >> 7) & 0x7F) && m[n - 4] == (sum & 0x7F) && m[n - 3] == ((len >> 7) & 0x7F) && m[n - 2] == (len & 0x7F);
}

// Reads the body's sections in order
class Reader {
public:
    Reader(const uint8_t* m, size_t n) : m_m(m), m_pos(kHeader), m_end(n - 5) {}
    void raw(uint8_t* out, size_t len)
    {
        if (!m_ok || m_pos + len > m_end) { m_ok = false; return; }
        std::memcpy(out, m_m + m_pos, len);
        m_pos += len;
    }
    void packed(uint8_t* out, size_t len)
    {
        for (size_t i = 0; i < len && m_ok;) {
            const size_t g = std::min<size_t>(7, len - i);
            if (m_pos + 1 + g > m_end) { m_ok = false; return; }
            const uint8_t msb = m_m[m_pos++];
            for (size_t j = 0; j < g; ++j) out[i + j] = uint8_t(m_m[m_pos++] | ((msb << (j + 1)) & 0x80));
            i += g;
        }
    }
    size_t remaining() const { return m_end - m_pos; }
    bool ok() const { return m_ok; }
    bool done() const { return m_ok && m_pos == m_end; }
private:
    const uint8_t* m_m;
    size_t m_pos, m_end;
    bool m_ok = true;
};

class Writer {
public:
    Writer(uint8_t id, uint8_t version, uint8_t revision, int position)
        : m_v{0xF0, 0x00, 0x20, 0x3C, kDevice, 0x00, id, version, revision, uint8_t(position & 0x7F)} {}
    void raw(const uint8_t* in, size_t len) { for (size_t i = 0; i < len; ++i) m_v.push_back(in[i] & 0x7F); }
    void packed(const uint8_t* in, size_t len)
    {
        for (size_t i = 0; i < len; i += 7) {
            const size_t g = std::min<size_t>(7, len - i);
            uint8_t msb = 0;
            for (size_t j = 0; j < g; ++j) msb |= uint8_t((in[i + j] >> 7) << (6 - j));
            m_v.push_back(msb);
            for (size_t j = 0; j < g; ++j) m_v.push_back(in[i + j] & 0x7F);
        }
    }
    std::vector<uint8_t> finish()
    {
        unsigned sum = 0;
        for (size_t i = 9; i < m_v.size(); ++i) sum += m_v[i];
        sum &= 0x3FFF;
        const unsigned len = unsigned(m_v.size() + 5 - 10);
        m_v.push_back(uint8_t((sum >> 7) & 0x7F)); m_v.push_back(uint8_t(sum & 0x7F));
        m_v.push_back(uint8_t((len >> 7) & 0x7F)); m_v.push_back(uint8_t(len & 0x7F));
        m_v.push_back(0xF7);
        return std::move(m_v);
    }
private:
    std::vector<uint8_t> m_v;
};

uint32_t be32(const uint8_t* p) { return uint32_t(p[0]) << 24 | uint32_t(p[1]) << 16 | uint32_t(p[2]) << 8 | p[3]; }
void putBe32(uint8_t* p, uint32_t v) { p[0] = uint8_t(v >> 24); p[1] = uint8_t(v >> 16); p[2] = uint8_t(v >> 8); p[3] = uint8_t(v); }

std::string printable(const uint8_t* raw, size_t n)
{
    std::string s;
    for (size_t i = 0; i < n && raw[i]; ++i) if (raw[i] >= 32 && raw[i] < 127) s += char(raw[i]);
    while (!s.empty() && s.back() == ' ') s.pop_back();
    return s;
}

// Pattern sections
constexpr size_t kLockRowBytes = 32, kLockRows = 64;
constexpr size_t kPatExtended = 16 * 4 + 3 * 4 + kLockRows * kLockRowBytes + 48 * 4;   // 2316

} // namespace

bool Kit::isEmptySlot() const
{
    if (!name.empty()) return false;
    for (auto m : models) if ((m & 0xFF) != 0) return false;
    return true;
}

int Pattern::trigCount(int track) const
{
    int n = 0;
    for (int s = 0; s < length && s < 64; ++s) n += int((trigs[track] >> s) & 1);
    return n;
}

bool Pattern::empty() const
{
    for (int t = 0; t < kTracks; ++t) if (trigCount(t) > 0) return false;
    return true;
}

int Pattern::lockRow(int track, int param) const
{
    if (!((lockMasks[track] >> param) & 1)) return -1;
    int row = 0;
    for (int t = 0; t < kTracks; ++t)
        for (int p = 0; p < 24; ++p) {
            if (t == track && p == param) return row < int(kLockRows) ? row : -1;
            if ((lockMasks[t] >> p) & 1) ++row;
        }
    return -1;
}

bool Pattern::setLock(int track, int param, int step, int value)
{
    if (track < 0 || track >= kTracks || param < 0 || param >= 24 || step < 0 || step >= 64) return false;
    int row = 0;   // the row it has or would have: the locked (track, param) pairs before it
    for (int t = 0; t < kTracks; ++t)
        for (int q = 0; q < 24; ++q)
            if ((t < track || (t == track && q < param)) && ((lockMasks[t] >> q) & 1)) ++row;
    if (!((lockMasks[track] >> param) & 1)) {
        int used = 0;
        for (int t = 0; t < kTracks; ++t) for (int q = 0; q < 24; ++q) used += int((lockMasks[t] >> q) & 1);
        if (used >= int(kLockRows)) return false;
        for (int r = int(kLockRows) - 1; r > row; --r) std::memcpy(locks[r], locks[r - 1], 64);
        std::memset(locks[row], 0xFF, 64);
        lockMasks[track] |= 1u << param;
        numLockedRows = uint8_t(used + 1);
    }
    locks[row][step] = uint8_t(std::clamp(value, 0, 127));
    return true;
}

void Pattern::clearLock(int track, int param, int step)
{
    const int row = lockRow(track, param);
    if (row < 0 || step < 0 || step >= 64) return;
    locks[row][step] = 0xFF;
    for (int s = 0; s < 64; ++s) if (locks[row][s] <= 127) return;
    for (int r = row; r < int(kLockRows) - 1; ++r) std::memcpy(locks[r], locks[r + 1], 64);   // the row is empty: drop it
    std::memset(locks[kLockRows - 1], 0xFF, 64);
    lockMasks[track] &= ~(1u << param);
    if (numLockedRows > 0) --numLockedRows;
}

void Pattern::clearStepLocks(int track, int step)
{
    for (int q = 0; q < 24; ++q) clearLock(track, q, step);
}

bool Pattern::hasExtras() const
{
    for (int t = 0; t < kTracks; ++t)
        for (int s = 0; s < 64; ++s) if (cond[t][s] || micro[t][s] || retrig[t][s]) return true;
    for (int t = 0; t < kTracks; ++t) if (trackLen[t]) return true;
    return hasNewExtras() || hasThirdExtras();
}

bool Pattern::hasNewExtras() const
{
    for (int t = 0; t < kTracks; ++t) {
        if (lockTrigs[t] || trackSpeed[t] || euclid[t].pulses1) return true;
        for (int s = 0; s < 64; ++s) if (retrigFade[t][s]) return true;
    }
    return false;
}

bool Pattern::hasSoundLocks() const
{
    for (int t = 0; t < kTracks; ++t)
        for (int s = 0; s < 64; ++s) if (soundLock[t][s]) return true;
    return false;
}

bool Pattern::hasThirdExtras() const
{
    if (wrapAfter || chainAfter || hasSoundLocks()) return true;
    for (int t = 0; t < kTracks; ++t) {
        if (trackCond[t] || trackDir[t]) return true;
        for (int s = 0; s < 64; ++s) if (condMode[t][s]) return true;
    }
    return false;
}

void Pattern::swapTracks(int a, int b)
{
    if (a == b || a < 0 || b < 0 || a >= kTracks || b >= kTracks) return;
    // the locks: taken off both tracks, then put back on the other one (the rows keep their track order)
    std::vector<std::array<int, 3>> la, lb;   // param, step, value
    for (int q = 0; q < 24; ++q)
        for (int s = 0; s < 64; ++s) {
            if (const int r = lockRow(a, q); r >= 0 && locks[r][s] <= 127) la.push_back({q, s, locks[r][s]});
            if (const int r = lockRow(b, q); r >= 0 && locks[r][s] <= 127) lb.push_back({q, s, locks[r][s]});
        }
    for (int q = 0; q < 24; ++q)
        for (int s = 0; s < 64; ++s) { clearLock(a, q, s); clearLock(b, q, s); }
    for (const auto& l : la) setLock(b, l[0], l[1], l[2]);
    for (const auto& l : lb) setLock(a, l[0], l[1], l[2]);
    std::swap(trigs[a], trigs[b]);
    std::swap(accentPerTrack[a], accentPerTrack[b]); std::swap(slidePerTrack[a], slidePerTrack[b]); std::swap(swingPerTrack[a], swingPerTrack[b]);
    auto swapRow = [&](auto& arr) { for (int s = 0; s < 64; ++s) std::swap(arr[a][s], arr[b][s]); };
    swapRow(cond); swapRow(micro); swapRow(retrig); swapRow(retrigFade); swapRow(soundLock); swapRow(condMode);
    std::swap(lockTrigs[a], lockTrigs[b]);
    std::swap(trackLen[a], trackLen[b]); std::swap(trackSpeed[a], trackSpeed[b]); std::swap(trackDir[a], trackDir[b]);
    std::swap(euclid[a], euclid[b]); std::swap(trackCond[a], trackCond[b]);
}

const char* condModeName(int mode)
{
    static const char* const n[3] = {"BOTH", "TRIG", "LOCKS"};
    return n[mode >= 0 && mode < 3 ? mode : 0];
}

std::string wrapName(int v)
{
    if (v == 0) return "OFF";
    if (v == kWrapLongest) return "LONG";
    if (v == kWrapShortest) return "SHORT";
    return std::to_string(v - 1);
}

std::string chainName(int v)
{
    if (v == 0) return "PTN";
    if (v == kWrapLongest) return "LONG";
    if (v == kWrapShortest) return "SHORT";
    return std::to_string(v - 1);
}

void Pattern::clearStepExtras(int track, int step)
{
    if (track < 0 || track >= kTracks || step < 0 || step >= 64) return;
    cond[track][step] = 0; micro[track][step] = 0; retrig[track][step] = 0; retrigFade[track][step] = 0; soundLock[track][step] = 0;
    condMode[track][step] = 0;
}

namespace {
constexpr int kProbabilities[21] = {1, 2, 4, 6, 9, 13, 19, 25, 33, 41, 50, 59, 67, 75, 81, 87, 91, 94, 96, 98, 99};
}

int conditionPercent(int c) { return c >= 1 && c <= 21 ? kProbabilities[c - 1] : -1; }

bool conditionRatio(int c, int& a, int& b)
{
    if (c < kCondRatio || c >= kCondAlways) return false;
    int i = c - kCondRatio;
    for (b = 2; b <= 8; ++b) { if (i < b) { a = i + 1; return true; } i -= b; }
    return false;
}

std::string conditionName(int c)
{
    static const char* const named[8] = {"FILL", "!FILL", "PRE", "!PRE", "NEI", "!NEI", "1ST", "!1ST"};
    if (c == kCondAlways) return "ALWAYS";
    if (const int p = conditionPercent(c); p > 0) return std::to_string(p) + "%";
    if (c >= kCondFill && c < kCondRatio) return named[c - kCondFill];
    int a = 0, b = 0;
    if (conditionRatio(c, a, b)) return std::to_string(a) + ":" + std::to_string(b);
    return {};
}

int retrigHits(uint8_t r)
{
    static const int hits[8] = {0, 2, 3, 4, 6, 8, 12, 16};
    return hits[retrigRate(r)];
}

std::string retrigName(uint8_t r)
{
    const int h = retrigHits(r);
    if (h == 0) return {};
    std::string s = "1/" + std::to_string(16 * h);
    if (retrigSteps(r) > 1) s += "x" + std::to_string(retrigSteps(r));
    return s;
}

double retrigGain(int fade, int h, int n)
{
    if (fade == 0 || n < 2) return 1.0;
    const double x = double(std::clamp(h, 0, n - 1)) / double(n - 1), f = std::clamp(fade, -63, 63) / 63.0;
    return f < 0 ? 1.0 + f * x : 1.0 - f * (1.0 - x);   // fading out: down to 1 + f at the last hit; in: from 1 - f
}

std::string trackSpeedName(int code)
{
    static const char* const names[kTrackSpeeds] = {"1X", "2X", "3/2X", "3/4X", "1/2X", "1/4X", "1/8X"};
    return names[code >= 0 && code < kTrackSpeeds ? code : 0];
}

uint64_t euclidSteps(const Pattern::Euclid& e, int len)
{
    len = std::clamp(len, 1, 64);
    const int pages = (len + 15) / 16;
    auto gen = [&](int pulses, int rot) {
        const int hits = std::min(len, pulses * pages);
        uint64_t m = 0;
        if (hits <= 0) return m;
        for (int i = 0; i < len; ++i)
            if ((i * hits) % len < hits) m |= 1ull << ((i + rot) % len);
        return m;
    };
    const uint64_t a = gen(e.pulses1, e.rot1 % len), b = gen(e.pulses2, e.rot2 % len);
    if (!e.pulses2) return a;
    switch (e.op) {
        case 1: return a & b;
        case 2: return a ^ b;
        case 3: return a & ~b;
        default: return a | b;
    }
}

const char* euclidOpName(int op)
{
    static const char* const names[4] = {"OR", "AND", "XOR", "1-2"};
    return names[op & 3];
}

namespace {
void setBit(uint64_t& m, int s, bool on) { if (on) m |= 1ull << s; else m &= ~(1ull << s); }
bool getBit(uint64_t m, int s) { return (m >> s) & 1; }
}

void Pattern::copySteps(const Pattern& src, int from, int to, int count, int track, int dstTrack)
{
    const bool all = track < 0;
    for (int i = 0; i < count; ++i) {
        const int s = from + i, d = to + i;
        if (s < 0 || s >= 64 || d < 0 || d >= 64) continue;
        if (all) {
            setBit(accent, d, getBit(src.accent, s)); setBit(slide, d, getBit(src.slide, s)); setBit(swing, d, getBit(src.swing, s));
        }
        for (int t = all ? 0 : track; t < (all ? kTracks : track + 1); ++t) {
            const int dt = all ? t : dstTrack;
            if (dt < 0 || dt >= kTracks) continue;
            setBit(trigs[dt], d, getBit(src.trigs[t], s));
            setBit(accentPerTrack[dt], d, getBit(src.accentPerTrack[t], s));
            setBit(slidePerTrack[dt], d, getBit(src.slidePerTrack[t], s));
            setBit(swingPerTrack[dt], d, getBit(src.swingPerTrack[t], s));
            for (int q = 0; q < 24; ++q) {
                const int row = src.lockRow(t, q);
                const int v = row >= 0 ? src.locks[row][s] : 0xFF;
                if (v <= 127) setLock(dt, q, d, v); else clearLock(dt, q, d);
            }
            cond[dt][d] = src.cond[t][s]; micro[dt][d] = src.micro[t][s]; retrig[dt][d] = src.retrig[t][s];
            retrigFade[dt][d] = src.retrigFade[t][s];
            soundLock[dt][d] = src.soundLock[t][s];
            condMode[dt][d] = src.condMode[t][s];
            setBit(lockTrigs[dt], d, getBit(src.lockTrigs[t], s));
        }
    }
}

void Pattern::shortFormSwing()
{
    auto upper = [](uint64_t& m) {
        int n = 0;
        for (int s = 17; s < 32; s += 2) n += int((m >> s) & 1);
        m = (m & 0xFFFFFFFFull) | (n >= 4 ? 0xAAAAAAAAull << 32 : 0ull);
    };
    upper(swing);
    for (auto& m : swingPerTrack) upper(m);
}

void Pattern::clearSteps(int from, int count, int track)
{
    const bool all = track < 0;
    for (int i = 0; i < count; ++i) {
        const int s = from + i;
        if (s < 0 || s >= 64) continue;
        if (all) { setBit(accent, s, false); setBit(slide, s, false); setBit(swing, s, s & 1); }   // (a cleared step swings as a new pattern's does: else SWING would do nothing there)
        for (int t = all ? 0 : track; t < (all ? kTracks : track + 1); ++t) {
            if (t < 0 || t >= kTracks) continue;
            setBit(trigs[t], s, false);
            setBit(lockTrigs[t], s, false);
            setBit(accentPerTrack[t], s, false); setBit(slidePerTrack[t], s, false); setBit(swingPerTrack[t], s, s & 1);
            clearStepLocks(t, s);
            clearStepExtras(t, s);
        }
    }
}

bool decodeGlobal(const uint8_t* msg, size_t n, Global& g)
{
    if (n < 10 + 16 + 147 + 19 + 5 || msg[6] != kGlobalId || !checksumOk(msg, n)) return false;
    g.position = msg[9];
    for (int t = 0; t < kTracks; ++t) g.routing[t] = msg[10 + t];
    size_t i = 26;
    int got = 0;
    while (got < 128 && i < n) {   // 7-bit packed: a byte of top bits, then up to 7
        const uint8_t hi = msg[i++];
        for (int j = 0; j < 7 && got < 128 && i < n; ++j) g.keyMap[got++] = uint8_t(msg[i++] | ((hi & (0x40 >> j)) ? 0x80 : 0));
    }
    if (got < 128 || i + 19 > n - 5) return false;
    const uint8_t* r = msg + i;
    g.baseChannel = r[0];
    g.tempo = (r[2] << 7) | r[3];
    g.extendedMode = r[4] != 0;
    g.flags = r[5];
    g.localOn = r[6] != 0;
    for (int i = 0; i < 2; ++i) {   // r[7..16]: each setting as an A, B pair
        g.inputTrack[i] = r[7 + i]; g.inputGate[i] = r[9 + i]; g.inputSense[i] = r[11 + i];
        g.inputMin[i] = r[13 + i]; g.inputMax[i] = r[15 + i];
    }
    g.programChange = r[17];
    g.trigMode = r[18];
    return true;
}

std::string patternSlotName(int position)
{
    if (position < 0 || position > 127) return "?";
    const char bank = char('A' + position / 16);
    const int n = position % 16 + 1;
    return std::string(1, bank) + (n < 10 ? "0" : "") + std::to_string(n);
}

// ---------------------------------------------------------------------------------------------- kit

bool decodeKit(const uint8_t* msg, size_t n, Kit& kit)
{
    if (!isMdHeader(msg, n) || msg[6] != kKitId || !checksumOk(msg, n)) return false;
    if (msg[7] < 1 || msg[7] > 4) return false;   // stock kits only (MDX / SPS-X layouts differ)
    Kit k;
    k.version = msg[7]; k.revision = msg[8]; k.position = msg[9];
    Reader r(msg, n);
    uint8_t head[16 + kTracks * 24 + kTracks];
    r.raw(head, sizeof(head));
    std::memcpy(k.nameRaw, head, 16);
    std::memcpy(k.params, head + 16, sizeof(k.params));
    std::memcpy(k.levels, head + 16 + sizeof(k.params), kTracks);
    uint8_t models[kTracks * 4];
    r.packed(models, sizeof(models));
    for (int t = 0; t < kTracks; ++t) k.models[t] = be32(models + 4 * t);
    r.packed(&k.lfos[0][0], sizeof(k.lfos));
    uint8_t fx[32];
    r.raw(fx, sizeof(fx));
    std::memcpy(k.reverb, fx, 8); std::memcpy(k.delay, fx + 8, 8); std::memcpy(k.eq, fx + 16, 8); std::memcpy(k.dynamics, fx + 24, 8);
    uint8_t groups[32];
    r.packed(groups, sizeof(groups));
    std::memcpy(k.trigGroups, groups, 16); std::memcpy(k.muteGroups, groups + 16, 16);
    if (!r.done()) return false;
    k.name = printable(k.nameRaw, 16);
    kit = k;
    return true;
}

std::vector<uint8_t> encodeKit(const Kit& k)
{
    Writer w(kKitId, k.version, k.revision, k.position);
    uint8_t head[16 + kTracks * 24 + kTracks];
    std::memcpy(head, k.nameRaw, 16);
    std::memcpy(head + 16, k.params, sizeof(k.params));
    std::memcpy(head + 16 + sizeof(k.params), k.levels, kTracks);
    w.raw(head, sizeof(head));
    uint8_t models[kTracks * 4];
    for (int t = 0; t < kTracks; ++t) putBe32(models + 4 * t, k.models[t]);
    w.packed(models, sizeof(models));
    w.packed(&k.lfos[0][0], sizeof(k.lfos));
    uint8_t fx[32];
    std::memcpy(fx, k.reverb, 8); std::memcpy(fx + 8, k.delay, 8); std::memcpy(fx + 16, k.eq, 8); std::memcpy(fx + 24, k.dynamics, 8);
    w.raw(fx, sizeof(fx));
    uint8_t groups[32];
    std::memcpy(groups, k.trigGroups, 16); std::memcpy(groups + 16, k.muteGroups, 16);
    w.packed(groups, sizeof(groups));
    return w.finish();
}

// ---------------------------------------------------------------------------------------------- pattern

bool decodePattern(const uint8_t* msg, size_t n, Pattern& pat)
{
    if (!isMdHeader(msg, n) || msg[6] != kPatternId || !checksumOk(msg, n)) return false;
    Pattern p;
    p.version = msg[7]; p.revision = msg[8]; p.position = msg[9];
    Reader r(msg, n);
    uint8_t b[kLockRows * kLockRowBytes];
    r.packed(b, 64);
    for (int t = 0; t < kTracks; ++t) p.trigs[t] = be32(b + 4 * t);
    r.packed(b, 64);
    for (int t = 0; t < kTracks; ++t) p.lockMasks[t] = be32(b + 4 * t);
    r.packed(b, 16);
    p.accent = be32(b); p.slide = be32(b + 4); p.swing = be32(b + 8); p.swingAmount = be32(b + 12);
    r.raw(b, 6);
    p.accentAmount = b[0]; p.length = b[1]; p.doubleTempo = b[2]; p.scale = b[3]; p.kit = b[4]; p.numLockedRows = b[5];
    r.packed(b, kLockRows * kLockRowBytes);
    for (size_t i = 0; i < kLockRows; ++i) {
        std::memcpy(p.locks[i], b + i * kLockRowBytes, kLockRowBytes);
        std::memset(p.locks[i] + 32, 0xFF, 32);   // (the short form says nothing of steps 33-64: no locks there, not locks of 0)
    }
    r.packed(b, 12 + 48 * 4);
    p.accentEditAll = be32(b); p.slideEditAll = be32(b + 4); p.swingEditAll = be32(b + 8);
    for (int t = 0; t < kTracks; ++t) {
        p.accentPerTrack[t] = be32(b + 12 + 4 * t);
        p.slidePerTrack[t] = be32(b + 12 + 64 + 4 * t);
        p.swingPerTrack[t] = be32(b + 12 + 128 + 4 * t);
    }
    if (!r.ok()) return false;
    if (r.remaining() == 0) p.shortFormSwing();
    else {   // the extended (64-step) form: the upper halves
        p.extended = true;
        std::vector<uint8_t> x(kPatExtended);
        r.packed(x.data(), x.size());
        const uint8_t* q = x.data();
        for (int t = 0; t < kTracks; ++t) p.trigs[t] |= uint64_t(be32(q + 4 * t)) << 32;
        q += 64;
        p.accent |= uint64_t(be32(q)) << 32; p.slide |= uint64_t(be32(q + 4)) << 32; p.swing |= uint64_t(be32(q + 8)) << 32;
        q += 12;
        for (size_t i = 0; i < kLockRows; ++i) std::memcpy(p.locks[i] + 32, q + i * kLockRowBytes, kLockRowBytes);
        q += kLockRows * kLockRowBytes;
        for (int t = 0; t < kTracks; ++t) {
            p.accentPerTrack[t] |= uint64_t(be32(q + 4 * t)) << 32;
            p.slidePerTrack[t] |= uint64_t(be32(q + 64 + 4 * t)) << 32;
            p.swingPerTrack[t] |= uint64_t(be32(q + 128 + 4 * t)) << 32;
        }
    }
    if (!r.done()) return false;
    pat = p;
    return true;
}

std::vector<uint8_t> encodePattern(const Pattern& p)
{
    Writer w(kPatternId, p.version, p.revision, p.position);
    uint8_t b[kLockRows * kLockRowBytes];
    for (int t = 0; t < kTracks; ++t) putBe32(b + 4 * t, uint32_t(p.trigs[t]));
    w.packed(b, 64);
    for (int t = 0; t < kTracks; ++t) putBe32(b + 4 * t, p.lockMasks[t]);
    w.packed(b, 64);
    putBe32(b, uint32_t(p.accent)); putBe32(b + 4, uint32_t(p.slide)); putBe32(b + 8, uint32_t(p.swing)); putBe32(b + 12, p.swingAmount);
    w.packed(b, 16);
    const uint8_t mid[6] = {p.accentAmount, p.length, p.doubleTempo, p.scale, p.kit, p.numLockedRows};
    w.raw(mid, 6);
    for (size_t i = 0; i < kLockRows; ++i) std::memcpy(b + i * kLockRowBytes, p.locks[i], kLockRowBytes);
    w.packed(b, kLockRows * kLockRowBytes);
    putBe32(b, p.accentEditAll); putBe32(b + 4, p.slideEditAll); putBe32(b + 8, p.swingEditAll);
    for (int t = 0; t < kTracks; ++t) {
        putBe32(b + 12 + 4 * t, uint32_t(p.accentPerTrack[t]));
        putBe32(b + 12 + 64 + 4 * t, uint32_t(p.slidePerTrack[t]));
        putBe32(b + 12 + 128 + 4 * t, uint32_t(p.swingPerTrack[t]));
    }
    w.packed(b, 12 + 48 * 4);
    if (p.extended) {
        std::vector<uint8_t> x(kPatExtended);
        uint8_t* q = x.data();
        for (int t = 0; t < kTracks; ++t) putBe32(q + 4 * t, uint32_t(p.trigs[t] >> 32));
        q += 64;
        putBe32(q, uint32_t(p.accent >> 32)); putBe32(q + 4, uint32_t(p.slide >> 32)); putBe32(q + 8, uint32_t(p.swing >> 32));
        q += 12;
        for (size_t i = 0; i < kLockRows; ++i) std::memcpy(q + i * kLockRowBytes, p.locks[i] + 32, kLockRowBytes);
        q += kLockRows * kLockRowBytes;
        for (int t = 0; t < kTracks; ++t) {
            putBe32(q + 4 * t, uint32_t(p.accentPerTrack[t] >> 32));
            putBe32(q + 64 + 4 * t, uint32_t(p.slidePerTrack[t] >> 32));
            putBe32(q + 128 + 4 * t, uint32_t(p.swingPerTrack[t] >> 32));
        }
        w.packed(x.data(), x.size());
    }
    return w.finish();
}

// ---------------------------------------------------------------------------------------------- song

bool decodeSong(const uint8_t* msg, size_t n, Song& song)
{
    if (!isMdHeader(msg, n) || msg[6] != kSongId || !checksumOk(msg, n)) return false;
    Song s;
    s.version = msg[7]; s.revision = msg[8]; s.position = msg[9];
    Reader r(msg, n);
    r.raw(s.nameRaw, 16);
    if (!r.ok() || r.remaining() % 12 != 0) return false;   // each row: 10 bytes packed into 12
    while (r.ok() && r.remaining() > 0) {
        SongRow row;
        r.packed(row.bytes, 10);
        s.rows.push_back(row);
    }
    if (!r.done()) return false;
    s.name = printable(s.nameRaw, 16);
    song = s;
    return true;
}

std::vector<uint8_t> encodeSong(const Song& s)
{
    Writer w(kSongId, s.version, s.revision, s.position);
    w.raw(s.nameRaw, 16);
    for (const auto& row : s.rows) w.packed(row.bytes, 10);
    return w.finish();
}

// ---------------------------------------------------------------------------------------------- dump

bool isMachinedrumSysex(const uint8_t* data, size_t size)
{
    for (size_t i = 0; i + 5 < size; ++i)
        if (data[i] == 0xF0) return data[i + 1] == 0x00 && data[i + 2] == 0x20 && data[i + 3] == 0x3C && data[i + 4] == kDevice;
    return false;
}

bool isPatternExtras(const uint8_t* m, size_t n)
{
    return n >= 9 && m[0] == 0xF0 && m[1] == 0x7D && m[2] == 'M' && m[3] == 'N' && m[4] == 'X' && m[n - 1] == 0xF7;
}

// Entries after the head: version 1, five bytes (track, step, condition, micro + 64, retrig; track 0x40 | t: its
// length); version 2, seven (the same then fade + 64 and flags, bit 0 a trigless lock; 0x40 | t: length, speed;
// version 3, eight: version 2's then the sound lock (0 none, else pool slot + 1), flags bits 1-2 the condition target,
// 0x40 | t's fifth byte its direction, 0x50 | t: the track's condition, 0x70: WRAP AFTER and CHAIN AFTER (7-bit high, low each); written only with any of these;
// 0x60 | t: the generators' pulses 1 and 2, rotations 1 and 2, op). Version 1 is written while only its fields are
// used, so plugins before 1.4 still read the extras of such patterns.
std::vector<uint8_t> encodePatternExtras(const Pattern& p)
{
    std::vector<uint8_t> out;
    const bool v3 = p.hasThirdExtras(), v2 = v3 || p.hasNewExtras();
    const std::vector<uint8_t> head = {0xF0, 0x7D, 'M', 'N', 'X', uint8_t(v3 ? 3 : v2 ? 2 : 1), uint8_t(p.position & 0x7F)};
    auto put = [&](std::initializer_list<uint8_t> e) {
        if (out.empty()) out = head;
        out.insert(out.end(), e.begin(), e.begin() + (v3 ? 8 : v2 ? 7 : 5));
    };
    for (int t = 0; t < kTracks; ++t)
        if (p.trackLen[t] || p.trackSpeed[t] || p.trackDir[t])
            put({uint8_t(0x40 | t), uint8_t(p.trackLen[t] & 0x7F), uint8_t(p.trackSpeed[t] % kTrackSpeeds), 64, uint8_t(p.trackDir[t] % kTrackDirs), 64, 0, 0});
    if (p.wrapAfter || p.chainAfter)
        put({0x70, uint8_t((p.wrapAfter >> 7) & 0x7F), uint8_t(p.wrapAfter & 0x7F), uint8_t((p.chainAfter >> 7) & 0x7F), uint8_t(p.chainAfter & 0x7F), 0, 0, 0});
    for (int t = 0; t < kTracks; ++t)
        if (p.trackCond[t]) put({uint8_t(0x50 | t), uint8_t(p.trackCond[t] & 0x7F), 0, 64, 0, 64, 0, 0});
    for (int t = 0; t < kTracks; ++t)
        if (const auto& e = p.euclid[t]; e.pulses1)
            put({uint8_t(0x60 | t), uint8_t(e.pulses1 & 0x7F), uint8_t(e.pulses2 & 0x7F), uint8_t(e.rot1 & 0x3F), uint8_t(e.rot2 & 0x3F), uint8_t(e.op & 3), 0, 0});
    for (int t = 0; t < kTracks; ++t)
        for (int s = 0; s < 64; ++s) {
            const bool lockTrig = (p.lockTrigs[t] >> s) & 1;
            if (p.cond[t][s] || p.micro[t][s] || p.retrig[t][s] || p.retrigFade[t][s] || lockTrig || p.soundLock[t][s] || p.condMode[t][s]) {
                const int m = std::clamp(int(p.micro[t][s]), -23, 23) + 64, f = std::clamp(int(p.retrigFade[t][s]), -63, 63) + 64;
                put({uint8_t(t), uint8_t(s), uint8_t(p.cond[t][s] & 0x7F), uint8_t(m), uint8_t(p.retrig[t][s] & 0x7F), uint8_t(f), uint8_t((lockTrig ? 1 : 0) | ((p.condMode[t][s] & 3) << 1)),
                     uint8_t(std::min<int>(p.soundLock[t][s], kPoolSlots))});
            }
        }
    if (!out.empty()) out.push_back(0xF7);
    return out;
}

bool decodePatternExtras(const uint8_t* m, size_t n, int& position, Pattern& p)
{
    if (!isPatternExtras(m, n) || m[5] < 1 || m[5] > 3) return false;
    const size_t w = m[5] == 3 ? 8 : m[5] == 2 ? 7 : 5;
    if ((n - 8) % w != 0) return false;
    position = m[6];
    for (int t = 0; t < kTracks; ++t) for (int s = 0; s < 64; ++s) p.clearStepExtras(t, s);
    std::memset(p.trackLen, 0, sizeof(p.trackLen));
    std::memset(p.trackSpeed, 0, sizeof(p.trackSpeed));
    std::memset(p.trackDir, 0, sizeof(p.trackDir));
    std::memset(p.lockTrigs, 0, sizeof(p.lockTrigs));
    for (auto& e : p.euclid) e = {};
    std::memset(p.trackCond, 0, sizeof(p.trackCond));
    p.wrapAfter = p.chainAfter = 0;
    for (size_t i = 7; i + w <= n - 1; i += w) {
        const int t = m[i], s = m[i + 1];
        if (t >= 0x40 && t < 0x40 + kTracks) {
            p.trackLen[t - 0x40] = uint8_t(s <= 64 ? s : 0);
            if (w >= 7) p.trackSpeed[t - 0x40] = uint8_t(m[i + 2] < kTrackSpeeds ? m[i + 2] : 0);
            if (w == 8) p.trackDir[t - 0x40] = uint8_t(m[i + 4] < kTrackDirs ? m[i + 4] : 0);
            continue;
        }
        if (t == 0x70) {
            if (w == 8) { p.wrapAfter = uint16_t(std::min(1025, (m[i + 1] << 7) | m[i + 2])); p.chainAfter = uint16_t(std::min(1025, (m[i + 3] << 7) | m[i + 4])); }
            continue;
        }
        if (t >= 0x50 && t < 0x50 + kTracks) {
            if (w == 8) p.trackCond[t - 0x50] = uint8_t(m[i + 1] < kConditions && m[i + 1] != kCondAlways ? m[i + 1] : 0);
            continue;
        }
        if (t >= 0x60 && t < 0x60 + kTracks) {
            if (w >= 7) p.euclid[t - 0x60] = {uint8_t(std::min<int>(16, m[i + 1])), uint8_t(std::min<int>(16, m[i + 2])), uint8_t(m[i + 3] & 0x3F), uint8_t(m[i + 4] & 0x3F), uint8_t(m[i + 5] & 3)};
            continue;
        }
        if (t >= kTracks || s >= 64) continue;
        p.cond[t][s] = m[i + 2] < kConditions ? m[i + 2] : 0;
        p.micro[t][s] = int8_t(std::clamp(int(m[i + 3]) - 64, -23, 23));
        p.retrig[t][s] = uint8_t(m[i + 4] & 0x3F);
        if (w >= 7) {
            p.retrigFade[t][s] = int8_t(std::clamp(int(m[i + 5]) - 64, -63, 63));
            if ((m[i + 6] & 1) && !((p.trigs[t] >> s) & 1)) p.lockTrigs[t] |= 1ull << s;
        }
        if (w == 8) {
            p.soundLock[t][s] = uint8_t(m[i + 7] <= kPoolSlots ? m[i + 7] : 0);
            p.condMode[t][s] = uint8_t(std::min(2, (m[i + 6] >> 1) & 3));
        }
    }
    return true;
}

Dump parseDump(const uint8_t* data, size_t size, const std::string& filename)
{
    Dump d;
    d.file = filename;
    size_t i = 0;
    while (i < size) {
        if (data[i] != 0xF0) { ++i; continue; }
        size_t j = i + 1;
        while (j < size && data[j] != 0xF7 && !(data[j] & 0x80)) ++j;
        if (j >= size || data[j] != 0xF7) { i = j; continue; }   // a truncated message: dropped like any non-sysex byte
        Message m;
        m.raw.assign(data + i, data + j + 1);
        const uint8_t* r = m.raw.data();
        const size_t n = m.raw.size();
        if (isMdHeader(r, n)) {
            m.id = r[6]; m.version = r[7]; m.revision = r[8]; m.position = r[9];
            if (m.id == kKitId) {
                Kit k;
                if (decodeKit(r, n, k)) { m.kitIndex = int(d.kits.size()); d.kits.push_back(k); }
                else if (checksumOk(r, n) && (m.version < 1 || m.version > 4)) ++d.numUnknown;   // another kit layout
                else { m.damaged = true; ++d.numDamaged; }
            } else if (m.id == kPatternId) {
                Pattern p;
                if (decodePattern(r, n, p)) { m.patternIndex = int(d.patterns.size()); d.patterns.push_back(p); }
                else { m.damaged = true; ++d.numDamaged; }
            } else if (m.id == kSongId) {
                Song s;
                if (decodeSong(r, n, s)) { m.songIndex = int(d.songs.size()); d.songs.push_back(s); }
                else { m.damaged = true; ++d.numDamaged; }
            } else if (m.id == kGlobalId) {
                ++d.numGlobals;
                Global g;
                if (decodeGlobal(r, n, g)) d.globals.push_back(g);
            } else {
                ++d.numUnknown;
            }
        } else if (isPatternExtras(r, n)) {
            m.extras = true;   // put on its pattern below (it comes after it)
        } else if (SceneData sc; decodeScene(r, n, sc)) {
            m.setData = true;
            d.scenes.push_back(std::move(sc));
        } else if (PoolSound ps; decodePoolSound(r, n, ps)) {
            m.setData = true;
            d.pool.push_back(std::move(ps));
        } else {
            ++d.numUnknown;
        }
        d.messages.push_back(std::move(m));
        i = j + 1;
    }
    for (const auto& m : d.messages) {
        if (!m.extras) continue;
        int pos = -1;
        Pattern probe;
        if (!decodePatternExtras(m.raw.data(), m.raw.size(), pos, probe)) continue;
        for (auto it = d.patterns.rbegin(); it != d.patterns.rend(); ++it)
            if (it->position == pos) {
                std::memcpy(it->cond, probe.cond, sizeof(probe.cond));
                std::memcpy(it->micro, probe.micro, sizeof(probe.micro));
                std::memcpy(it->retrig, probe.retrig, sizeof(probe.retrig));
                std::memcpy(it->trackLen, probe.trackLen, sizeof(probe.trackLen));
                std::memcpy(it->retrigFade, probe.retrigFade, sizeof(probe.retrigFade));
                std::memcpy(it->trackSpeed, probe.trackSpeed, sizeof(probe.trackSpeed));
                std::memcpy(it->trackDir, probe.trackDir, sizeof(probe.trackDir));
                std::memcpy(it->soundLock, probe.soundLock, sizeof(probe.soundLock));
                std::memcpy(it->condMode, probe.condMode, sizeof(probe.condMode));
                std::memcpy(it->trackCond, probe.trackCond, sizeof(probe.trackCond));
                it->wrapAfter = probe.wrapAfter; it->chainAfter = probe.chainAfter;
                for (int t = 0; t < kTracks; ++t) { it->lockTrigs[t] = probe.lockTrigs[t] & ~it->trigs[t]; it->euclid[t] = probe.euclid[t]; }
                break;
            }
    }
    return d;
}

std::vector<uint8_t> encodeDump(const Dump& d, bool withExtras)
{
    std::vector<uint8_t> out;
    for (const auto& m : d.messages) {
        std::vector<uint8_t> bytes;
        if (m.extras || m.setData) continue;   // written again from the structs (so edits take effect)
        if (m.kitIndex >= 0) bytes = encodeKit(d.kits[size_t(m.kitIndex)]);
        else if (m.patternIndex >= 0) {
            bytes = encodePattern(d.patterns[size_t(m.patternIndex)]);
            if (withExtras) { const auto x = encodePatternExtras(d.patterns[size_t(m.patternIndex)]); bytes.insert(bytes.end(), x.begin(), x.end()); }
        }
        else if (m.songIndex >= 0) bytes = encodeSong(d.songs[size_t(m.songIndex)]);
        else bytes = m.raw;
        out.insert(out.end(), bytes.begin(), bytes.end());
    }
    if (withExtras) {   // the set data last
        for (const auto& s : d.scenes) { const auto b = encodeScene(s); out.insert(out.end(), b.begin(), b.end()); }
        for (const auto& s : d.pool) { const auto b = encodePoolSound(s); out.insert(out.end(), b.begin(), b.end()); }
    }
    return out;
}

static bool isSetMessage(const uint8_t* m, size_t n, uint8_t kind)
{
    return n >= 8 && m[0] == 0xF0 && m[1] == 0x7D && m[2] == 'M' && m[3] == 'N' && m[4] == kind && m[5] == 1 && m[n - 1] == 0xF7;
}

std::vector<uint8_t> encodeScene(const SceneData& s)
{
    std::vector<uint8_t> out = {0xF0, 0x7D, 'M', 'N', 'S', 1, uint8_t(s.index & 15)};
    for (const auto& [slot, v] : s.locks) {
        if (slot >= kSetSceneSlots) continue;
        out.push_back(uint8_t(slot >> 7)); out.push_back(uint8_t(slot & 0x7F)); out.push_back(uint8_t(v & 0x7F));
    }
    out.push_back(0xF7);
    return out;
}

bool decodeScene(const uint8_t* m, size_t n, SceneData& s)
{
    if (!isSetMessage(m, n, 'S') || (n - 8) % 3 != 0) return false;
    s = {};
    s.index = m[6] & 15;
    for (size_t i = 7; i + 3 <= n - 1; i += 3) {
        const int slot = (m[i] << 7) | m[i + 1];
        if (slot < kSetSceneSlots) s.locks.push_back({uint16_t(slot), uint8_t(m[i + 2] & 0x7F)});
    }
    return true;
}

// <slot> <16 name characters> <model in 5 x 7 bits> <24 params> <36 LFO bytes as 72 nibbles> <track>
std::vector<uint8_t> encodePoolSound(const PoolSound& s)
{
    std::vector<uint8_t> out = {0xF0, 0x7D, 'M', 'N', 'P', 1, uint8_t(s.slot & 0x7F)};
    for (int i = 0; i < 16; ++i) out.push_back(uint8_t(i < int(s.name.size()) ? s.name[size_t(i)] & 0x7F : 0));
    for (int i = 0; i < 5; ++i) out.push_back(uint8_t((s.model >> (7 * i)) & 0x7F));
    for (auto v : s.params) out.push_back(uint8_t(v & 0x7F));
    for (auto v : s.lfo) { out.push_back(uint8_t(v >> 4)); out.push_back(uint8_t(v & 15)); }
    out.push_back(uint8_t(s.track & 15));
    out.push_back(0xF7);
    return out;
}

bool decodePoolSound(const uint8_t* m, size_t n, PoolSound& s)
{
    if (!isSetMessage(m, n, 'P') || n != 7 + 16 + 5 + 24 + 72 + 1 + 1) return false;
    s = {};
    s.slot = m[6];
    if (s.slot >= kPoolSlots) return false;
    size_t i = 7;
    for (int k = 0; k < 16; ++k, ++i) if (m[i]) s.name.push_back(char(m[i]));
    for (int k = 0; k < 5; ++k, ++i) s.model |= uint32_t(m[i]) << (7 * k);
    for (auto& v : s.params) v = m[i++];
    for (auto& v : s.lfo) { v = uint8_t((m[i] << 4) | (m[i + 1] & 15)); i += 2; }
    s.track = m[i] & 15;
    return true;
}

} // namespace mnm::mddump
