#pragma once

// The Smoother gets its own tab: the unit, larger, centred on a plain wall as the
// one thing to look at; the room stays at the edges.

#include "SmootherUnit.h"
#include "Bedroom.h"
#include "PaintCache.h"

namespace stompbox::ui
{

class SmootherTab : public juce::Component
{
public:
    explicit SmootherTab (StompBoxProcessor& p) : unit (p) { setOpaque (true); addAndMakeVisible (unit); }

    static constexpr float scale = 1.62f;

    void resized() override
    {
        const auto area = getLocalBounds().toFloat();
        const float w = SmootherUnit::preferredWidth * scale, h = SmootherUnit::preferredHeight * scale;
        unit.setBounds (0, 0, SmootherUnit::preferredWidth, SmootherUnit::preferredHeight);
        unit.setTransform (juce::AffineTransform::scale (scale).translated (area.getCentreX() - w * 0.5f, area.getCentreY() - h * 0.5f + 24.0f));
    }

    void paint (juce::Graphics& g) override
    {
        // One surface, the fairy lights along the top, nothing else: the unit is the focus.
        const auto all = getLocalBounds().toFloat();
        cache.draw (g, getLocalBounds(), {}, [&] (juce::Graphics& cg) { bedroom::minimalRoom (cg, all); });
    }

private:
    SmootherUnit unit;
    PaintCache cache;
};

} // namespace stompbox::ui
