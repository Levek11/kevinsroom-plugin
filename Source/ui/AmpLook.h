#pragma once

// A realistic amp, drawn in code. Pebbled black tolex, glossy corner caps,
// gold piping, a brushed-gold control plate, diamond grille cloth, a cast metal
// badge, a leather strap handle, cream chickenhead knobs and a red jewel lamp.
// Light comes from the top-left, same as the pedals.

#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include <cmath>
#include "StompLookAndFeel.h"

namespace stompbox::ui::amplook
{

constexpr float px = 2.0f;   // texture pixels per UI pixel

/** How strong the amp's lighting gradients are (1 = the original look). */
inline float lighting = 0.3f;

/** Pebbled tolex: thousands of tiny bumps, each lit top-left. Cached per size. */
inline const juce::Image& tolex (float w, float h)
{
    static std::map<juce::String, juce::Image> cache;
    const auto key = juce::String (w) + "x" + juce::String (h);
    if (auto it = cache.find (key); it != cache.end()) return it->second;

    const int W = juce::roundToInt (w * px), H = juce::roundToInt (h * px);
    juce::Image img (juce::Image::ARGB, W, H, true);
    juce::Random rng (1987);
    {
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < H; ++y)
            for (int x = 0; x < W; ++x)
            {
                const float d = 0.05f * (rng.nextFloat() * 2.0f - 1.0f);
                bd.setPixelColour (x, y, d > 0 ? juce::Colours::white.withAlpha (d) : juce::Colours::black.withAlpha (-d));
            }
    }
    juce::Graphics g (img);
    const int bumps = (int) (w * h * 0.55f);
    for (int i = 0; i < bumps; ++i)
    {
        const float x = rng.nextFloat() * (float) W, y = rng.nextFloat() * (float) H;
        const float r = (0.9f + rng.nextFloat() * 1.6f) * px;
        g.setColour (juce::Colours::black.withAlpha (0.16f));
        g.fillEllipse (x + r * 0.35f, y + r * 0.35f, r, r);
        g.setColour (juce::Colours::white.withAlpha (0.07f + rng.nextFloat() * 0.05f));
        g.fillEllipse (x - r * 0.15f, y - r * 0.15f, r * 0.8f, r * 0.8f);
    }
    return cache.emplace (key, img).first->second;
}

/** Fine horizontal brushing for the control plate. */
inline const juce::Image& brushed (float w, float h)
{
    static std::map<juce::String, juce::Image> cache;
    const auto key = juce::String (w) + "x" + juce::String (h);
    if (auto it = cache.find (key); it != cache.end()) return it->second;
    const int W = juce::roundToInt (w * px), H = juce::roundToInt (h * px);
    juce::Image img (juce::Image::ARGB, W, H, true);
    juce::Random rng (2003);
    std::vector<float> row ((size_t) H);
    for (auto& v : row) v = rng.nextFloat() * 2.0f - 1.0f;
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
    for (int y = 0; y < H; ++y)
    {
        float streak = 0.0f;
        for (int x = 0; x < W; ++x)
        {
            if (x % 60 == 0) streak = rng.nextFloat();
            const float d = 0.07f * row[(size_t) y] * (0.4f + 0.6f * streak) + 0.02f * (rng.nextFloat() * 2.0f - 1.0f);
            bd.setPixelColour (x, y, d > 0 ? juce::Colours::white.withAlpha (d) : juce::Colours::black.withAlpha (-d));
        }
    }
    return cache.emplace (key, img).first->second;
}

inline void drawTexture (juce::Graphics& g, const juce::Image& img, juce::Rectangle<float> r)
{
    g.drawImageTransformed (img, juce::AffineTransform::scale (1.0f / px).translated (r.getX(), r.getY()));
}

/** Gold welt piping: a little tube, lit on top. */
inline void piping (juce::Graphics& g, juce::Rectangle<float> r, float corner, float t = 3.2f)
{
    juce::Path p; p.addRoundedRectangle (r, corner);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.strokePath (p, juce::PathStrokeType (t + 1.2f), juce::AffineTransform::translation (0.6f, 1.2f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff3e2b0), r.getX(), r.getY(), juce::Colour (0xff8f7442), r.getRight(), r.getBottom(), false));
    g.strokePath (p, juce::PathStrokeType (t));
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.strokePath (p, juce::PathStrokeType (t * 0.3f), juce::AffineTransform::translation (-0.4f, -0.6f));
}

inline void piping (juce::Graphics& g, juce::Line<float> l, float t = 3.2f)
{
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawLine (l.getStartX() + 0.6f, l.getStartY() + 1.2f, l.getEndX() + 0.6f, l.getEndY() + 1.2f, t + 1.2f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff3e2b0), 0.0f, l.getStartY() - t * 0.5f, juce::Colour (0xff8f7442), 0.0f, l.getStartY() + t * 0.5f, false));
    g.drawLine (l, t);
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawLine (l.getStartX(), l.getStartY() - t * 0.25f, l.getEndX(), l.getEndY() - t * 0.25f, t * 0.3f);
}

inline void screw (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour metal)
{
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c).translated (0.4f, 0.8f));
    g.setGradientFill (juce::ColourGradient (metal.brighter (0.6f), c.x - r, c.y - r, metal.darker (0.6f), c.x + r, c.y + r, false));
    g.fillEllipse (juce::Rectangle<float> (r * 2, r * 2).withCentre (c));
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawLine (c.x - r * 0.65f, c.y + r * 0.2f, c.x + r * 0.65f, c.y - r * 0.2f, r * 0.35f);
}

/** Glossy black corner cap with a brass screw. `corner` 0..3 = TL, TR, BL, BR. */
inline void cornerCap (juce::Graphics& g, juce::Rectangle<float> amp, int corner, float size = 34.0f)
{
    const bool right = corner == 1 || corner == 3, bottom = corner >= 2;
    const juce::Point<float> o (right ? amp.getRight() : amp.getX(), bottom ? amp.getBottom() : amp.getY());
    const float sx = right ? -1.0f : 1.0f, sy = bottom ? -1.0f : 1.0f;
    juce::Path cap;
    cap.startNewSubPath (o.x, o.y + sy * size);
    cap.lineTo (o.x, o.y + sy * 9.0f);
    cap.quadraticTo (o.x, o.y, o.x + sx * 9.0f, o.y);
    cap.lineTo (o.x + sx * size, o.y);
    cap.quadraticTo (o.x + sx * size * 0.55f, o.y + sy * size * 0.45f, o.x, o.y + sy * size);
    cap.closeSubPath();
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillPath (cap, juce::AffineTransform::translation (1.0f, 2.0f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a3a3e), o.x - 6.0f, o.y - 6.0f, juce::Colour (0xff050506), o.x + sx * size, o.y + sy * size, false));
    g.fillPath (cap);
    // specular
    g.setColour (juce::Colours::white.withAlpha (bottom ? 0.12f : 0.32f));
    juce::Path spec;
    spec.startNewSubPath (o.x + sx * 3.0f, o.y + sy * size * 0.55f);
    spec.quadraticTo (o.x + sx * 3.0f, o.y + sy * 3.0f, o.x + sx * size * 0.55f, o.y + sy * 3.0f);
    g.strokePath (spec, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    screw (g, { o.x + sx * 11.0f, o.y + sy * 11.0f }, 2.6f, juce::Colour (0xffc9a45a));
}

/** Diamond grille cloth: woven maroon base with red and gold-green diamond threads. */
inline void grilleCloth (juce::Graphics& g, juce::Rectangle<float> r)
{
    static std::map<juce::String, juce::Image> cache;
    const auto key = juce::String (r.getWidth()) + "x" + juce::String (r.getHeight());
    auto it = cache.find (key);
    if (it == cache.end())
    {
        const int W = juce::roundToInt (r.getWidth() * px), H = juce::roundToInt (r.getHeight() * px);
        juce::Image img (juce::Image::ARGB, W, H, true);
        juce::Random rng (1960);
        {
            juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
            const juce::Colour base (0xff6b3229);
            for (int y = 0; y < H; ++y)
                for (int x = 0; x < W; ++x)
                {
                    // tight basket weave + fibre noise
                    const bool over = ((x / 3) + (y / 3)) % 2 == 0;
                    float v = (over ? 0.06f : -0.06f) + 0.08f * (rng.nextFloat() - 0.5f);
                    if ((over && y % 3 == 0) || (! over && x % 3 == 0)) v -= 0.08f;
                    bd.setPixelColour (x, y, v > 0 ? base.brighter (v) : base.darker (-v * 1.4f));
                }
        }
        juce::Graphics gg (img);
        gg.addTransform (juce::AffineTransform::scale (px));
        const float w = r.getWidth(), h = r.getHeight();
        const float pitch = 30.0f, slope = 1.7f;   // tall diamonds
        auto family = [&] (float dir, juce::Colour c1, juce::Colour c2)
        {
            for (float x0 = -h / slope - pitch; x0 < w + h / slope + pitch; x0 += pitch)
            {
                const juce::Line<float> l (x0, 0.0f, x0 + dir * h / slope, h);
                gg.setColour (c1);
                gg.drawLine (l, 1.0f);
                gg.setColour (c2.withAlpha (0.9f));
                gg.drawLine (l.getStartX() + 1.4f, l.getStartY(), l.getEndX() + 1.4f, l.getEndY(), 0.8f);
            }
        };
        family (1.0f,  juce::Colour (0xffd0594a), juce::Colour (0xffb3bb7e));
        family (-1.0f, juce::Colour (0xffd0594a), juce::Colour (0xffb3bb7e));
        it = cache.emplace (key, img).first;
    }
    drawTexture (g, it->second, r);

    // depth: the speakers behind push the cloth out a touch; light falls off towards the bottom
    for (float cx : { r.getX() + r.getWidth() * 0.3f, r.getX() + r.getWidth() * 0.7f })
    {
        const float rad = r.getHeight() * 0.42f;
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.035f * lighting), cx - rad * 0.3f, r.getCentreY() - rad * 0.3f,
                                                 juce::Colours::black.withAlpha (0.1f * lighting), cx + rad, r.getCentreY() + rad, true));
        g.fillEllipse (juce::Rectangle<float> (rad * 2, rad * 2).withCentre ({ cx, r.getCentreY() + 6.0f }));
    }
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.06f * lighting), r.getX(), r.getY(),
                                             juce::Colours::black.withAlpha (0.2f * lighting), r.getX() + r.getWidth() * 0.3f, r.getBottom(), false));
    g.fillRect (r);
    // inner shadow under the top piping
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.45f), 0.0f, r.getY(), juce::Colours::black.withAlpha (0.0f), 0.0f, r.getY() + 12.0f, false));
    g.fillRect (r.withHeight (12.0f));
}

/** Cast metal badge lettering: gold with a dark edge and a drop shadow. */
inline void badge (juce::Graphics& g, const juce::String& text, juce::Font font, juce::Point<float> topLeft)
{
    juce::GlyphArrangement ga;
    ga.addLineOfText (font, text, topLeft.x, topLeft.y + font.getAscent());
    juce::Path p;
    ga.createPath (p);
    const auto b = p.getBounds();
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillPath (p, juce::AffineTransform::translation (1.5f, 2.5f));
    g.setColour (juce::Colour (0xff3b2a10));
    g.strokePath (p, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::ColourGradient gold (juce::Colour (0xfffff1c2), b.getX(), b.getY(), juce::Colour (0xff8c6a2a), b.getX(), b.getBottom(), false);
    gold.addColour (0.45, juce::Colour (0xffe1bf6c));
    gold.addColour (0.55, juce::Colour (0xffa9843b));
    g.setGradientFill (gold);
    g.fillPath (p);
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.strokePath (p, juce::PathStrokeType (0.5f), juce::AffineTransform::translation (-0.4f, -0.5f));
}

/** Black leather strap handle with chrome end caps, sitting on top of the cab. */
inline void handle (juce::Graphics& g, juce::Point<float> centreTop, float width)
{
    const float x0 = centreTop.x - width * 0.5f, x1 = centreTop.x + width * 0.5f, y = centreTop.y;
    juce::Path strap;
    strap.startNewSubPath (x0 + 10.0f, y);
    strap.cubicTo (x0 + 18.0f, y - 30.0f, x1 - 18.0f, y - 30.0f, x1 - 10.0f, y);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.strokePath (strap, juce::PathStrokeType (10.0f), juce::AffineTransform::translation (2.0f, 3.0f));
    g.setColour (juce::Colour (0xff111113));
    g.strokePath (strap, juce::PathStrokeType (10.0f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
    g.setColour (juce::Colours::white.withAlpha (0.16f));
    g.strokePath (strap, juce::PathStrokeType (2.0f), juce::AffineTransform::translation (0.0f, -2.6f));
    // stitching
    juce::Path dashed;
    const float dashes[] = { 2.0f, 2.0f };
    juce::PathStrokeType (0.6f).createDashedStroke (dashed, strap, dashes, 2, juce::AffineTransform::translation (0.0f, 3.2f));
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.fillPath (dashed);
    for (float x : { x0 + 6.0f, x1 - 20.0f })
    {
        const auto plate = juce::Rectangle<float> (x, y - 6.0f, 14.0f, 9.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff0f0f0), plate.getX(), plate.getY(), juce::Colour (0xff60636a), plate.getRight(), plate.getBottom(), false));
        g.fillRoundedRectangle (plate, 2.5f);
        screw (g, plate.getCentre(), 1.8f, juce::Colour (0xffa0a4aa));
    }
}

/** Red jewel pilot lamp in a chrome bezel. */
inline void jewelLamp (juce::Graphics& g, juce::Point<float> c, float r, bool on)
{
    const auto bez = juce::Rectangle<float> (r * 2.6f, r * 2.6f).withCentre (c);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (bez.translated (0.6f, 1.4f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfff4f4f4), bez.getX(), bez.getY(), juce::Colour (0xff55585e), bez.getRight(), bez.getBottom(), false));
    g.fillEllipse (bez);
    if (on)
    {
        g.setColour (juce::Colour (0xffff3b2e).withAlpha (0.28f));
        g.fillEllipse (bez.expanded (r * 1.2f));
    }
    const auto jewel = juce::Rectangle<float> (r * 2, r * 2).withCentre (c);
    g.setGradientFill (juce::ColourGradient (on ? juce::Colour (0xffffb0a0) : juce::Colour (0xff8a2a24), c.x - r * 0.3f, c.y - r * 0.3f,
                                             on ? juce::Colour (0xffc0160e) : juce::Colour (0xff3a0b09), c.x + r, c.y + r, true));
    g.fillEllipse (jewel);
    // facets
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    for (int k = 0; k < 6; ++k)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) k / 6.0f;
        g.drawLine (c.x, c.y, c.x + std::cos (a) * r, c.y + std::sin (a) * r, 0.5f);
    }
    g.setColour (juce::Colours::white.withAlpha (0.85f));
    g.fillEllipse (juce::Rectangle<float> (r * 0.6f, r * 0.45f).withCentre ({ c.x - r * 0.35f, c.y - r * 0.4f }));
}

inline void chickenheadFace (juce::Graphics& g, juce::Point<float> c, float r, float angle)
{
    const juce::Colour cream (0xffeee3c6), shade (0xff9f9172);
    // skirt
    const auto skirt = juce::Rectangle<float> (r * 1.8f, r * 1.8f).withCentre (c);
    g.setGradientFill (juce::ColourGradient (cream.brighter (0.1f), skirt.getX(), skirt.getY(), shade, skirt.getRight(), skirt.getBottom(), false));
    g.fillEllipse (skirt);
    for (int k = 0; k < 28; ++k)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) k / 28.0f + angle;   // flutes turn with the knob
        g.setColour (juce::Colours::black.withAlpha (0.12f));
        g.drawLine (c.x + std::cos (a) * r * 0.72f, c.y + std::sin (a) * r * 0.72f, c.x + std::cos (a) * r * 0.9f, c.y + std::sin (a) * r * 0.9f, 0.7f);
    }
    // the chickenhead pointer body
    juce::Path head;
    head.startNewSubPath (0.0f, -r * 1.02f);
    head.cubicTo (r * 0.22f, -r * 1.0f, r * 0.5f, -r * 0.2f, r * 0.55f, r * 0.25f);
    head.cubicTo (r * 0.58f, r * 0.62f, -r * 0.58f, r * 0.62f, -r * 0.55f, r * 0.25f);
    head.cubicTo (-r * 0.5f, -r * 0.2f, -r * 0.22f, -r * 1.0f, 0.0f, -r * 1.02f);
    head.closeSubPath();
    const auto xf = juce::AffineTransform::rotation (angle).translated (c.x, c.y);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillPath (head, xf.translated (r * 0.06f, r * 0.12f));
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffffaea), c.x - r * 0.5f, c.y - r * 0.6f, shade.darker (0.1f), c.x + r * 0.6f, c.y + r * 0.7f, false));
    g.fillPath (head, xf);
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.strokePath (head, juce::PathStrokeType (0.6f), xf);
    // engraved pointer line
    g.setColour (juce::Colour (0xff3a3226));
    juce::Path line; line.startNewSubPath (0.0f, -r * 0.92f); line.lineTo (0.0f, -r * 0.35f);
    g.strokePath (line, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded), xf);
    // glint (fixed light)
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.fillEllipse (juce::Rectangle<float> (r * 0.5f, r * 0.3f).withCentre ({ c.x - r * 0.25f, c.y - r * 0.3f }));
}

/** Cream bakelite chickenhead knob on a fluted skirt, with a little height:
    the skirt's side shows below it and it casts a shadow onto the plate. */
inline void chickenhead (juce::Graphics& g, juce::Point<float> c, float r, float angle)
{
    const juce::Colour cream (0xffeee3c6), shade (0xff9f9172);
    const float lift = r * 0.3f;
    const auto base = juce::Rectangle<float> (r * 1.8f, r * 1.8f).withCentre (c);
    g.setColour (juce::Colours::black.withAlpha (0.26f));
    g.fillEllipse (base.expanded (r * 0.2f).translated (r * 0.25f, r * 0.3f));
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (base.expanded (r * 0.04f).translated (r * 0.05f, r * 0.08f));
    juce::Path side;
    side.addRectangle (base.getX(), c.y - lift, base.getWidth(), lift);
    side.addEllipse (base);
    juce::ColourGradient sg (shade, base.getX(), 0.0f, shade.darker (0.7f), base.getRight(), 0.0f, false);
    sg.addColour (0.25, cream.darker (0.05f));
    sg.addColour (0.6, shade.darker (0.15f));
    g.setGradientFill (sg);
    g.fillPath (side);
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (side);
        const float step = juce::MathConstants<float>::pi / 18.0f;
        const float phase = std::fmod (angle + 10.0f * juce::MathConstants<float>::twoPi, step);
        for (int k = 0; k <= 19; ++k)   // flutes running down the skirt, sliding round as it turns
        {
            const float th = -juce::MathConstants<float>::halfPi + step * (float) k - phase;
            if (th <= -juce::MathConstants<float>::halfPi || th >= juce::MathConstants<float>::halfPi) continue;
            const float xk = c.x + std::sin (th) * r * 0.9f;
            g.setColour (juce::Colours::black.withAlpha (0.2f));
            g.drawLine (xk, c.y - lift, xk, c.y + std::cos (th) * r * 0.9f, 0.8f);
        }
    }
    chickenheadFace (g, c.translated (0.0f, -lift), r, angle);
}

/** LookAndFeel for the amp's rotary sliders: a chickenhead. */
/** Room around each amp knob for its shadow, which falls down and to the right. */
constexpr int knobShadowPad = 14;

struct AmpKnobLookAndFeel : juce::LookAndFeel_V4
{
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override
    {
        // The slider is padded on both sides and below so the shadow isn't clipped; the knob sits in the middle-top.
        const auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h)
                           .withTrimmedLeft ((float) knobShadowPad).withTrimmedRight ((float) knobShadowPad).withTrimmedBottom ((float) knobShadowPad);
        const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.42f;
        // tick dots around the knob, engraved in the plate
        for (int k = 0; k <= 10; ++k)
        {
            const float a = a0 + (a1 - a0) * (float) k / 10.0f;
            const juce::Point<float> p (r.getCentreX() + std::sin (a) * rad * 1.2f, r.getCentreY() - std::cos (a) * rad * 1.2f);
            g.setColour (juce::Colour (0xff2a2112).withAlpha (0.9f));
            g.fillEllipse (juce::Rectangle<float> (2.4f, 2.4f).withCentre (p));   // a little bolder
        }
        chickenhead (g, r.getCentre(), rad * 0.92f, a0 + pos * (a1 - a0));
    }
};

inline AmpKnobLookAndFeel& knobLnF() { static AmpKnobLookAndFeel l; return l; }

} // namespace stompbox::ui::amplook
