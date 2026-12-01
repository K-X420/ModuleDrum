#include "MdGndOsc.h"
#include <algorithm>
#include <cmath>

namespace mnm::md {

namespace {
inline int64_t s24(uint32_t w) { w &= 0xFFFFFF; return (w & 0x800000) ? int64_t(w) - 0x1000000 : int64_t(w); }
inline int64_t u24(uint32_t w) { return int64_t(w & 0xFFFFFF); }
// a knob's value 0..127 from its live raw word (the slews stop a few steps short of a value << 7: rounded)
inline int knob(int raw) { return std::min(127, (raw + 64) >> 7); }
constexpr int64_t kAccMax = (int64_t(1) << 47) - 1, kAccMin = -(int64_t(1) << 47);
// a 56-bit accumulator moved to a 24-bit word: limited to the 48-bit range, then its top 24 bits
inline int32_t limited(int64_t acc) { acc = std::clamp(acc, kAccMin, kAccMax); return int32_t(acc >> 24); }
// sample x the 48-bit envelope (mpysu y0,x0 / dmac ss y0,x1), as an accumulator
inline int64_t times48(int64_t s, int64_t env)
{
    const int64_t lo = u24(uint32_t(env)), hi = s24(uint32_t(env >> 24));
    return ((s * lo * 2) >> 24) + s * hi * 2;
}
inline double polyBlep(double t, double dt)   // the step's correction near a jump at t = 0 (phase 0..1)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
    return 0.0;
}
}

GndOsc::Start GndOsc::start(const std::array<uint32_t, 11>& y, bool trigged)
{
    if (trigged) return {0, int64_t(0x7FFFF8) << 24, 0x7FFFF8};   // the trig (P:0x1000A4)
    return {(int64_t(u24(y[7])) << 24) | u24(y[8]), (int64_t(u24(y[10])) << 24) | u24(y[9]), int32_t(s24(y[6]))};
}

void GndOsc::renderStockSine(const std::array<uint32_t, 11>& y, bool trigged, int32_t* out)
{
    const Start s = start(y, trigged);
    int64_t a = (s24(y[1]) << 24) + s24(uint32_t(s.rampEnv)) * s24(y[3]) * 2;   // pitch + ramp env x depth
    a >>= 6;
    const int64_t inc = (a << 16) >> 16;                                          // x1:x0, 48 bits
    int64_t phase = s.phase, env = s.env;
    const int64_t decay = s24(y[2]);
    for (int i = 0; i < kFrames; ++i) {
        const int64_t whole = (phase >> 24) & 0x7FFF;
        phase = (whole << 24) | (phase & 0xFFFFFF);
        const int64_t sample = m_sine.empty() ? 0 : (s24(uint32_t(m_sine[size_t(whole)])) >> 2);
        phase += inc;
        out[i] = limited(times48(sample, env));
        const int64_t b = ((decay * u24(uint32_t(env)) * 2) >> 24) + decay * s24(uint32_t(env >> 24)) * 2;
        env = b & ((int64_t(1) << 48) - 1);
    }
}

void GndOsc::render(int machine, const std::array<uint32_t, 11>& y, bool trigged, const std::array<int, 8>& raw, int32_t* out)
{
    const Start s = start(y, trigged);
    int64_t a = (s24(y[1]) << 24) + s24(uint32_t(s.rampEnv)) * s24(y[3]) * 2;
    a >>= 6;
    const int64_t inc = (a << 16) >> 16;
    const double dt = double(inc) / double(int64_t(1) << 39);   // the phase's whole cycle is 2^39 (15 + 24 bits)
    const bool sn = machine == kGndSn;
    // the oscillators: the voice's own, then the extra ones at their intervals (0 = off, else (v - 64) quarter tones)
    double ratio[4] = {1.0, 0, 0, 0};
    int n = 1;
    for (int k = sn ? 4 : 5; k < 7; ++k) {
        const int v = knob(raw[size_t(k)]);
        if (v > 0) ratio[n++] = std::pow(2.0, (v - 64) / 24.0);
    }
    const int unis = knob(raw[7]);
    const double cents = unis * 50.0 / 127.0;
    const int voices = unis > 0 ? 2 * n : n;
    if (trigged) { m_osc.fill(0.0); for (int v = 0; v < 8; ++v) m_osc[size_t(v)] = v >= n ? 0.37 * (v - n + 1) : 0.0; }
    const double shape = knob(raw[4]) / 127.0;   // GND-SW: saw .. triangle; GND-PU: the pulse width, 50% .. 2%
    const double duty = 0.5 - 0.48 * shape;
    int64_t phase = s.phase, env = s.env;
    const int64_t decay = s24(y[2]);
    for (int i = 0; i < kFrames; ++i) {
        const int64_t whole = (phase >> 24) & 0x7FFF;
        phase = (whole << 24) | (phase & 0xFFFFFF);
        double acc = 0.0;
        for (int v = 0; v < voices; ++v) {
            const int o = v % n;
            double d = dt * ratio[o];
            if (v >= n) d *= std::pow(2.0, cents / 1200.0);           // the unison twin, sharp
            else if (unis > 0) d *= std::pow(2.0, -cents / 1200.0);   // and its partner, flat
            double ph = (v == 0 && unis == 0) ? double(phase & ((int64_t(1) << 39) - 1)) / double(int64_t(1) << 39) : m_osc[size_t(v)];
            double x;
            if (machine == kGndSw) {
                const double saw = 2.0 * ph - 1.0 - polyBlep(ph, d);
                const double tri = ph < 0.5 ? 4.0 * ph - 1.0 : 3.0 - 4.0 * ph;
                x = (1.0 - shape) * saw * 0.9 + shape * tri;
            } else if (machine == kGndPu) {
                double sq = ph < duty ? 1.0 : -1.0;
                sq += polyBlep(ph, d);
                double t2 = ph - duty; if (t2 < 0) t2 += 1.0;
                sq -= polyBlep(t2, d);
                x = 0.75 * (sq - (2.0 * duty - 1.0));
            } else {
                const int idx = int(ph * 32768.0) & 0x7FFF;
                x = m_sine.empty() ? 0.0 : double(s24(uint32_t(m_sine[size_t(idx)]))) / 8388608.0;
            }
            acc += x;
            if (!(v == 0 && unis == 0)) { ph += d; ph -= std::floor(ph); m_osc[size_t(v)] = ph; }
        }
        const int64_t sample = int64_t(std::lround(acc / voices * double(0x1FFFFF)));
        phase += inc;
        out[i] = limited(times48(sample, env));
        const int64_t b = ((decay * u24(uint32_t(env)) * 2) >> 24) + decay * s24(uint32_t(env >> 24)) * 2;
        env = b & ((int64_t(1) << 48) - 1);
    }
}

} // namespace mnm::md
