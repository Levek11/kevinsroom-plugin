#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "board/BoardModel.h"

namespace stompbox::ui
{

/** Draws any pedal from its catalog entry, at any size: on the board, on the
    shelf and in the close-up. One knob design and one footswitch design are
    shared by every pedal; only their colours change. */
/** The little stomp animation: the plunger goes down fast while the mouse is held on a
    footswitch, and springs back up on release. Driven by the component's vblank. */
struct FootswitchPress
{
    int pedal = -1, footswitch = -1;
    bool held = false;
    float amount = 0.0f;   // eased 0..1

    void press (int p, int f)   { pedal = p; footswitch = f; held = true; t = 0.0f; }
    void release()              { if (pedal >= 0 && held) { held = false; t = 0.0f; } }
    bool active() const         { return pedal >= 0; }

    /** Advances the animation; returns true while something is moving (needs a repaint). */
    bool tick (double now)
    {
        if (pedal < 0) { last = now; return false; }
        const float dt = last > 0.0 ? (float) juce::jlimit (0.0, 0.05, now - last) : 1.0f / 60.0f;
        last = now;
        t += dt;
        if (held)
        {
            const float x = juce::jmin (1.0f, t / 0.045f);          // 45 ms down
            amount = juce::jmax (amount, x * x * (3.0f - 2.0f * x));
            return amount < 1.0f;
        }
        const float x = juce::jmin (1.0f, t / 0.14f);               // 140 ms back up, with a touch of overshoot
        const float back = 1.0f - (1.0f - x) * (1.0f - x);
        amount = juce::jmax (0.0f, (1.0f - back) - 0.08f * std::sin (x * juce::MathConstants<float>::pi) * x);
        if (x >= 1.0f) { amount = 0.0f; pedal = footswitch = -1; }
        return true;
    }

    float amountFor (int p, int f) const { return p == pedal && f == footswitch ? juce::jmax (0.0f, amount) : 0.0f; }

private:
    float t = 0.0f;
    double last = 0.0;
};

struct PedalPainter
{
    struct Look
    {
        bool hover = false;            // subtle light overlay + outline ("click to open")
        int footswitchHover = -1;      // which footswitch shows its hover ring
        int footswitchPressed = -1;    // which footswitch is (partly) pushed down
        float pressAmount = 0.0f;      // 0 = up, 1 = fully down
        bool showCategory = true;      // under the footswitch (board, close-up)
        bool showLabels = false;       // control labels (close-up)
        int activeControl = -1;        // close-up: control being adjusted (its label shows the value)
        float alpha = 1.0f;
        std::array<float, 4> live {};  // live readings from the engine (tuner, meter)
        int liveCount = 0;             // 0 = none (shelf, drag): draw the static look
    };

    /** Draws a pedal. Finished pedals are cached as images (per pedal, a few recent looks), so a
        repaint only re-renders a pedal whose state or look actually changed. */
    static void draw (juce::Graphics&, const board::PedalDef&, const board::BoardModel::PedalState&,
                      juce::Rectangle<float> bounds, const Look&);
    /** Draws without the cache (used to fill it). */
    static void drawDirect (juce::Graphics&, const board::PedalDef&, const board::BoardModel::PedalState&,
                            juce::Rectangle<float> bounds, const Look&, int layer = 0);

    /** Transform from pedal design space to the given bounds. */
    static juce::AffineTransform transformFor (const board::PedalDef&, juce::Rectangle<float> bounds);

    /** Footswitch centre in design space. */
    static juce::Point<float> footswitchCentre (const board::PedalDef&, int which);
    static constexpr float footswitchRadius = 15.0f;
    static constexpr float ledY = 105.0f, footswitchY = 128.0f, categoryY = 153.0f;

    /** Hit test in design space: control index under a point, or -1. */
    static int controlAt (const board::PedalDef&, juce::Point<float> designPoint);

    /** Value shown for a control: 0-10 for knobs and sliders, position name for
        toggles, milliseconds for time knobs ("SYNC" while synced to Logic). */
    static juce::String valueText (const board::PedalDef&, const board::BoardModel::PedalState&, int control);
    /** A control's label; on Open Sky and Time Machine some depend on the machine. */
    static juce::String labelText (const board::PedalDef&, const board::BoardModel::PedalState&, int control);
    /** What a pedal's screen shows. */
    static juce::String displayText (const board::PedalDef&, const board::BoardModel::PedalState&);
};

/** "BLUE\nHIGHWAY" -> "Blue Highway". */
inline juce::String displayName (const board::PedalDef& def)
{
    auto words = juce::StringArray::fromTokens (juce::String (def.name).replace ("\n", " "), " ", "");
    for (auto& w : words) w = w.substring (0, 1) + w.substring (1).toLowerCase();
    return words.joinIntoString (" ");
}

/** Rotation of a knob pointer for a 0..1 value. */
inline float knobAngle (float value) { return juce::degreesToRadians (-135.0f + 270.0f * value); }

} // namespace stompbox::ui
