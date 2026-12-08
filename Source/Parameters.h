#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace stompbox::params
{
    // Parameter IDs are part of saved projects and presets: never rename them.
    inline constexpr const char* channel = "ampChannel";
    inline constexpr const char* volume  = "ampVolume";
    inline constexpr const char* treble  = "ampTreble";
    inline constexpr const char* bass    = "ampBass";
    inline constexpr const char* cut     = "ampCut";
    inline constexpr const char* master  = "ampMaster";
    inline constexpr const char* output  = "outputLevel";

    // Smoother (after the cab)
    inline constexpr const char* smootherOn          = "smootherOn";
    inline constexpr const char* smootherDepth       = "smootherDepth";
    inline constexpr const char* smootherSharpness   = "smootherSharpness";
    inline constexpr const char* smootherFocusLow    = "smootherFocusLow";
    inline constexpr const char* smootherFocusHigh   = "smootherFocusHigh";
    inline constexpr const char* smootherDelta       = "smootherDelta";

    inline constexpr int version = 1;

    /** Amp knobs are 0..1 internally and read 0..10 like the real amp. */
    inline std::unique_ptr<juce::AudioParameterFloat> makeKnob (const char* id, const char* name, float def)
    {
        return std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, version }, name,
            juce::NormalisableRange<float> (0.0f, 1.0f), def,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction ([] (float v, int) { return juce::String (v * 10.0f, 1); })
                .withValueFromStringFunction ([] (const juce::String& s) { return juce::jlimit (0.0f, 1.0f, s.getFloatValue() / 10.0f); }));
    }

    inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
    {
        juce::AudioProcessorValueTreeState::ParameterLayout layout;

        layout.add (std::make_unique<juce::AudioParameterChoice> (
            juce::ParameterID { channel, version }, "Channel", juce::StringArray { "Normal", "Top Boost" }, 1));

        layout.add (makeKnob (volume, "Volume", 0.65f));
        layout.add (makeKnob (treble, "Treble", 0.6f));
        layout.add (makeKnob (bass,   "Bass",   0.4f));
        layout.add (makeKnob (cut,    "Cut",    0.3f));
        layout.add (makeKnob (master, "Master", 0.65f));

        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { output, version }, "Output",
            juce::NormalisableRange<float> (-24.0f, 6.0f, 0.1f), -4.0f,
            juce::AudioParameterFloatAttributes().withLabel ("dB")
                .withStringFromValueFunction ([] (float v, int) { return (v > 0 ? "+" : "") + juce::String (v, 1) + " dB"; })));

        // --- Smoother ---------------------------------------------------------
        auto hz = [] (float v, int) { return v >= 1000.0f ? juce::String (v / 1000.0f, v >= 10000.0f ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz"; };
        auto one = [] (float v, int) { return juce::String (v, 1); };
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { smootherOn, version }, "Smoother", true));
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { smootherDepth, version }, "Smoother Depth", juce::NormalisableRange<float> (0.0f, 20.0f, 0.1f), 5.5f,
            juce::AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float v, int) { return juce::String (v, 1) + " dB"; })));
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { smootherSharpness, version }, "Smoother Sharpness", juce::NormalisableRange<float> (1.0f, 10.0f, 0.1f), 4.0f,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (one)));
        juce::NormalisableRange<float> lowRange (100.0f, 8000.0f), highRange (1000.0f, 16000.0f);
        lowRange.setSkewForCentre (900.0f);
        highRange.setSkewForCentre (4000.0f);
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { smootherFocusLow, version }, "Smoother Focus Low", lowRange, 100.0f,
            juce::AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (hz)));
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { smootherFocusHigh, version }, "Smoother Focus High", highRange, 16000.0f,
            juce::AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction (hz)));
        layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { smootherDelta, version }, "Smoother Delta", false));

        return layout;
    }
}
