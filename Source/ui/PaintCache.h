#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace stompbox::ui
{

/** Renders a painting once into an image (at the screen's real resolution) and copies it on
    later repaints, until its size, screen scale or key changes. For the parts of the interface
    that don't move: the rooms, the amp, the Smoother's chassis. */
struct PaintCache
{
    template <typename Painter>
    void draw (juce::Graphics& g, juce::Rectangle<int> area, const juce::String& extraKey, Painter&& painter)
    {
        if (area.isEmpty()) return;
        const float dpr = g.getInternalContext().getPhysicalPixelScaleFactor();
        const auto k = area.toString() + "@" + juce::String (dpr, 3) + "|" + extraKey;
        if (k != key || ! image.isValid())
        {
            image = juce::Image (juce::Image::ARGB, juce::jmax (1, juce::roundToInt ((float) area.getWidth() * dpr)),
                                 juce::jmax (1, juce::roundToInt ((float) area.getHeight() * dpr)), true);
            juce::Graphics ig (image);
            ig.addTransform (juce::AffineTransform::translation ((float) -area.getX(), (float) -area.getY()).scaled (dpr));
            painter (ig);
            key = k;
        }
        juce::Graphics::ScopedSaveState ss (g);
        g.setOpacity (1.0f);
        g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
        g.drawImageTransformed (image, juce::AffineTransform::scale (1.0f / dpr).translated ((float) area.getX(), (float) area.getY()));
    }

    void invalidate() { key.clear(); }

private:
    juce::Image image;
    juce::String key;
};

} // namespace stompbox::ui
