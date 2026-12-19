// md-plugintest: hands at the editor. Real mouse and key events, sent to whatever part of the editor is under a point
// (the editor need not be on the desktop: setVisible(true) is enough), for the soak test and the demo videos.
#pragma once
#include "MdEditor.h"

namespace mnm::plugin::md::test {

struct Hands {
    using Mod = juce::ModifierKeys;
    static constexpr int Ctrl = Mod::ctrlModifier, Shift = Mod::shiftModifier, Alt = Mod::altModifier, Left = Mod::leftButtonModifier, Right = Mod::rightButtonModifier;
    explicit Hands(MdEditor& e) : med(e) {}

    juce::Component* under(juce::Point<int> q) { auto* c = med.getComponentAt(q); return c ? c : static_cast<juce::Component*>(&med); }
    void down(juce::Point<int> a, int mods = Left)
    {
        m_on = under(a); m_mods = mods; m_down = local(a); m_moved = false;
        m_on->mouseMove(event(m_down, Mod(mods & ~Mod::allMouseButtonModifiers), 0, false));
        if (m_on) m_on->mouseDown(event(m_down, Mod(mods), 1, false));
    }
    void drag(juce::Point<int> b) { if (m_on) { m_moved = true; m_on->mouseDrag(event(local(b), Mod(m_mods), 1, true)); } }
    void up(juce::Point<int> b) { if (m_on) m_on->mouseUp(event(local(b), Mod(m_mods), 1, m_moved)); m_on = nullptr; }
    void press(juce::Point<int> a, juce::Point<int> b, int mods = Left)   // down at a, dragged to b, up
    {
        down(a, mods);
        if (a != b) for (int i = 1; i <= 6; ++i) drag(a + (b - a) * i / 6);
        up(b);
    }
    void click(juce::Point<int> a, int mods = Left) { press(a, a, mods); }
    void wheel(juce::Point<int> a, int dir, int mods = 0)
    {
        m_on = under(a);
        juce::MouseWheelDetails w;
        w.deltaX = 0; w.deltaY = 0.2f * float(dir); w.isReversed = false; w.isSmooth = false; w.isInertial = false;
        m_down = local(a);
        m_on->mouseWheelMove(event(m_down, Mod(mods), 0, false), w);
        m_on = nullptr;
    }
    bool key(int code, int mods = 0) { return med.keyPressed(juce::KeyPress(code, Mod(mods), 0)); }
    // track key n (0..15), a little above its middle (clear of L and M)
    juce::Point<int> trackKey(int n) const { const auto k = med.devKeysArea(); return {k.getX() + (2 * n + 1) * k.getWidth() / 32, k.getY() + k.getHeight() / 2 - 12}; }

private:
    juce::Point<float> local(juce::Point<int> q) const { return m_on->getLocalPoint(&med, q).toFloat(); }
    juce::MouseEvent event(juce::Point<float> at, Mod mods, int clicks, bool dragged) const
    {
        const auto now = juce::Time::getCurrentTime();
        return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), at, mods, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, m_on, m_on, now, m_down, now, clicks, dragged);
    }
    MdEditor& med;
    juce::Component::SafePointer<juce::Component> m_on;
    juce::Point<float> m_down;
    int m_mods = 0;
    bool m_moved = false;
};

} // namespace mnm::plugin::md::test
