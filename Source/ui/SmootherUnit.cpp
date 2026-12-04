#include "SmootherUnit.h"
#include "../PluginProcessor.h"
#include "../Parameters.h"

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
    const auto c = r.getCentre();
    const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;

    // tick ring
    g.setColour (legend.withAlpha (0.5f));
    for (int i = 0; i <= 10; ++i)
    {
        const float a = start + (end - start) * (float) i / 10.0f;
        const auto p1 = c.getPointOnCircumference (rad + 1.0f, a), p2 = c.getPointOnCircumference (rad - 2.0f, a);
        g.drawLine ({ p1, p2 }, i % 5 == 0 ? 1.4f : 0.8f);
    }

    // knob: knurled black aluminium with a satin top
    const auto body = juce::Rectangle<float> (rad * 1.5f, rad * 1.5f).withCentre (c);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (body.translated (0.0f, 2.5f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a3f), body.getX(), body.getY(), juce::Colour (0xff121214), body.getRight(), body.getBottom(), false));
    g.fillEllipse (body);
    const auto top = body.reduced (body.getWidth() * 0.12f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a494f), top.getCentreX(), top.getY(), juce::Colour (0xff1c1c1f), top.getCentreX(), top.getBottom(), false));
    g.fillEllipse (top);

    // pointer
    const float a = start + pos * (end - start);
    g.setColour (rose);
    g.drawLine ({ c.getPointOnCircumference (top.getWidth() * 0.12f, a), c.getPointOnCircumference (top.getWidth() * 0.46f, a) }, 2.4f);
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
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const bool on = getToggleState();
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (r.translated (0.0f, 2.0f), 5.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (down ? 0xff1d1d20 : 0xff38373c), r.getX(), r.getY(),
                                             juce::Colour (0xff1a1a1d), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 5.0f);
    if (over) { g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (r, 5.0f); }
    // backlit lens
    const auto lens = juce::Rectangle<float> (r.getWidth() * 0.5f, 5.0f).withCentre ({ r.getCentreX(), r.getCentreY() });
    if (on)
    {
        g.setColour (lit.withAlpha (0.35f));
        g.fillRoundedRectangle (lens.expanded (4.0f, 3.0f), 4.0f);
    }
    g.setColour (on ? lit : juce::Colour (0xff4a474f));
    g.fillRoundedRectangle (lens, 2.5f);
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
    if (changed)
        repaint (displayBounds().toNearestInt().expanded (2));
}

void SmootherUnit::paint (juce::Graphics& g)
{
    const auto all = getLocalBounds().toFloat();

    // floor shadow
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillEllipse (all.getX() + 30.0f, all.getBottom() - 16.0f, all.getWidth() - 60.0f, 20.0f);

    auto unit = all.withTrimmedBottom (8.0f);

    // rack ears
    for (auto ear : { unit.withWidth (30.0f), unit.withLeft (unit.getRight() - 30.0f) })
    {
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a383e), ear.getX(), ear.getY(), juce::Colour (0xff242227), ear.getRight(), ear.getBottom(), false));
        g.fillRoundedRectangle (ear, 4.0f);
        drawScrew (g, { ear.getCentreX(), ear.getY() + 30.0f });
        drawScrew (g, { ear.getCentreX(), ear.getBottom() - 30.0f });
    }

    // faceplate: brushed
    auto face = unit.reduced (26.0f, 0.0f);
    g.setGradientFill (juce::ColourGradient (faceTop, 0.0f, face.getY(), faceBottom, 0.0f, face.getBottom(), false));
    g.fillRoundedRectangle (face, 5.0f);
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (face.toNearestInt());
        juce::Random rnd (11);
        for (float y = face.getY(); y < face.getBottom(); y += 1.0f)
        {
            g.setColour (juce::Colours::white.withAlpha (0.012f + 0.02f * rnd.nextFloat()));
            g.drawHorizontalLine ((int) y, face.getX(), face.getRight());
        }
    }
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawHorizontalLine ((int) face.getY() + 1, face.getX() + 4.0f, face.getRight() - 4.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawRoundedRectangle (face, 5.0f, 1.0f);

    // wordmark
    g.setColour (juce::Colour (0xfff1ecf3));
    drawTracked (g, "SMOOTHER", Fonts::wordmark (22.0f), 0.16f, { 50.0f, 34.0f, 150.0f, 30.0f }, juce::Justification::centredLeft);
    g.setColour (rose);
    drawTracked (g, "RESONANCE SUPPRESSOR", Fonts::label (8.5f), 0.14f, { 51.0f, 64.0f, 160.0f, 14.0f }, juce::Justification::centredLeft);
    g.setColour (legend.withAlpha (0.55f));
    g.setFont (Fonts::ui (10.5f));
    g.drawFittedText ("Tames harsh, ringing frequencies as they happen. After the cab, zero latency.",
                      juce::Rectangle<int> (51, 88, 150, 46), juce::Justification::topLeft, 3);

    // display window
    const auto d = displayBounds();
    g.setColour (juce::Colours::black.withAlpha (0.7f));
    g.fillRoundedRectangle (d.expanded (5.0f), 7.0f);
    g.setColour (juce::Colour (0xff3e3c42));
    g.drawRoundedRectangle (d.expanded (5.0f), 7.0f, 1.2f);
    paintDisplay (g, d);
}

void SmootherUnit::paintDisplay (juce::Graphics& g, juce::Rectangle<float> d)
{
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (d.toNearestInt());
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0e0d11), 0.0f, d.getY(), juce::Colour (0xff070709), 0.0f, d.getBottom(), false));
    g.fillRect (d);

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

    // spectrum: -96 .. -12 dB
    auto yOfDb = [&] (float db) { return juce::jmap (juce::jlimit (-96.0f, -12.0f, db), -96.0f, -12.0f, plotBottom, plotTop); };
    juce::Path spec;
    spec.startNewSubPath (d.getX(), plotBottom);
    for (int k = 0; k < dsp::Smoother::meterPoints; ++k)
        spec.lineTo (xOf (dsp::Smoother::meterPointHz (k)), yOfDb (spectrum[(size_t) k] + 4.5f * (float) std::log2 (dsp::Smoother::meterPointHz (k) / 1000.0)));
    spec.lineTo (d.getRight(), plotBottom);
    spec.closeSubPath();
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x40cfc8d2), 0.0f, plotTop, juce::Colour (0x10cfc8d2), 0.0f, plotBottom, false));
    g.fillPath (spec);
    g.setColour (juce::Colour (0x90cfc8d2));
    g.strokePath (spec, juce::PathStrokeType (1.1f));

    // focus range: shade what's outside it
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (d.getX(), d.getY(), xOf (lo), d.getBottom() - 16.0f));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (xOf (hi), d.getY(), d.getRight(), d.getBottom() - 16.0f));
    g.setColour (rose.withAlpha (0.35f));
    g.drawVerticalLine ((int) xOf (lo), d.getY(), d.getBottom() - 16.0f);
    g.drawVerticalLine ((int) xOf (hi), d.getY(), d.getBottom() - 16.0f);

    // the cuts, hanging from the top: 0 .. 20 dB over the upper ~60% of the plot
    const auto& sm = processor.getSmoother();
    const float cutScale = (plotBottom - plotTop) * 0.6f / 20.0f;
    juce::Path cut;
    cut.startNewSubPath (d.getX(), plotTop);
    const int steps = 180;
    float deepest = 0.0f;
    for (int i = 0; i <= steps; ++i)
    {
        const double hz = fMin * std::pow (fMax / fMin, (double) i / steps);
        const float db = sm.getNumBands() > 0
            ? (float) -dsp::Smoother::responseDb (hz, cuts.data(), sm.getNumBands(), sm.getQ(), sm.getSampleRate()) : 0.0f;
        deepest = std::max (deepest, db);
        cut.lineTo (xOf (hz), plotTop + juce::jmax (0.0f, db) * cutScale);
    }
    cut.lineTo (d.getRight(), plotTop);
    cut.closeSubPath();
    g.setGradientFill (juce::ColourGradient (rose.withAlpha (0.65f), 0.0f, plotTop, rose.withAlpha (0.25f), 0.0f, plotTop + 20.0f * cutScale, false));
    g.fillPath (cut);
    g.setColour (rose);
    g.strokePath (cut, juce::PathStrokeType (1.3f));

    // readouts
    g.setFont (Fonts::ui (10.0f, true));
    g.setColour (on ? rose : juce::Colours::white.withAlpha (0.35f));
    g.drawText (on ? ("-" + juce::String (deepest, 1) + " dB") : juce::String ("OFF"),
                juce::Rectangle<float> (d.getRight() - 78.0f, d.getY() + 6.0f, 70.0f, 14.0f), juce::Justification::centredRight);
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
