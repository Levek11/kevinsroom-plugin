#pragma once
#include "PaintCache.h"

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "StompLookAndFeel.h"

class StompBoxProcessor;

namespace stompbox::ui
{

//==============================================================================
/** Black anodised knob for the Smoother faceplate. Shows its value while dragged. */
class RackKnob : public juce::Component
{
public:
    RackKnob (juce::AudioProcessorValueTreeState& state, const char* paramID, const juce::String& label);
    void resized() override;
    void paint (juce::Graphics&) override;

    /** The knob drawing (public so previews can draw one without a parameter). */
    struct Look : juce::LookAndFeel_V4
    {
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    };

private:
    Look look;
    juce::Slider slider;
    juce::String label;
    juce::RangedAudioParameter* param = nullptr;
    juce::AudioProcessorValueTreeState::SliderAttachment attachment;
public:
    ~RackKnob() override { slider.setLookAndFeel (nullptr); }
};

//==============================================================================
/** Square backlit push button (POWER, DELTA). */
class RackButton : public juce::Component
{
public:
    RackButton (juce::AudioProcessorValueTreeState& state, const char* paramID, const juce::String& label, juce::Colour lit);
    void resized() override;
    void paint (juce::Graphics&) override;

private:
    struct Button : juce::ToggleButton
    {
        juce::Colour lit;
        void paintButton (juce::Graphics&, bool over, bool down) override;
    } button;
    juce::String label;
    juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
};

//==============================================================================
/** SMOOTHER: the post-cab resonance suppressor, drawn as a piece of studio
    hardware. Most of its face is the display: the live spectrum, the focus
    range, and the cuts hanging from the top in rose, as they happen. */
class SmootherUnit : public juce::Component, private juce::Timer
{
public:
    explicit SmootherUnit (StompBoxProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

    static constexpr int preferredWidth = 800, preferredHeight = 250;

private:
    void timerCallback() override;
    void paintDisplay (juce::Graphics&, juce::Rectangle<float>);
    void paintChassis (juce::Graphics&);
    void paintGlass (juce::Graphics&, juce::Rectangle<float>);
    PaintCache chassis;
    juce::Rectangle<float> displayBounds() const;

    StompBoxProcessor& processor;
    RackButton power, delta;
    RackKnob depth, sharpness, focusLow, focusHigh;
    std::vector<float> spectrum, cuts, notchCuts, notchHz;
};

} // namespace stompbox::ui
