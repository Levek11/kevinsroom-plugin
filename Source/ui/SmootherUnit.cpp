#include "SmootherUnit.h"
#include "../PluginProcessor.h"
#include "../Parameters.h"
#include "AmpLook.h"
#include "PedalSurface.h"

namespace stompbox::ui
{

namespace
{
    const juce::Colour rose { 0xffe0708f };          // the cuts
    const juce::Colour faceTop { 0xff2c2a2f }, faceBottom { 0xff201f23 };
    const juce::Colour legend { 0xffcfc8d2 };

    void drawScrew (juce::Graphics& g, juce::Point<float> c)
    {
        auto r = juce::Rectangle<float> (11.0f, 11.0f).withCentre (c);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xffb9b7bc), r.getX(), r.getY(), juce::Colour (0xff5d5b61), r.getRight(), r.getBottom(), false));
        g.fillEllipse (r);
        g.setColour (juce::Colour (0xff3a383d));
        g.drawLine (c.x - 3.5f, c.y - 1.0f, c.x + 3.5f, c.y + 1.0f, 1.4f);
    }
}

//==============================================================================
RackKnob::RackKnob (juce::AudioProcessorValueTreeState& state, const char* paramID, const juce::String& l)
    : label (l), param (state.getParameter (paramID)), attachment (state, paramID, slider)
{
    slider.setLookAndFeel (&look);
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::degreesToRadians (-140.0f), juce::degreesToRadians (140.0f), true);
    slider.setMouseDragSensitivity (220);
    if (param != nullptr)
        slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
    slider.setTitle (l);
    slider.onDragStart = slider.onDragEnd = slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}

void RackKnob::resized()
{
    slider.setBounds (getLocalBounds().removeFromTop (getWidth()).reduced (4));
}

void RackKnob::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat().withTrimmedTop ((float) getWidth() + 2.0f);
    const bool dragging = slider.isMouseButtonDown();
    g.setColour (dragging ? juce::Colours::white : legend);
    const auto text = dragging && param != nullptr ? param->getCurrentValueAsText() : label;
    drawTracked (g, text, Fonts::label (10.0f), 0.1f, area.removeFromTop (14.0f), juce::Justification::centred);
}

void RackKnob::Look::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    const auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
    auto c = r.getCentre();
    const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;

    // tick ring
    g.setColour (legend.withAlpha (0.5f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = start + (end - start) * (float) i / 10.0f;
        const auto p1 = c.getPointOnCircumference (rad + 1.0f, a), p2 = c.getPointOnCircumference (rad - 2.0f, a);
        g.drawLine ({ p1, p2 }, i % 5 == 0 ? 1.4f : 0.8f);
    }

    const float turn = start + pos * (end - start);   // the whole knob turns by this

    // the knob has height: shadows and a knurled side at the base, then the top lifted up
    {
        const auto base = juce::Rectangle<float> (rad * 1.55f, rad * 1.55f).withCentre (c);
        const float lift = base.getWidth() * 0.15f;
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillEllipse (base.expanded (2.5f).translated (3.0f, 4.5f));
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillEllipse (base.expanded (0.5f).translated (0.6f, 1.2f));
        juce::Path side;
        side.addRectangle (base.getX(), c.y - lift, base.getWidth(), lift);
        side.addEllipse (base);
        juce::ColourGradient sg (juce::Colour (0xff1d1d20), base.getX(), 0.0f, juce::Colour (0xff050506), base.getRight(), 0.0f, false);
        sg.addColour (0.25, juce::Colour (0xff47474d));
        g.setGradientFill (sg);
        g.fillPath (side);
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (side);
        const float bRad = base.getWidth() * 0.5f;
        const float step = juce::MathConstants<float>::pi / 24.0f;
        const float phase = std::fmod (turn + 10.0f * juce::MathConstants<float>::twoPi, step);
        for (int k = 0; k <= 25; ++k)
        {
            const float th = -juce::MathConstants<float>::halfPi + step * (float) k - phase;
            if (th <= -juce::MathConstants<float>::halfPi || th >= juce::MathConstants<float>::halfPi) continue;
            const float xk = c.x + std::sin (th) * bRad;
            g.setColour (juce::Colours::black.withAlpha (0.45f));
            g.drawLine (xk, c.y - lift, xk, c.y + std::cos (th) * bRad, 0.9f);
        }
        c = c.translated (0.0f, -lift);
    }
    const auto body = juce::Rectangle<float> (rad * 1.55f, rad * 1.55f).withCentre (c);
    const float br = body.getWidth() * 0.5f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a4a50), 0.0f, body.getY(), juce::Colour (0xff0c0c0e), 0.0f, body.getBottom(), false));
    g.fillEllipse (body);
    for (int k = 0; k < 36; ++k)
    {
        const float ang = juce::MathConstants<float>::twoPi * (float) k / 36.0f + turn;
        const float lit = 0.5f - 0.5f * std::cos (ang);
        g.setColour (k % 2 == 0 ? juce::Colours::white.withAlpha (0.05f + 0.12f * lit) : juce::Colours::black.withAlpha (0.3f));
        g.drawLine ({ c.getPointOnCircumference (br * 0.84f, ang), c.getPointOnCircumference (br * 0.99f, ang) }, 1.0f);
    }
    const auto top = body.reduced (br * 0.36f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillEllipse (top.expanded (1.0f).translated (0.0f, 0.8f));
    surface::spunMetal (g, top, turn);
    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.drawEllipse (top.reduced (0.3f), 0.6f);

    // pointer: rose line on the skirt, engraved line across the cap
    const float a = start + pos * (end - start);
    g.setColour (rose);
    g.drawLine ({ c.getPointOnCircumference (br * 0.68f, a), c.getPointOnCircumference (br * 0.97f, a) }, 2.4f);
    g.setColour (juce::Colour (0xff1c1d20));
    g.drawLine ({ c.getPointOnCircumference (br * 0.08f, a), c.getPointOnCircumference (br * 0.56f, a) }, 1.6f);
    // fixed glint
    const auto glint = juce::Rectangle<float> (br * 0.8f, br * 0.45f).withCentre ({ c.x - br * 0.28f, c.y - br * 0.48f });
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.3f), glint.getCentreX(), glint.getCentreY(),
                                             juce::Colours::white.withAlpha (0.0f), glint.getRight(), glint.getCentreY(), true));
    g.fillEllipse (glint);
}

//==============================================================================
RackButton::RackButton (juce::AudioProcessorValueTreeState& state, const char* paramID, const juce::String& l, juce::Colour lit)
    : label (l), attachment (state, paramID, button)
{
    button.lit = lit;
    button.setTitle (l);
    button.onStateChange = [this] { repaint(); };
    addAndMakeVisible (button);
}

void RackButton::resized()
{
    button.setBounds (getLocalBounds().removeFromTop (getHeight() - 16));
}

void RackButton::paint (juce::Graphics& g)
{
    g.setColour (legend);
    drawTracked (g, label, Fonts::label (10.0f), 0.1f, getLocalBounds().toFloat().removeFromBottom (14.0f), juce::Justification::centred);
}

void RackButton::Button::paintButton (juce::Graphics& g, bool over, bool down)
{
    // Chrome bezel around a black rubber cap with a backlit lens; it sinks a little when pressed.
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const bool on = getToggleState();
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (r.translated (0.8f, 2.0f), 6.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeef0f2), r.getX(), r.getY(), juce::Colour (0xff4c4f55), r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 6.0f);
    auto capR = r.reduced (3.0f).translated (0.0f, down ? 1.0f : 0.0f);
    g.setColour (juce::Colours::black);
    g.fillRoundedRectangle (r.reduced (2.5f), 4.5f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (down ? 0xff1a1a1d : 0xff3b3b40), capR.getX(), capR.getY(),
                                             juce::Colour (0xff111113), capR.getX(), capR.getBottom(), false));
    g.fillRoundedRectangle (capR, 4.0f);
    g.setColour (juce::Colours::white.withAlpha (down ? 0.04f : 0.14f));
    g.drawHorizontalLine ((int) capR.getY() + 1, capR.getX() + 4.0f, capR.getRight() - 4.0f);
    if (over) { g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRoundedRectangle (capR, 4.0f); }
    // lens
    const auto lens = juce::Rectangle<float> (capR.getWidth() * 0.5f, 5.0f).withCentre (capR.getCentre());
    if (on)
    {
        g.setColour (lit.withAlpha (0.3f));
        g.fillRoundedRectangle (lens.expanded (5.0f, 4.0f), 5.0f);
    }
    g.setGradientFill (juce::ColourGradient (on ? lit.brighter (0.5f) : juce::Colour (0xff4a474f), lens.getX(), lens.getY(),
                                             on ? lit.darker (0.3f) : juce::Colour (0xff24222a), lens.getX(), lens.getBottom(), false));
    g.fillRoundedRectangle (lens, 2.5f);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.7f : 0.2f));
    g.fillRoundedRectangle (lens.withHeight (1.2f).reduced (2.0f, 0.0f).translated (0.0f, 0.6f), 0.6f);
}

//==============================================================================
SmootherUnit::SmootherUnit (StompBoxProcessor& p)
    : processor (p),
      power (p.apvts, params::smootherOn, "POWER", juce::Colour (0xff7dff9a)),
      delta (p.apvts, params::smootherDelta, "DELTA", juce::Colour (0xffffb648)),
      depth (p.apvts, params::smootherDepth, "DEPTH"),
      sharpness (p.apvts, params::smootherSharpness, "SHARPNESS"),
      focusLow (p.apvts, params::smootherFocusLow, "FOCUS LOW"),
      focusHigh (p.apvts, params::smootherFocusHigh, "FOCUS HIGH")
{
    for (auto* c : std::initializer_list<juce::Component*> { &power, &delta, &depth, &sharpness, &focusLow, &focusHigh })
        addAndMakeVisible (c);
    spectrum.assign ((size_t) dsp::Smoother::meterPoints, -120.0f);
    cuts.assign ((size_t) dsp::Smoother::maxBands, 0.0f);
    notchCuts.assign ((size_t) dsp::Smoother::maxNotches, 0.0f);
    notchHz.assign ((size_t) dsp::Smoother::maxNotches, 0.0f);
    timerCallback();   // show the current state right away
    startTimerHz (30);
}

juce::Rectangle<float> SmootherUnit::displayBounds() const
{
    return { 214.0f, 26.0f, 370.0f, 198.0f };
}

void SmootherUnit::resized()
{
    power.setBounds (54, 150, 64, 54);
    delta.setBounds (128, 150, 64, 54);
    const int kw = 70, kh = 86;
    depth.setBounds (600, 24, kw, kh);
    sharpness.setBounds (686, 24, kw, kh);
    focusLow.setBounds (600, 132, kw, kh);
    focusHigh.setBounds (686, 132, kw, kh);
}

void SmootherUnit::timerCallback()
{
    const auto& s = processor.getSmoother();
    bool changed = false;
    for (int k = 0; k < dsp::Smoother::meterPoints; ++k)
    {
        const float v = s.meterSpectrumDb[(size_t) k].load (std::memory_order_relaxed);
        changed |= std::abs (v - spectrum[(size_t) k]) > 0.05f;
        spectrum[(size_t) k] = v;
    }
    for (int b = 0; b < s.getNumBands(); ++b)
    {
        const float v = s.meterBandDb[(size_t) b].load (std::memory_order_relaxed);
        changed |= std::abs (v - cuts[(size_t) b]) > 0.01f;
        cuts[(size_t) b] = v;
    }
    for (int k = 0; k < dsp::Smoother::maxNotches; ++k)
    {
        const float v = s.meterNotchDb[(size_t) k].load (std::memory_order_relaxed);
        const float hz = s.meterNotchHz[(size_t) k].load (std::memory_order_relaxed);
        changed |= std::abs (v - notchCuts[(size_t) k]) > 0.01f || (v > 0.01f && std::abs (hz - notchHz[(size_t) k]) > 0.5f);
        notchCuts[(size_t) k] = v; notchHz[(size_t) k] = hz;
    }
    if (changed)
        repaint (displayBounds().toNearestInt().expanded (2));
}

void SmootherUnit::paint (juce::Graphics& g)
{
    // The chassis never moves, so it's cached; only the screen is drawn fresh (30 times a second).
    chassis.draw (g, getLocalBounds(), {}, [this] (juce::Graphics& cg) { paintChassis (cg); });
    const auto d = displayBounds();
    paintDisplay (g, d);
    paintGlass (g, d);
}

void SmootherUnit::paintChassis (juce::Graphics& g)
{
    const auto all = getLocalBounds().toFloat();

    // soft shadow on the rug
    for (int k = 0; k < 5; ++k)
    {
        g.setColour (juce::Colours::black.withAlpha (0.09f));
        g.fillRoundedRectangle (all.getX() + 14.0f + (float) k * 5.0f, all.getBottom() - 22.0f + (float) k, all.getWidth() - 20.0f - (float) k * 10.0f, 26.0f - (float) k * 3.0f, 12.0f);
    }

    auto unit = all.withTrimmedBottom (8.0f);
    auto face = unit.reduced (26.0f, 0.0f);

    // rack ears: bent steel, a shade darker than the face, with oval mounting slots
    for (int side = 0; side < 2; ++side)
    {
        auto ear = side == 0 ? unit.withWidth (32.0f) : unit.withLeft (unit.getRight() - 32.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.fillRoundedRectangle (ear.translated (1.0f, 2.0f), 3.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a3f), ear.getX(), ear.getY(), juce::Colour (0xff1a1a1d), ear.getRight(), ear.getBottom(), false));
        g.fillRoundedRectangle (ear, 3.0f);
        amplook::drawTexture (g, amplook::brushed (ear.getWidth(), ear.getHeight()), ear);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.drawHorizontalLine ((int) ear.getY() + 1, ear.getX() + 3.0f, ear.getRight() - 3.0f);
        for (float sy : { ear.getY() + 34.0f, ear.getBottom() - 34.0f })
        {
            const auto slot = juce::Rectangle<float> (18.0f, 11.0f).withCentre ({ ear.getCentreX(), sy });
            g.setColour (juce::Colour (0xff050506));
            g.fillRoundedRectangle (slot, 5.5f);
            g.setColour (juce::Colours::white.withAlpha (0.15f));
            g.drawHorizontalLine ((int) slot.getBottom(), slot.getX() + 4.0f, slot.getRight() - 4.0f);
            amplook::screw (g, { slot.getCentreX() + (side == 0 ? -2.0f : 2.0f), sy }, 4.2f, juce::Colour (0xffb6b8bc));
        }
    }

    // faceplate: brushed graphite aluminium with a soft light band, bevelled edge
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRoundedRectangle (face.expanded (1.0f).translated (0.0f, 1.5f), 5.0f);
        juce::Graphics::ScopedSaveState s (g);
        juce::Path fp; fp.addRoundedRectangle (face, 4.0f);
        g.reduceClipRegion (fp);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff36353a), 0.0f, face.getY(), juce::Colour (0xff1f1e22), 0.0f, face.getBottom(), false));
        g.fillRect (face);
        amplook::drawTexture (g, amplook::brushed (face.getWidth(), face.getHeight()), face);
        juce::ColourGradient band (juce::Colours::white.withAlpha (0.0f), face.getX() + face.getWidth() * 0.05f, 0.0f,
                                   juce::Colours::white.withAlpha (0.0f), face.getX() + face.getWidth() * 0.5f, 0.0f, false);
        band.addColour (0.5, juce::Colours::white.withAlpha (0.07f));
        g.setGradientFill (band);
        g.fillRect (face);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), 0.0f, face.getCentreY(), juce::Colours::black.withAlpha (0.25f), 0.0f, face.getBottom(), false));
        g.fillRect (face);
        g.setColour (juce::Colours::white.withAlpha (0.22f));
        g.drawHorizontalLine ((int) face.getY() + 1, face.getX() + 3.0f, face.getRight() - 3.0f);
        g.setColour (juce::Colours::black.withAlpha (0.5f));
        g.drawHorizontalLine ((int) face.getBottom() - 1, face.getX() + 3.0f, face.getRight() - 3.0f);
    }

    // wordmark
    g.setColour (juce::Colour (0xfff1ecf3));
    drawTracked (g, "SMOOTHER", Fonts::wordmark (25.5f), 0.09f, { 50.0f, 30.0f, 160.0f, 34.0f }, juce::Justification::centredLeft);
    g.setColour (rose);
    drawTracked (g, "RESONANCE SUPPRESSOR", Fonts::label (9.0f), 0.12f, { 51.0f, 64.0f, 160.0f, 14.0f }, juce::Justification::centredLeft);
    g.setColour (legend.withAlpha (0.75f));
    g.setFont (Fonts::mono (12.5f));
    g.drawFittedText ("A dynamic EQ that suppresses harsh resonant frequencies.",
                      juce::Rectangle<int> (51, 84, 152, 62), juce::Justification::topLeft, 4, 1.0f);

    // display window: a recessed bezel, lit edge along the bottom where the light catches the lip
    const auto d = displayBounds();
    g.setColour (juce::Colours::white.withAlpha (0.14f));
    g.fillRoundedRectangle (d.expanded (6.0f).translated (0.0f, 1.0f), 7.0f);
    g.setColour (juce::Colour (0xff050506));
    g.fillRoundedRectangle (d.expanded (6.0f), 7.0f);
}

void SmootherUnit::paintGlass (juce::Graphics& g, juce::Rectangle<float> d)
{
    {
        // glass: an inner shadow from the top lip and a faint diagonal reflection
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (d.toNearestInt());
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f), 0.0f, d.getY(), juce::Colours::black.withAlpha (0.0f), 0.0f, d.getY() + 14.0f, false));
        g.fillRect (d.withHeight (14.0f));
        juce::Path refl;
        refl.startNewSubPath (d.getX() + d.getWidth() * 0.08f, d.getY());
        refl.lineTo (d.getX() + d.getWidth() * 0.34f, d.getY());
        refl.lineTo (d.getX() + d.getWidth() * 0.12f, d.getBottom());
        refl.lineTo (d.getX() - d.getWidth() * 0.14f, d.getBottom());
        refl.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.07f), d.getX(), d.getY(), juce::Colours::white.withAlpha (0.0f), d.getX() + d.getWidth() * 0.2f, d.getBottom(), false));
        g.fillPath (refl);
    }
}

void SmootherUnit::paintDisplay (juce::Graphics& g, juce::Rectangle<float> d)
{
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (d.toNearestInt());
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0e0d11), 0.0f, d.getY(), juce::Colour (0xff070709), 0.0f, d.getBottom(), false));
    g.fillRect (d);

    // a narrow gutter on the right for the cut scale (dB)
    const auto screen = d;
    d = d.withTrimmedRight (40.0f);

    auto& st = processor.apvts;
    const bool on = st.getRawParameterValue (params::smootherOn)->load() > 0.5f;
    const float lo = st.getRawParameterValue (params::smootherFocusLow)->load();
    const float hi = std::max (st.getRawParameterValue (params::smootherFocusHigh)->load(), lo * 1.2f);

    const double fMin = 40.0, fMax = 20000.0;
    auto xOf = [&] (double hz) { return d.getX() + (float) (std::log (hz / fMin) / std::log (fMax / fMin)) * d.getWidth(); };
    const float plotTop = d.getY() + 8.0f, plotBottom = d.getBottom() - 16.0f;

    // grid
    g.setFont (Fonts::ui (9.0f));
    for (double f : { 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
    {
        const float x = xOf (f);
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawVerticalLine ((int) x, plotTop, plotBottom);
        g.setColour (juce::Colours::white.withAlpha (0.3f));
        const juce::String t = f >= 1000.0 ? juce::String ((int) (f / 1000.0)) + "k" : juce::String ((int) f);
        g.drawText (t, juce::Rectangle<float> (30.0f, 12.0f).withCentre ({ x, d.getBottom() - 8.0f }), juce::Justification::centred);
    }

    if (! on)
    {
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.setFont (Fonts::ui (12.0f, true));
        g.drawText ("OFF  " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + "  press POWER", d.withTrimmedBottom (16.0f), juce::Justification::centred);
        return;
    }

    // Both meters share 60 columns in the hi-fi / Winamp style: the incoming spectrum in quiet grey
    // rising from the floor, and the cuts in full colour hanging from the top.
    auto yOfDb = [&] (float db) { return juce::jmap (juce::jlimit (-96.0f, -12.0f, db), -96.0f, -12.0f, plotBottom, plotTop); };
    const int bars = 60;
    const float bw = d.getWidth() / (float) bars;
    const float seg = 3.0f, pitch = 4.0f;
    auto hzAt = [&] (float x) { return fMin * std::pow (fMax / fMin, (double) ((x - d.getX()) / d.getWidth())); };

    // spectrum (grey)
    for (int bIdx = 0; bIdx < bars; ++bIdx)
    {
        float db = -120.0f;
        for (int k = 0; k < dsp::Smoother::meterPoints; ++k)
        {
            const float x = xOf (dsp::Smoother::meterPointHz (k));
            if (x >= d.getX() + bIdx * bw && x < d.getX() + (bIdx + 1) * bw)
                db = std::max (db, spectrum[(size_t) k] + 4.5f * (float) std::log2 (dsp::Smoother::meterPointHz (k) / 1000.0));
        }
        if (db < -110.0f)   // no meter point fell in this narrow column: borrow the nearest
        {
            const double hz = hzAt (d.getX() + (bIdx + 0.5f) * bw);
            int best = 0; double bestD = 1e9;
            for (int k = 0; k < dsp::Smoother::meterPoints; ++k)
            {
                const double dd = std::abs (std::log (dsp::Smoother::meterPointHz (k) / hz));
                if (dd < bestD) { bestD = dd; best = k; }
            }
            db = spectrum[(size_t) best] + 4.5f * (float) std::log2 (hz / 1000.0);
        }
        if (db < -110.0f) continue;
        const float top = yOfDb (db);
        const float x0 = d.getX() + bIdx * bw + 1.0f, w = bw - 2.0f;
        g.setColour (juce::Colour (0xff6f6d75).withAlpha (0.75f));
        for (float y = plotBottom - seg; y > top; y -= pitch)
            g.fillRect (x0, y, w, seg);
        g.setColour (juce::Colour (0xffa9a6ae));   // peak cap
        g.fillRect (x0, top - 5.0f, w, 1.5f);
    }

    // focus range: shade what's outside it
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (d.getX(), d.getY(), xOf (lo), d.getBottom() - 16.0f));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xOf (hi), d.getY(), d.getRight(), d.getBottom() - 16.0f));
    g.setColour (rose.withAlpha (0.35f));
    g.drawVerticalLine ((int) xOf (lo), d.getY(), d.getBottom() - 16.0f);
    g.drawVerticalLine ((int) xOf (hi), d.getY(), d.getBottom() - 16.0f);

    // the cuts (full colour), hanging from the top: 0 .. 20 dB over the upper ~65% of the plot.
    // Green for gentle cuts, yellow past 7 dB, red past 13 dB.
    const auto& sm = processor.getSmoother();
    const float cutSpan = (plotBottom - plotTop) * 0.65f;

    // cut scale on the right: faint guides across the plot, numbers in the gutter
    for (int db = 0; db <= 20; db += 5)
    {
        const float y = plotTop + (float) db / 20.0f * cutSpan + 1.5f;
        g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.1f : 0.05f));
        g.drawHorizontalLine ((int) y, d.getX(), d.getRight());
        const auto tick = db < 7 ? juce::Colour (0xff36d24a) : db < 13 ? juce::Colour (0xffe8d23a) : juce::Colour (0xffe8463a);
        g.setColour (tick.withAlpha (0.9f));
        g.fillRect (d.getRight() + 3.0f, y - 0.75f, 5.0f, 1.5f);
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.setFont (Fonts::ui (9.0f));
        g.drawText (db == 0 ? juce::String ("0") : "-" + juce::String (db),
                    juce::Rectangle<float> (d.getRight() + 9.0f, y - 6.0f, screen.getRight() - d.getRight() - 12.0f, 12.0f), juce::Justification::centredLeft);
    }
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.setFont (Fonts::ui (8.0f));
    g.drawText ("dB", juce::Rectangle<float> (d.getRight() + 9.0f, plotTop + cutSpan + 12.0f, 28.0f, 10.0f), juce::Justification::centredLeft);
    float deepest = 0.0f;
    if (sm.getNumBands() > 0)
        for (int bIdx = 0; bIdx < bars; ++bIdx)
        {
            float db = 0.0f;
            for (float f : { 0.15f, 0.5f, 0.85f })
            {
                const double hz = hzAt (d.getX() + (bIdx + f) * bw);
                db = std::max (db, (float) -(dsp::Smoother::responseDb (hz, cuts.data(), sm.getNumBands(), sm.getQ(), sm.getSampleRate())
                                             + dsp::Smoother::notchResponseDb (hz, notchHz.data(), notchCuts.data(), dsp::Smoother::maxNotches, sm.getNotchQ(), sm.getSampleRate())));
            }
            deepest = std::max (deepest, db);
            if (db < 1.0f) continue;
            const float depth = juce::jmin (1.0f, db / 20.0f) * cutSpan;
            const float x0 = d.getX() + bIdx * bw + 1.0f, w = bw - 2.0f;
            for (float y = plotTop; y + seg <= plotTop + juce::jmax (seg, depth); y += pitch)
            {
                const float cutDb = (y - plotTop + seg) / cutSpan * 20.0f;
                const auto c = cutDb < 7.0f ? juce::Colour (0xff36d24a) : cutDb < 13.0f ? juce::Colour (0xffe8d23a) : juce::Colour (0xffe8463a);
                g.setColour (juce::Colours::black.withAlpha (0.6f));   // keep the grey from showing through
                g.fillRect (x0 - 0.5f, y - 0.5f, w + 1.0f, seg + 1.0f);
                g.setColour (c);
                g.fillRect (x0, y, w, seg);
            }
            g.setColour (juce::Colour (0xfff2eef4));   // tip cap at the depth of the cut
            g.fillRect (x0, plotTop + juce::jmax (seg, depth) + 2.0f, w, 1.5f);
        }

    // readouts
    g.setFont (Fonts::ui (10.0f, true));
    g.setColour (on ? juce::Colour (0xfff2eef4) : juce::Colours::white.withAlpha (0.35f));
    g.drawText (on ? ("MAX CUT  -" + juce::String (deepest, 1) + " dB") : juce::String ("OFF"),
                juce::Rectangle<float> (d.getRight() - 128.0f, plotBottom - 16.0f, 120.0f, 14.0f), juce::Justification::centredRight);
    if (st.getRawParameterValue (params::smootherDelta)->load() > 0.5f && on)
    {
        g.setColour (juce::Colour (0xffffb648));
        g.drawText ("DELTA: hearing only what's removed", juce::Rectangle<float> (d.getX() + 8.0f, d.getY() + 6.0f, 220.0f, 14.0f), juce::Justification::centredLeft);
    }

    // glass
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.05f), 0.0f, d.getY(), juce::Colours::transparentWhite, 0.0f, d.getY() + d.getHeight() * 0.45f, false));
    g.fillRect (d.withHeight (d.getHeight() * 0.45f));
}

} // namespace stompbox::ui
