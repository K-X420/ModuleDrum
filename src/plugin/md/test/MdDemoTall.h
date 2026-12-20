// The demo videos' upright picture (MD_REEL_TALL=1: 1080x1920, for a phone): the caption, a close-up of the editor at
// twice its size that follows the hand (or the script's shots while the hand rests), the whole window below it.
#pragma once
#include <cmath>
#include <vector>
#include <juce_gui_basics/juce_gui_basics.h>
#include "one/Lcd.h"
#include "one/RomArt.h"

namespace mnm::plugin::md::test {

struct TallFrame {
    static constexpr int W = 1080, H = 1920;
    static constexpr int kTitleY = 120, kCloseY = 296, kCloseH = 930, kFullGap = 28;   // frame px
    struct Shot { double at; float x, y; };   // the close-up's middle at a step (editor px; y 0: home); it glides from one to the next
    float home = 326;                         // the middle of the pages, where the close-up stays unless the hand leaves them
    std::vector<Shot> shots;

    static void text(juce::Graphics& g, const juce::String& s, const mnm::uispec::Font& f, int scale, int x, int y)
    {
        const int w = one::LcdCanvas::textWidth(f, s.toRawUTF8()) + 2;
        one::LcdCanvas c(w, f.h + 2);
        c.text(f, s.toRawUTF8(), 1, 1, true);
        c.draw(g, x < 0 ? (W - w * scale) / 2 : x, y, scale);
    }
    static int fit(const juce::String& s, const mnm::uispec::Font& f, int most) { return juce::jmax(1, juce::jmin(most, (W - 80) / (one::LcdCanvas::textWidth(f, s.toRawUTF8()) + 2))); }

    // Once a frame, shown or not: where the close-up looks. hand: the pointer is out, at q (editor px)
    void look(double at, bool hand, juce::Point<float> q, int ew, int eh)
    {
        const float hw = W / 4.0f, hh = kCloseH / 4.0f;
        if (hand) {   // it moves only when the hand nears the edge of the picture
            m_to.x = juce::jlimit(q.x - hw * 0.5f, q.x + hw * 0.5f, m_to.x);
            m_to.y = std::abs(q.y - home) < hh ? home : q.y;
        } else if (!shots.empty()) {
            size_t k = 0;
            while (k + 1 < shots.size() && shots[k + 1].at <= at) ++k;
            const auto& a = shots[k];
            const auto& b = shots[juce::jmin(k + 1, shots.size() - 1)];
            float u = b.at > a.at ? float(juce::jlimit(0.0, 1.0, (at - a.at) / (b.at - a.at))) : 0.0f;
            u = u * u * (3.0f - 2.0f * u);
            const float ya = a.y > 0 ? a.y : home, yb = b.y > 0 ? b.y : home;
            m_to = {a.x + (b.x - a.x) * u, ya + (yb - ya) * u};
        }
        m_to.x = juce::jlimit(hw, float(ew) - hw, m_to.x);
        m_to.y = juce::jlimit(hh, float(eh) - hh, m_to.y);
        if (m_first) { m_at = m_to; m_first = false; }
        m_at += (m_to - m_at) * 0.09f;
    }

    // snap: the editor at twice its size. done: 0..1 of the song, bars blocks
    void draw(juce::Image& frame, const juce::Image& snap, const juce::String& title, const juce::String& line, juce::Colour ink, juce::Colour paper, double bar, int bars,
              bool hand, juce::Point<float> q, double pressed) const
    {
        juce::Graphics g(frame);
        g.fillAll(paper);
        const int ts = fit(title, mnm::uispec::kFontBold8, 12), ls = fit(line, mnm::uispec::kFontTiny3x5, 6);
        text(g, title, mnm::uispec::kFontBold8, ts, 40, kTitleY + (12 - ts) * 5);
        text(g, line, mnm::uispec::kFontTiny3x5, ls, 40, kTitleY + 122);

        const int sx = juce::jlimit(0, juce::jmax(0, snap.getWidth() - W), juce::roundToInt(m_at.x * 2.0f) - W / 2);
        const int sy = juce::jlimit(0, juce::jmax(0, snap.getHeight() - kCloseH), juce::roundToInt(m_at.y * 2.0f) - kCloseH / 2);
        {
            juce::Graphics::ScopedSaveState keep(g);
            g.reduceClipRegion(0, kCloseY, W, kCloseH);
            g.drawImageAt(snap, -sx, kCloseY - sy);
            if (hand) pointer(g, q.x * 2.0f - float(sx), q.y * 2.0f - float(sy) + float(kCloseY), 1.5f, pressed, ink, paper);
        }
        g.setColour(ink);
        g.fillRect(0, kCloseY - 5, W, 5); g.fillRect(0, kCloseY + kCloseH, W, 5);

        const int fw = W - 48, fh = snap.getHeight() * fw / snap.getWidth(), fx = 24, fy = kCloseY + kCloseH + kFullGap;
        g.drawImageAt(shrink(snap, fw, fh), fx, fy);

        g.setColour(ink);
        const int by = fy + fh + 22, bw = (W - 48 + 6) / bars;   // the song so far, a block a bar
        for (int b = 0; b < bars; ++b) { const juce::Rectangle<int> r(24 + b * bw, by, bw - 6, 20); if (bar >= b) g.fillRect(r); else g.drawRect(r, 3); }
    }

    static void pointer(juce::Graphics& g, float x, float y, float s, double pressed, juce::Colour ink, juce::Colour paper)
    {
        if (pressed < 1.2) { g.setColour(ink); const float rr = (24.0f + 30.0f * float(pressed)) * s; g.drawEllipse(x - rr, y - rr, 2 * rr, 2 * rr, 6.0f * s); }
        juce::Path a;
        a.startNewSubPath(0, 0);
        for (const auto& p : {juce::Point<float>(0, 62), {15, 48}, {25, 71}, {36, 66}, {26, 44}, {45, 44}}) a.lineTo(p);
        a.closeSubPath();
        a.applyTransform(juce::AffineTransform::scale(s).translated(x, y));
        g.setColour(ink); g.strokePath(a, juce::PathStrokeType(12.0f * s));
        g.setColour(paper); g.strokePath(a, juce::PathStrokeType(5.0f * s));
        g.setColour(ink); g.fillPath(a);
    }

private:
    // each pixel the mean of the ones it covers (the LCD's pixels stay even)
    static juce::Image shrink(const juce::Image& in, int w, int h)
    {
        const auto src = in.convertedToFormat(juce::Image::RGB);
        juce::Image out(juce::Image::RGB, w, h, false, juce::SoftwareImageType());
        const juce::Image::BitmapData a(src, juce::Image::BitmapData::readOnly);
        juce::Image::BitmapData b(out, juce::Image::BitmapData::writeOnly);
        const double kx = double(a.width) / w, ky = double(a.height) / h;
        std::vector<float> row(size_t(w) * 3);
        for (int y = 0; y < h; ++y) {
            std::fill(row.begin(), row.end(), 0.0f);
            const double y0 = y * ky, y1 = (y + 1) * ky;
            for (int yy = int(y0); yy < juce::jmin(a.height, int(std::ceil(y1))); ++yy) {
                const float wy = float(juce::jmin(y1, yy + 1.0) - juce::jmax(y0, double(yy)));
                for (int x = 0; x < w; ++x) {
                    const double x0 = x * kx, x1 = (x + 1) * kx;
                    for (int xx = int(x0); xx < juce::jmin(a.width, int(std::ceil(x1))); ++xx) {
                        const float wt = wy * float(juce::jmin(x1, xx + 1.0) - juce::jmax(x0, double(xx)));
                        const auto* p = a.getPixelPointer(xx, yy);
                        for (int c = 0; c < 3; ++c) row[size_t(x * 3 + c)] += wt * p[c];
                    }
                }
            }
            for (int x = 0; x < w; ++x) { auto* p = b.getPixelPointer(x, y); for (int c = 0; c < 3; ++c) p[c] = uint8_t(juce::jlimit(0.0f, 255.0f, row[size_t(x * 3 + c)] / float(kx * ky) + 0.5f)); }
        }
        return out;
    }

    juce::Point<float> m_at, m_to{300.0f, 326.0f};
    bool m_first = true;
};

} // namespace mnm::plugin::md::test
