#pragma once

// "Kevin's Room": the late-night 90s/2000s bedroom look. Everything drawn in
// code: carpet, rugs, a homemade plywood board, taped-up flyers for made-up
// bands, fairy lights, a red neon sign, a particle-board shelf.

#include <juce_gui_basics/juce_gui_basics.h>
#include "StompLookAndFeel.h"
#include <cstdlib>
#include <map>

namespace stompbox::ui::bedroom
{

const juce::Colour neon { 0xffff3b3b }, warm { 0xffffc98a }, ink { 0xff141214 };

/** Tidy room: hides the set dressing. The room is already pared back, so it's always off for now. */
inline bool tidy() { return false; }

/** Backlit LCD (green, like a 2003 multi-effects unit). Returns the ink colour for text. */
inline juce::Colour lcd (juce::Graphics& g, juce::Rectangle<float> r, float corner = 2.5f)
{
    g.setColour (juce::Colour (0xff0b0d0a));
    g.fillRoundedRectangle (r.expanded (1.5f), corner + 1.0f);
    juce::ColourGradient grad (juce::Colour (0xffb5e48c), r.getCentreX(), r.getCentreY(), juce::Colour (0xff6fa64a), r.getX(), r.getY(), true);
    g.setGradientFill (grad);
    g.fillRoundedRectangle (r, corner);
    // pixel grid
    g.setColour (juce::Colour (0xff4f7f34).withAlpha (0.18f));
    for (float x = r.getX() + 1.0f; x < r.getRight(); x += 1.6f) g.drawVerticalLine ((int) x, r.getY(), r.getBottom());
    for (float y = r.getY() + 1.0f; y < r.getBottom(); y += 1.6f) g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawRoundedRectangle (r, corner, 0.8f);
    return juce::Colour (0xff17260f);
}

/** A yellow sticky note with a handwritten hint. */
inline void stickyNote (juce::Graphics& g, juce::Rectangle<float> r, float angle, const juce::String& text)
{
    juce::Graphics::ScopedSaveState s (g);
    g.addTransform (juce::AffineTransform::rotation (angle, r.getCentreX(), r.getCentreY()));
    juce::DropShadow (juce::Colours::black.withAlpha (0.5f), 10, { 2, 5 }).drawForRectangle (g, r.toNearestInt());
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffbe78a), r.getX(), r.getY(), juce::Colour (0xffe9cf5c), r.getRight(), r.getBottom(), false));
    g.fillRect (r);
    g.setColour (juce::Colour (0xff1d1a2a));
    g.setFont (Fonts::lettering (15.0f));
    g.drawFittedText (text, r.reduced (12.0f, 8.0f).toNearestInt(), juce::Justification::centredLeft, 3, 0.9f);
    g.setColour (juce::Colours::black.withAlpha (0.06f));
    g.fillRect (r.withTop (r.getBottom() - 6.0f));
}

/** Embossed label-maker tape: raised white letters on black plastic. */
inline void labelTape (juce::Graphics& g, juce::Point<float> c, const juce::String& text)
{
    const auto font = juce::Font (juce::FontOptions (Fonts::ui (11.0f).getTypefacePtr()).withHeight (15.0f));
    const float w = juce::GlyphArrangement::getStringWidth (font, text) + 26.0f;
    auto r = juce::Rectangle<float> (w, 26.0f).withCentre (c);
    juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 8, { 0, 3 }).drawForRectangle (g, r.toNearestInt());
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff26242a), 0.0f, r.getY(), juce::Colour (0xff0f0e11), 0.0f, r.getBottom(), false));
    g.fillRect (r);
    g.setColour (juce::Colours::white.withAlpha (0.06f));
    g.drawHorizontalLine ((int) r.getY() + 1, r.getX(), r.getRight());
    g.setFont (font);
    g.setColour (juce::Colours::black.withAlpha (0.8f));
    g.drawText (text, r.translated (0.0f, 1.2f), juce::Justification::centred);
    g.setColour (juce::Colour (0xfff4f1ec));
    g.drawText (text, r, juce::Justification::centred);
}

/** A burned CD-R, Sharpie label on the top. */
inline void burnedCD (juce::Graphics& g, juce::Point<float> c, float radius, const juce::String& label, bool empty)
{
    auto disc = juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c);
    if (empty)
    {
        g.setColour (juce::Colours::white.withAlpha (0.15f));
        g.drawEllipse (disc, 1.5f);
        g.drawEllipse (disc.reduced (radius * 0.72f), 1.5f);
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        g.setFont (Fonts::lettering (14.0f));
        g.drawText (label, disc.reduced (radius * 0.18f, radius * 0.38f).translated (0.0f, -radius * 0.42f), juce::Justification::centred);
        return;
    }
    {
        juce::Path round; round.addEllipse (disc);
        juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 10, { 0, 4 }).drawForPath (g, round);
    }
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffdedbe4), disc.getX(), disc.getY(), juce::Colour (0xff9e9aa8), disc.getRight(), disc.getBottom(), false));
    g.fillEllipse (disc);
    // rainbow sheen
    const juce::Colour sheen[] = { juce::Colour (0x40ff7ab8), juce::Colour (0x4060d0ff), juce::Colour (0x40a6ff6a), juce::Colour (0x40ffe066) };
    for (int i = 0; i < 4; ++i)
    {
        juce::Path wedge;
        wedge.addPieSegment (disc.reduced (2.0f), 0.4f + i * 0.35f, 0.7f + i * 0.35f, 0.36f);
        g.setColour (sheen[i]);
        g.fillPath (wedge);
    }
    g.setColour (juce::Colour (0xfff3f0ea));
    g.fillEllipse (disc.reduced (radius * 0.12f).withTrimmedBottom (radius * 0.0f));   // printable top
    g.setColour (juce::Colour (0xffcfcbd2));
    g.fillEllipse (disc.reduced (radius * 0.66f));
    g.setColour (juce::Colour (0xff1a181d));
    g.fillEllipse (disc.reduced (radius * 0.82f));
    g.setColour (juce::Colour (0xff141218));
    g.setFont (Fonts::lettering (radius * 0.3f));
    g.drawFittedText (label, disc.reduced (radius * 0.28f, radius * 0.3f).withHeight (radius * 0.5f).toNearestInt(), juce::Justification::centred, 2);
}

/** Coiled, worn cable texture along a path (drawn after the cable itself). */
inline void coils (juce::Graphics& g, const juce::Path& p)
{
    juce::PathFlatteningIterator it (p, {}, 0.5f);
    float acc = 0.0f;
    while (it.next())
    {
        const juce::Point<float> a { it.x1, it.y1 }, b { it.x2, it.y2 };
        const float len = a.getDistanceFrom (b);
        if (len <= 0.0f) continue;
        const auto dir = (b - a) / len;
        const juce::Point<float> n { -dir.y, dir.x };
        for (acc += len; acc >= 5.0f; acc -= 5.0f)
        {
            const auto m = b - dir * (acc - 5.0f);
            g.setColour (juce::Colours::white.withAlpha (0.10f));
            g.drawLine ({ m + n * 2.6f + dir * 1.0f, m - n * 2.6f - dir * 1.0f }, 1.0f);
        }
    }
}

/** Disposable-camera date stamp. */
inline void dateStamp (juce::Graphics& g, juce::Point<float> bottomRight, const juce::String& text)
{
    const auto font = juce::Font (juce::FontOptions (Fonts::ui (11.0f).getTypefacePtr()).withHeight (17.0f));
    auto r = juce::Rectangle<float> (130.0f, 22.0f).withBottomY (bottomRight.y).withRightX (bottomRight.x);
    g.setFont (font);
    g.setColour (juce::Colour (0xffff7a1a).withAlpha (0.35f));
    for (float dx : { -1.0f, 1.0f }) g.drawText (text, r.translated (dx, 0.0f), juce::Justification::centredRight);
    g.setColour (juce::Colour (0xffffa04a));
    g.drawText (text, r, juce::Justification::centredRight);
}

inline void grain (juce::Graphics& g, juce::Rectangle<float> r, int seed, float amount = 0.05f, int count = 6000)
{
    juce::Random rnd (seed);
    for (int i = 0; i < count; ++i)
    {
        const float x = r.getX() + rnd.nextFloat() * r.getWidth(), y = r.getY() + rnd.nextFloat() * r.getHeight();
        g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (amount * rnd.nextFloat()));
        g.fillRect (x, y, 1.0f + rnd.nextFloat(), 1.0f + rnd.nextFloat());
    }
}

inline void glow (juce::Graphics& g, juce::Point<float> c, float radius, juce::Colour col, float alpha)
{
    juce::ColourGradient grad (col.withAlpha (alpha), c.x, c.y, col.withAlpha (0.0f), c.x + radius, c.y, true);
    g.setGradientFill (grad);
    g.fillEllipse (juce::Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c));
}

inline void vignette (juce::Graphics& g, juce::Rectangle<float> r, float strength = 0.65f)
{
    juce::ColourGradient grad (juce::Colours::transparentBlack, r.getCentreX(), r.getCentreY(),
                               juce::Colours::black.withAlpha (strength), r.getX(), r.getY(), true);
    grad.addColour (0.55, juce::Colours::transparentBlack);
    g.setGradientFill (grad);
    g.fillRect (r);
}

/** A strip of tape, slightly crooked, with torn ends. */
inline void tape (juce::Graphics& g, juce::Point<float> c, float w, float h, float angle, juce::Colour col, int seed)
{
    juce::Random rnd (seed);
    juce::Path p;
    const int teeth = 5;
    p.startNewSubPath (-w * 0.5f, -h * 0.5f);
    p.lineTo (w * 0.5f, -h * 0.5f);
    for (int i = 1; i <= teeth; ++i) p.lineTo (w * 0.5f + (rnd.nextFloat() - 0.5f) * 3.0f, -h * 0.5f + h * (float) i / teeth);
    p.lineTo (-w * 0.5f, h * 0.5f);
    for (int i = teeth - 1; i >= 0; --i) p.lineTo (-w * 0.5f + (rnd.nextFloat() - 0.5f) * 3.0f, -h * 0.5f + h * (float) i / teeth);
    p.closeSubPath();
    p.applyTransform (juce::AffineTransform::rotation (angle).translated (c));
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillPath (p, juce::AffineTransform::translation (0.0f, 1.5f));
    g.setColour (col);
    g.fillPath (p);
}

inline void maskingTape (juce::Graphics& g, juce::Point<float> c, float w, float angle, int seed)
{
    tape (g, c, w, 14.0f, angle, juce::Colour (0xd9e6d9b5), seed);
}

/** A flyer for a made-up band, taped to the wall. */
inline void flyer (juce::Graphics& g, juce::Rectangle<float> r, float angle, const juce::String& band, const juce::String& line2,
                   juce::Colour paper, juce::Colour inkCol, juce::Colour accent, int style, int seed)
{
    juce::Graphics::ScopedSaveState s (g);
    g.addTransform (juce::AffineTransform::rotation (angle, r.getCentreX(), r.getCentreY()));
    juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 10, { 2, 4 }).drawForRectangle (g, r.toNearestInt());
    g.setColour (paper);
    g.fillRect (r);
    juce::Random rnd (seed);
    auto inner = r.reduced (r.getWidth() * 0.07f);

    if (style == 0)   // big halftone circle + title
    {
        auto art = inner.removeFromTop (inner.getHeight() * 0.62f);
        g.setColour (accent);
        g.fillRect (art);
        g.setColour (inkCol);
        for (float y = art.getY(); y < art.getBottom(); y += 6.0f)
            for (float x = art.getX(); x < art.getRight(); x += 6.0f)
            {
                const float d = art.getCentre().getDistanceFrom ({ x, y }) / (art.getWidth() * 0.5f);
                const float rr = juce::jlimit (0.0f, 2.8f, 2.8f * (1.0f - d));
                g.fillEllipse (x - rr, y - rr, rr * 2.0f, rr * 2.0f);
            }
    }
    else if (style == 1)   // stark photo-ish block
    {
        auto art = inner.removeFromTop (inner.getHeight() * 0.6f);
        g.setGradientFill (juce::ColourGradient (inkCol, art.getX(), art.getY(), accent.darker (0.6f), art.getRight(), art.getBottom(), false));
        g.fillRect (art);
        g.setColour (paper.withAlpha (0.8f));   // a silhouette
        g.fillEllipse (juce::Rectangle<float> (art.getWidth() * 0.32f, art.getWidth() * 0.32f).withCentre ({ art.getCentreX(), art.getY() + art.getHeight() * 0.38f }));
        g.fillRoundedRectangle (juce::Rectangle<float> (art.getWidth() * 0.6f, art.getHeight() * 0.4f).withCentre ({ art.getCentreX(), art.getBottom() - art.getHeight() * 0.12f }), 10.0f);
        grain (g, art, seed, 0.25f, (int) (art.getWidth() * art.getHeight() * 0.2f));
    }
    else   // type-only gig flyer
    {
        g.setColour (accent);
        g.fillRect (inner.removeFromTop (6.0f));
        inner.removeFromTop (4.0f);
    }

    g.setColour (inkCol);
    const float titleH = style == 2 ? r.getWidth() * 0.26f : r.getWidth() * 0.18f;
    g.setFont (Fonts::lettering (titleH));
    g.drawFittedText (band, inner.removeFromTop (style == 2 ? titleH * 2.2f : titleH * 1.1f).toNearestInt(), juce::Justification::centred, 2, 0.8f);
    g.setColour (style == 2 ? accent : inkCol.withAlpha (0.75f));
    g.setFont (Fonts::lettering (r.getWidth() * 0.085f));
    g.drawFittedText (line2, inner.toNearestInt(), juce::Justification::centredTop, 3, 0.8f);
    grain (g, r, seed + 7, 0.08f, (int) (r.getWidth() * r.getHeight() * 0.06f));
    g.setColour (juce::Colours::black.withAlpha (0.32f));   // set dressing stays dimmer than the gear
    g.fillRect (r);

    // tape at the top corners (sometimes just one)
    maskingTape (g, { r.getX() + 6.0f, r.getY() + 2.0f }, 30.0f, -0.7f, seed + 1);
    if (rnd.nextFloat() > 0.3f) maskingTape (g, { r.getRight() - 6.0f, r.getY() + 2.0f }, 30.0f, 0.7f, seed + 2);
}

/** Fairy lights hanging in a few sagging loops along y. */
inline void fairyLights (juce::Graphics& g, float x0, float x1, float y, float sag, int bulbsPerLoop, int loops)
{
    const float loopW = (x1 - x0) / (float) loops;
    juce::Path wire;
    for (int l = 0; l < loops; ++l)
    {
        const float a = x0 + loopW * l, b = a + loopW;
        if (l == 0) wire.startNewSubPath (a, y);
        wire.quadraticTo ((a + b) * 0.5f, y + sag * 2.0f, b, y);
    }
    g.setColour (juce::Colour (0xff0e0c0d));
    g.strokePath (wire, juce::PathStrokeType (1.4f));
    g.setColour (juce::Colour (0xfff0d8b0).withAlpha (0.18f));   // the lit wire, so it reads on any wall
    g.strokePath (wire, juce::PathStrokeType (0.6f), juce::AffineTransform::translation (0.0f, -0.6f));
    for (int l = 0; l < loops; ++l)
        for (int k = 0; k < bulbsPerLoop; ++k)
        {
            const float t = ((float) k + 0.5f) / bulbsPerLoop;
            const float a = x0 + loopW * l;
            const float x = a + loopW * t;
            const float yy = y + sag * 4.0f * t * (1.0f - t);
            glow (g, { x, yy + 3.0f }, 20.0f, warm, 0.2f);
            g.setColour (juce::Colour (0xfffff1d6));
            g.fillEllipse (x - 2.6f, yy + 0.5f, 5.2f, 6.5f);
        }
}

/** A red neon sign (glow first, then the tube). */
inline void neonSign (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& line1, const juce::String& line2)
{
    glow (g, r.getCentre(), r.getWidth() * 0.85f, neon, 0.42f);
    auto font = Fonts::lettering (r.getHeight() * 0.38f);
    for (int pass = 0; pass < 3; ++pass)
    {
        const float a = pass == 0 ? 0.35f : pass == 1 ? 0.7f : 1.0f;
        const float off = pass == 0 ? 3.0f : pass == 1 ? 1.5f : 0.0f;
        g.setColour (pass == 2 ? juce::Colour (0xffffe2dc) : neon.withAlpha (a));
        g.setFont (font);
        for (float dx : { -off, off })
        {
            g.drawText (line1, r.withHeight (r.getHeight() * 0.5f).translated (dx, 0.0f), juce::Justification::centred);
            g.drawText (line2, r.withTrimmedTop (r.getHeight() * 0.5f).translated (dx, 0.0f), juce::Justification::centred);
            if (off == 0.0f) break;
        }
    }
}

struct Flyer { float x, y, w, h, a; const char* band; const char* sub; juce::uint32 paper, ink, accent; int style; };

inline const Flyer* defaultFlyers (int& count)
{
    static const Flyer f[] = {
        { 0.02f, 0.10f, 120, 160, -0.05f, "SOFT RIOT", "LIVE AT THE GRANGE / ALL AGES / $5", 0xfff0e6d2, 0xff171415, 0xffc8322f, 0 },
        { 0.15f, 0.22f, 104, 138,  0.06f, "BASEMENT SAINTS", "NEW EP OUT NOW", 0xff191719, 0xffe9e2d4, 0xff7a1f22, 1 },
        { 0.78f, 0.08f, 112, 150,  0.04f, "THE LATE BUSES", "FRI / VFW HALL / DOORS 7", 0xffe8dcc4, 0xff1a1718, 0xffd23b33, 2 },
        { 0.88f, 0.26f, 100, 132, -0.07f, "HALF-LIFE KIDS", "ON TOUR SUMMER 2003", 0xff121113, 0xffeee6d6, 0xffb02a2a, 0 },
        { 0.66f, 0.18f,  86, 112, -0.03f, "NO PARKING", "SHOW TONIGHT", 0xffd9cfb8, 0xff151314, 0xff2f4a8a, 2 },
    };
    count = 5;
    return f;
}

/** Charcoal wall with fairy lights, taped-up flyers and (optionally) a neon sign. */
inline void wall (juce::Graphics& g, juce::Rectangle<float> r, const Flyer* flyers, int count, juce::Rectangle<float> neonArea)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2529), r.getX(), r.getY(), juce::Colour (0xff141215), r.getX(), r.getBottom(), false));
    g.fillRect (r);
    grain (g, r, 3, 0.05f, (int) (r.getWidth() * r.getHeight() * 0.02f));
    if (! neonArea.isEmpty() && ! tidy())
        neonSign (g, neonArea, "LOUD IS A", "FEELING");
    for (int i = 0; i < (tidy() ? 0 : count); ++i)
    {
        const auto& f = flyers[i];
        flyer (g, { r.getX() + f.x, r.getY() + f.y, f.w, f.h }, f.a, f.band, f.sub,
               juce::Colour (f.paper), juce::Colour (f.ink), juce::Colour (f.accent), f.style, 40 + i * 13);
    }
    if (! tidy()) fairyLights (g, r.getX() - 10.0f, r.getRight() + 10.0f, r.getY() + 10.0f, 18.0f, 7, juce::jmax (1, juce::roundToInt (r.getWidth() / 275.0f)));   // same loop size on every tab
}


/** Charcoal acoustic wedge foam: square panels, ridges alternating direction, lit from the top-left. */
inline juce::Image foamTexture (int W, int H)
{
    juce::Image img (juce::Image::ARGB, W, H, true);
    juce::Graphics g (img);
    const float tile = 72.0f;
    const int ridges = 4;
    const juce::Colour base (0xff1d1b1f);
    for (int ty = 0; ty * tile < (float) H; ++ty)
        for (int tx = 0; tx * tile < (float) W; ++tx)
        {
            const juce::Rectangle<float> t ((float) tx * tile, (float) ty * tile, tile, tile);
            const bool horizontal = (tx + ty) % 2 == 0;
            const float step = tile / (float) ridges;
            for (int r = 0; r < ridges; ++r)
            {
                // each ridge: a lit face rising to the peak, then a shaded face falling into the valley
                auto lit = horizontal ? juce::Rectangle<float> (t.getX(), t.getY() + r * step, tile, step * 0.5f)
                                      : juce::Rectangle<float> (t.getX() + r * step, t.getY(), step * 0.5f, tile);
                auto shade = horizontal ? lit.translated (0.0f, step * 0.5f) : lit.translated (step * 0.5f, 0.0f);
                const auto valley = base.darker (0.75f), peakLit = base.brighter (0.55f), peakShade = base.brighter (0.15f);
                if (horizontal)
                {
                    g.setGradientFill (juce::ColourGradient (valley, 0.0f, lit.getY(), peakLit, 0.0f, lit.getBottom(), false));
                    g.fillRect (lit);
                    g.setGradientFill (juce::ColourGradient (peakShade, 0.0f, shade.getY(), valley.darker (0.4f), 0.0f, shade.getBottom(), false));
                    g.fillRect (shade);
                }
                else
                {
                    g.setGradientFill (juce::ColourGradient (valley, lit.getX(), 0.0f, peakLit, lit.getRight(), 0.0f, false));
                    g.fillRect (lit);
                    g.setGradientFill (juce::ColourGradient (peakShade, shade.getX(), 0.0f, valley.darker (0.4f), shade.getRight(), 0.0f, false));
                    g.fillRect (shade);
                }
            }
            // seam between panels
            g.setColour (juce::Colours::black.withAlpha (0.55f));
            g.drawRect (t, 1.0f);
        }
    // open-cell pores
    juce::Random rng (77);
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::readWrite);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            auto c = bd.getPixelColour (x, y);
            const float n = rng.nextFloat();
            if (n < 0.08f) c = c.darker (0.6f);
            else if (n > 0.97f) c = c.brighter (0.25f);
            bd.setPixelColour (x, y, c);
        }
    return img;
}

/** Brick painted matte black: running bond, recessed mortar, a little lit edge on each brick. */
inline juce::Image brickTexture (int W, int H)
{
    juce::Image img (juce::Image::ARGB, W, H, true);
    juce::Graphics g (img);
    g.fillAll (juce::Colour (0xff0b0a0b));   // mortar, in shadow
    const float bw = 78.0f, bh = 26.0f, m = 4.0f;
    juce::Random rng (1999);
    for (int row = 0; row * bh < (float) H + bh; ++row)
    {
        const float off = (row % 2) * bw * 0.5f;
        for (float x = -bw + off; x < (float) W + bw; x += bw)
        {
            auto b = juce::Rectangle<float> (x + m * 0.5f, row * bh + m * 0.5f, bw - m, bh - m);
            const float v = (rng.nextFloat() - 0.5f) * 0.12f;
            const auto paint = juce::Colour (0xff1e1b1d).withMultipliedBrightness (1.0f + v);
            g.setGradientFill (juce::ColourGradient (paint.brighter (0.25f), b.getX(), b.getY(), paint.darker (0.35f), b.getRight(), b.getBottom(), false));
            g.fillRoundedRectangle (b, 2.0f);
            g.setColour (juce::Colours::white.withAlpha (0.10f));                 // lit top edge
            g.drawLine (b.getX() + 2.0f, b.getY() + 0.8f, b.getRight() - 2.0f, b.getY() + 0.8f, 1.0f);
            g.setColour (juce::Colours::black.withAlpha (0.45f));                 // shadow along the bottom
            g.drawLine (b.getX() + 2.0f, b.getBottom() - 0.6f, b.getRight() - 2.0f, b.getBottom() - 0.6f, 1.2f);
            // chips and pits under the paint
            for (int k = 0; k < 5; ++k)
            {
                g.setColour (juce::Colours::black.withAlpha (0.25f + rng.nextFloat() * 0.2f));
                const float r = 0.8f + rng.nextFloat() * 2.2f;
                g.fillEllipse (b.getX() + rng.nextFloat() * b.getWidth(), b.getY() + rng.nextFloat() * b.getHeight(), r, r * 0.8f);
            }
        }
    }
    juce::Image::BitmapData bd (img, juce::Image::BitmapData::readWrite);
    for (int y = 0; y < H; ++y)
        for (int x = 0; x < W; ++x)
        {
            const float n = (rng.nextFloat() - 0.5f) * 0.18f;
            auto c = bd.getPixelColour (x, y);
            bd.setPixelColour (x, y, n > 0 ? c.brighter (n) : c.darker (-n));
        }
    return img;
}

/** The minimal room: one dark wall washed with soft red light, fairy lights along the top. */
enum class Wall { plain, foam, brick };

inline void minimalRoom (juce::Graphics& g, juce::Rectangle<float> all, Wall w = Wall::plain)
{
    const juce::String style = w == Wall::foam ? "foam" : w == Wall::brick ? "brick" : "";
    if (style == "foam" || style == "brick")
    {
        static std::map<juce::String, juce::Image> cache;
        const auto key = style + juce::String (all.getWidth()) + "x" + juce::String (all.getHeight());
        auto it = cache.find (key);
        if (it == cache.end())
            it = cache.emplace (key, style == "foam" ? foamTexture ((int) all.getWidth(), (int) all.getHeight())
                                                     : brickTexture ((int) all.getWidth(), (int) all.getHeight())).first;
        g.drawImageAt (it->second, (int) all.getX(), (int) all.getY());
        // keep it dark: the texture should only show where the light reaches
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.42f), all.getX(), all.getY(),
                                                 juce::Colours::black.withAlpha (0.68f), all.getX(), all.getBottom(), false));
        g.fillRect (all);
        if (! tidy()) fairyLights (g, all.getX() - 10.0f, all.getRight() + 10.0f, all.getY() + 10.0f, 18.0f, 7, juce::jmax (1, juce::roundToInt (all.getWidth() / 275.0f)));   // same loop size on every tab
    }
    else
        wall (g, all, nullptr, 0, {});
    glow (g, { all.getX() + all.getWidth() * 0.12f, all.getY() + all.getHeight() * 0.25f }, 620.0f, juce::Colour (0xffb3262b), 0.32f);
    glow (g, { all.getX() + all.getWidth() * 0.85f, all.getY() + all.getHeight() * 0.35f }, 560.0f, juce::Colour (0xffa11f2a), 0.26f);
    glow (g, { all.getCentreX(), all.getBottom() + 60.0f }, 700.0f, juce::Colour (0xff8c1c24), 0.28f);
    vignette (g, all, 0.55f);
}

/** Dark, worn carpet with the neon's red light pooled in a corner. */
inline void carpet (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (juce::Colour (0xff221d20));
    g.fillRect (r);
    grain (g, r, 9, 0.12f, (int) (r.getWidth() * r.getHeight() * 0.05f));
    glow (g, { r.getX() + r.getWidth() * 0.15f, r.getY() }, r.getWidth() * 0.6f, neon, 0.16f);
    glow (g, { r.getRight(), r.getY() }, r.getWidth() * 0.45f, warm, 0.07f);
}

/** A striped rug with frayed fringe at the ends. */
inline void stripedRug (juce::Graphics& g, juce::Rectangle<float> r)
{
    juce::DropShadow (juce::Colours::black.withAlpha (0.5f), 20, { 0, 10 }).drawForRectangle (g, r.toNearestInt());
    const juce::Colour cols[] = { juce::Colour (0xff1a1718), juce::Colour (0xff7d2526), juce::Colour (0xffcbbf9f),
                                  juce::Colour (0xff1a1718), juce::Colour (0xff3e3a52), juce::Colour (0xff7d2526) };
    const float widths[] = { 34, 10, 6, 22, 14, 8 };
    float x = r.getX(); int i = 0;
    while (x < r.getRight())
    {
        const float w = widths[i % 6];
        g.setColour (cols[i % 6]);
        g.fillRect (juce::Rectangle<float> (x, r.getY(), std::min (w, r.getRight() - x), r.getHeight()));
        x += w; ++i;
    }
    grain (g, r, 21, 0.18f, (int) (r.getWidth() * r.getHeight() * 0.05f));
    // fringe
    g.setColour (juce::Colour (0xffbfb294));
    juce::Random rnd (5);
    for (float fx = r.getX() + 2.0f; fx < r.getRight(); fx += 5.0f)
    {
        g.drawLine (fx, r.getY(), fx + (rnd.nextFloat() - 0.5f) * 4.0f, r.getY() - 8.0f - rnd.nextFloat() * 4.0f, 1.2f);
        g.drawLine (fx, r.getBottom(), fx + (rnd.nextFloat() - 0.5f) * 4.0f, r.getBottom() + 8.0f + rnd.nextFloat() * 4.0f, 1.2f);
    }
    g.setColour (juce::Colours::black.withAlpha (0.25f));   // low light
    g.fillRect (r);
}

/** Things on the floor: a setlist, picks, a cable. */
inline void floorStuff (juce::Graphics& g, juce::Rectangle<float> area)
{
    if (tidy()) return;
    juce::ignoreUnused (g, area);   // nothing on the floor any more
}

/** Homemade plywood pedalboard: grain, gaffer tape, stickers. Board coordinates. */
inline void plywoodBoard (juce::Graphics& g, juce::Rectangle<float> board)
{
    juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 30, { 0, 18 }).drawForRectangle (g, board.toNearestInt());
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff8a6a48), board.getX(), board.getY(), juce::Colour (0xff6b5036), board.getRight(), board.getBottom(), false));
    g.fillRect (board);
    // grain
    juce::Random rnd (4);
    for (int i = 0; i < 70; ++i)
    {
        const float y = board.getY() + rnd.nextFloat() * board.getHeight();
        juce::Path p;
        p.startNewSubPath (board.getX(), y);
        for (float x = board.getX(); x <= board.getRight(); x += 40.0f)
            p.lineTo (x, y + std::sin (x * 0.01f + (float) i) * 3.0f);
        g.setColour (juce::Colour (0xff4a341f).withAlpha (0.08f + 0.1f * rnd.nextFloat()));
        g.strokePath (p, juce::PathStrokeType (0.8f + rnd.nextFloat() * 1.5f));
    }
    // ply edge
    g.setColour (juce::Colour (0xff3a2a1a));
    g.drawRect (board, 3.0f);
    g.setColour (juce::Colour (0xffc8a479).withAlpha (0.35f));
    g.drawRect (board.reduced (3.0f), 1.0f);


    // stickers
    auto sticker = [&] (juce::Rectangle<float> r, float a, juce::Colour bg, juce::Colour fg, const juce::String& text, bool round)
    {
        juce::Graphics::ScopedSaveState s (g);
        g.addTransform (juce::AffineTransform::rotation (a, r.getCentreX(), r.getCentreY()));
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        if (round) g.fillEllipse (r.expanded (2.0f)); else g.fillRoundedRectangle (r.expanded (2.0f), 4.0f);
        g.setColour (bg);
        if (round) g.fillEllipse (r); else g.fillRoundedRectangle (r, 3.0f);
        g.setColour (fg);
        g.setFont (Fonts::lettering (r.getHeight() * (round ? 0.28f : 0.5f)));
        g.drawFittedText (text, r.reduced (3.0f).toNearestInt(), juce::Justification::centred, 2);
    };
    if (! tidy())
    {
        // corners only: never under or between the pedals
    }

    // low light
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.fillRect (board);
}

/** The pedal shelf: stained wood planks on a dark wall. */
inline void shelfWall (juce::Graphics& g, juce::Rectangle<float> aside)
{
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2529), aside.getX(), aside.getY(), juce::Colour (0xff1b181b), aside.getX(), aside.getBottom(), false));
    g.fillRect (aside);
    grain (g, aside, 8, 0.05f, (int) (aside.getWidth() * aside.getHeight() * 0.02f));
    glow (g, { aside.getX(), aside.getY() + aside.getHeight() * 0.2f }, 260.0f, neon, 0.10f);
}

/** A real shelf plank: dark-stained wood seen from slightly above, so the top shows as a strip
    behind the pedals and the front edge as a band below it, on black steel brackets. */
inline void shelfPlank (juce::Graphics& g, juce::Rectangle<float> plank, int row)
{
    const float topH = 12.0f;
    const auto top = juce::Rectangle<float> (plank.getX(), plank.getY() - topH, plank.getWidth(), topH);
    const auto front = plank;
    juce::Random rnd (row * 7 + 3);

    // shadow the shelf throws on the wall below
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f), 0.0f, front.getBottom(),
                                             juce::Colours::transparentBlack, 0.0f, front.getBottom() + 26.0f, false));
    g.fillRect (front.getX() + 4.0f, front.getBottom(), front.getWidth(), 26.0f);

    auto grainOver = [&] (juce::Rectangle<float> r, juce::Colour light, juce::Colour dark, int lines)
    {
        juce::Graphics::ScopedSaveState ss (g);
        g.reduceClipRegion (r.toNearestInt());
        for (int k = 0; k < lines; ++k)
        {
            const float y = r.getY() + rnd.nextFloat() * r.getHeight();
            juce::Path p;
            p.startNewSubPath (r.getX(), y);
            for (float x = r.getX(); x <= r.getRight(); x += 24.0f)
                p.lineTo (x, y + std::sin ((x + (float) k * 37.0f) * 0.03f) * 0.8f + (rnd.nextFloat() - 0.5f) * 0.4f);
            g.setColour ((k % 3 == 0 ? light : dark).withAlpha (0.18f + rnd.nextFloat() * 0.2f));
            g.strokePath (p, juce::PathStrokeType (0.4f + rnd.nextFloat() * 0.6f));
        }
        // a couple of knots
        for (int k = 0; k < 2; ++k)
        {
            const auto kc = juce::Point<float> (r.getX() + rnd.nextFloat() * r.getWidth(), r.getCentreY());
            g.setColour (dark.withAlpha (0.35f));
            g.drawEllipse (juce::Rectangle<float> (10.0f, r.getHeight() * 0.5f).withCentre (kc), 0.6f);
        }
    };

    // top surface: lit by the room, a soft gradient back towards the wall
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a2a20), 0.0f, top.getY(), juce::Colour (0xff57402f), 0.0f, top.getBottom(), false));
    g.fillRect (top);
    grainOver (top, juce::Colour (0xff8a6a4e), juce::Colour (0xff1e140e), 10);
    g.setColour (juce::Colours::black.withAlpha (0.35f));      // where the plank meets the wall
    g.drawHorizontalLine ((int) top.getY(), top.getX(), top.getRight());

    // front edge: in shade, a lit arris along the top
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b2a1f), 0.0f, front.getY(), juce::Colour (0xff1c130d), 0.0f, front.getBottom(), false));
    g.fillRect (front);
    grainOver (front, juce::Colour (0xff6e5038), juce::Colour (0xff0e0907), 6);
    g.setColour (juce::Colour (0xffb08a66).withAlpha (0.55f));
    g.drawHorizontalLine ((int) front.getY(), front.getX(), front.getRight());
    // end grain on the right, darker
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRect (front.getRight() - 3.0f, top.getY(), 3.0f, front.getBottom() - top.getY());
}

/** The wordmark on a strip of masking tape. */
/** A strip of real masking tape: torn, fibrous ends, slightly wavy long edges, crepe-paper
    texture, a little translucency at the edges, a lifted corner and a soft shadow. */
inline void maskingTapeStrip (juce::Graphics& g, juce::Rectangle<float> strip, float angle, int seed)
{
    juce::Random rnd (seed);
    const float w = strip.getWidth(), h = strip.getHeight();
    const float x0 = -w * 0.5f, x1 = w * 0.5f, y0 = -h * 0.5f, y1 = h * 0.5f;

    // Outline: wavy long edges, torn ends made of small irregular teeth.
    juce::Path p;
    auto tornEnd = [&] (float x, bool right)
    {
        const int n = 11;
        for (int i = 0; i <= n; ++i)
        {
            const float t = (float) i / (float) n;
            const float y = right ? y0 + h * t : y1 - h * t;
            const float bite = (rnd.nextFloat() * 0.6f + (i % 2 == 0 ? 0.0f : 0.5f)) * h * 0.12f;
            p.lineTo (x + (right ? -bite : bite), y);
        }
    };
    p.startNewSubPath (x0 + h * 0.06f, y0);
    for (float x = x0 + 6.0f; x < x1 - 6.0f; x += 9.0f) p.lineTo (x, y0 + (rnd.nextFloat() - 0.5f) * 0.9f);
    tornEnd (x1, true);
    for (float x = x1 - 6.0f; x > x0 + 6.0f; x -= 9.0f) p.lineTo (x, y1 + (rnd.nextFloat() - 0.5f) * 0.9f);
    tornEnd (x0, false);
    p.closeSubPath();
    const auto xf = juce::AffineTransform::rotation (angle).translated (strip.getCentre());

    // Shadow: tape sits flat, so it's tight, with a little more under the lifted corner.
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillPath (p, xf.translated (0.8f, 1.6f));

    juce::Graphics::ScopedSaveState ss (g);
    g.reduceClipRegion (p, xf);
    g.addTransform (xf);

    // Paper: warm cream, a touch darker towards the edges where it's thinner.
    const juce::Colour paper (0xffe6d8b2);
    g.setGradientFill (juce::ColourGradient (paper.brighter (0.06f), 0.0f, y0, paper.darker (0.08f), 0.0f, y1, false));
    g.fillRect (x0 - 4.0f, y0 - 4.0f, w + 8.0f, h + 8.0f);

    // Crepe texture: the fine crinkle lines running across the tape, plus fibre speckle.
    for (float x = x0; x < x1; x += 1.6f + rnd.nextFloat() * 1.8f)
    {
        juce::Path line;
        line.startNewSubPath (x, y0);
        float xx = x;
        for (float y = y0; y <= y1; y += 3.0f) { xx += (rnd.nextFloat() - 0.5f) * 0.9f; line.lineTo (xx, y); }
        g.setColour ((rnd.nextBool() ? juce::Colours::white : juce::Colour (0xff6b5a3a)).withAlpha (0.05f + rnd.nextFloat() * 0.07f));
        g.strokePath (line, juce::PathStrokeType (0.6f + rnd.nextFloat() * 0.7f));
    }
    for (int i = 0; i < (int) (w * h * 0.06f); ++i)
    {
        g.setColour (juce::Colour (0xff5a4a30).withAlpha (0.05f + rnd.nextFloat() * 0.08f));
        g.fillEllipse (x0 + rnd.nextFloat() * w, y0 + rnd.nextFloat() * h, 0.6f + rnd.nextFloat() * 0.9f, 0.6f + rnd.nextFloat() * 0.9f);
    }

    // Long edges: slightly translucent so the dark header shows through a hair.
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.14f), 0.0f, y0, juce::Colours::transparentBlack, 0.0f, y0 + 3.0f, false));
    g.fillRect (x0 - 4.0f, y0 - 1.0f, w + 8.0f, 4.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, 0.0f, y1 - 3.0f, juce::Colours::black.withAlpha (0.16f), 0.0f, y1, false));
    g.fillRect (x0 - 4.0f, y1 - 3.0f, w + 8.0f, 4.0f);

    // Torn ends: frayed fibres, lighter where the paper split.
    for (float sx : { x0, x1 })
    {
        const float dir = sx < 0.0f ? 1.0f : -1.0f;
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.28f), sx, 0.0f, juce::Colours::transparentWhite, sx + dir * h * 0.3f, 0.0f, false));
        g.fillRect (juce::Rectangle<float> (sx, y0 - 2.0f, dir * h * 0.3f, h + 4.0f).withWidth (h * 0.3f).withX (dir > 0 ? sx : sx - h * 0.3f));
        for (int k = 0; k < 7; ++k)
        {
            const float y = y0 + rnd.nextFloat() * h;
            g.setColour (juce::Colour (0xfff4ead0).withAlpha (0.6f));
            g.drawLine (sx + dir * 1.0f, y, sx - dir * (1.0f + rnd.nextFloat() * 2.2f), y + (rnd.nextFloat() - 0.5f) * 1.5f, 0.5f);
        }
    }

    // A wrinkle where it was pressed down unevenly, and a lifted corner catching the light.
    {
        juce::Path wr;
        const float wx = x0 + w * (0.62f + rnd.nextFloat() * 0.1f);
        wr.startNewSubPath (wx, y0);
        wr.quadraticTo (wx + 4.0f, 0.0f, wx - 2.0f, y1);
        g.setColour (juce::Colours::black.withAlpha (0.08f));
        g.strokePath (wr, juce::PathStrokeType (2.2f));
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.strokePath (wr, juce::PathStrokeType (0.8f), juce::AffineTransform::translation (-1.2f, 0.0f));
    }
    {
        juce::Path corner;
        corner.startNewSubPath (x1 - h * 0.42f, y1);
        corner.lineTo (x1, y1 - h * 0.34f);
        corner.lineTo (x1, y1);
        corner.closeSubPath();
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.22f), x1 - h * 0.2f, y1 - h * 0.15f,
                                                 juce::Colours::black.withAlpha (0.12f), x1, y1, false));
        g.fillPath (corner);
    }
}

inline void tapeWordmark (juce::Graphics& g, juce::Rectangle<float> area, float scale = 1.0f)
{
    const auto strip = juce::Rectangle<float> (206.0f * scale, 36.0f * scale).withCentre ({ area.getX() + 113.0f * scale, area.getCentreY() });
    maskingTapeStrip (g, strip, -0.025f, 99);
    juce::Graphics::ScopedSaveState s (g);
    g.addTransform (juce::AffineTransform::rotation (-0.025f, strip.getCentreX(), strip.getCentreY()));
    const auto font = Fonts::wordmark (27.0f * scale);
    const float wK = juce::GlyphArrangement::getStringWidth (font, "KEVIN'S ");
    const float wR = juce::GlyphArrangement::getStringWidth (font, "ROOM");
    auto t = strip.withSizeKeepingCentre (wK + wR, strip.getHeight()).translated (0.0f, 1.0f);
    g.setFont (font);
    g.setColour (juce::Colour (0xff1a1718));
    g.drawText ("KEVIN'S", t.removeFromLeft (wK), juce::Justification::centredLeft);
    g.setColour (juce::Colour (0xff1a1718));
    g.drawText ("ROOM", t, juce::Justification::centredLeft);
}

} // namespace stompbox::ui::bedroom
