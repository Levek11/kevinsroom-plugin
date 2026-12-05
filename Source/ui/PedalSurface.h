#pragma once

// A more realistic pedal finish. Powder-coat grain, a satin sheen,
// a few hairline scratches, small edge chips and boot scuffs by the footswitch.
// The wear is generated once per pedal (seeded by its name, so each pedal has
// its own history) at 4 px per pedal unit and cached.

#include <juce_gui_basics/juce_gui_basics.h>
#include <map>
#include <cmath>

namespace stompbox::ui::surface
{

constexpr float pxPerUnit = 4.0f;

inline juce::Image makeWear (const juce::String& seedText, float w, float h, int footswitches, float fsY, float corner)
{
    const int W = juce::roundToInt (w * pxPerUnit), H = juce::roundToInt (h * pxPerUnit);
    juce::Image img (juce::Image::ARGB, W, H, true);
    juce::Random rng ((juce::int64) seedText.hashCode64());

    // 1. Brushed grain: fine vertical streaks that fade in and out along their length,
    //    over soft mottling, plus the odd fleck.
    {
        const int gw = W / 28 + 2, gh = H / 28 + 2;
        std::vector<float> grid ((size_t) (gw * gh));
        for (auto& v : grid) v = rng.nextFloat() * 2.0f - 1.0f;
        // Streaks run at 45 degrees (top-left to bottom-right): u is across the streaks, v along them.
        constexpr float k = 0.70710678f;
        const int U = (int) ((float) (W + H) * k) + 3;
        std::vector<float> col ((size_t) U);
        for (auto& v : col) v = rng.nextFloat() * 2.0f - 1.0f;
        for (int x = U - 1; x > 0; --x) col[(size_t) x] = 0.7f * col[(size_t) x] + 0.3f * col[(size_t) x - 1];
        const int segH = 36, sh = (int) ((float) (W + H) * k) / segH + 3;
        std::vector<float> seg ((size_t) (U * sh));               // streak strength along its length
        for (auto& v : seg) v = rng.nextFloat();
        juce::Image::BitmapData bd (img, juce::Image::BitmapData::writeOnly);
        for (int y = 0; y < H; ++y)
        {
            const float gy = (float) y / 28.0f; const int y0 = (int) gy; const float fy = gy - (float) y0;
            for (int x = 0; x < W; ++x)
            {
                const float gx = (float) x / 28.0f; const int x0 = (int) gx; const float fx = gx - (float) x0;
                auto at = [&] (int xx, int yy) { return grid[(size_t) (yy * gw + xx)]; };
                const float m = juce::jmap (fy, juce::jmap (fx, at (x0, y0), at (x0 + 1, y0)), juce::jmap (fx, at (x0, y0 + 1), at (x0 + 1, y0 + 1)));
                const int u = (int) ((float) (x - y + H) * k);
                const float sv = (float) (x + y) * k / (float) segH; const int s0 = (int) sv; const float fs = sv - (float) s0;
                const float strength = juce::jmap (fs, seg[(size_t) (s0 * U + u)], seg[(size_t) ((s0 + 1) * U + u)]);
                float d = 0.03f * m + 0.075f * col[(size_t) u] * (0.35f + 0.65f * strength) + 0.018f * (rng.nextFloat() * 2.0f - 1.0f);
                if (rng.nextFloat() < 0.002f) d = 0.2f;
                const auto c = d > 0 ? juce::Colours::white.withAlpha (d) : juce::Colours::black.withAlpha (-d);
                bd.setPixelColour (x, y, c);
            }
        }
    }

    juce::Graphics g (img);
    g.addTransform (juce::AffineTransform::scale (pxPerUnit));
    juce::Path body; body.addRoundedRectangle (0.0f, 0.0f, w, h, corner);
    g.reduceClipRegion (body);

    // 2. Grime towards the bottom edge, where feet and cables live.
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), 0.0f, h - 34.0f,
                                             juce::Colours::black.withAlpha (0.12f), 0.0f, h, false));
    g.fillRect (0.0f, h - 34.0f, w, 34.0f);

    // 3. Hairline scratches, mostly running one way (how a pedal gets dragged in and out of a bag).
    const float mainAngle = juce::MathConstants<float>::pi * 0.25f + (rng.nextFloat() - 0.5f) * 0.6f;   // roughly with the grain
    const int scratches = (int) (w / 112.0f * (14 + rng.nextInt (8)));
    for (int i = 0; i < scratches; ++i)
    {
        const float len = rng.nextFloat() < 0.25f ? 30.0f + rng.nextFloat() * 50.0f : 4.0f + rng.nextFloat() * 20.0f;
        const float a = rng.nextFloat() < 0.7f ? mainAngle + (rng.nextFloat() - 0.5f) * 0.9f : rng.nextFloat() * juce::MathConstants<float>::twoPi;
        const juce::Point<float> p0 (rng.nextFloat() * w, 6.0f + rng.nextFloat() * (h - 12.0f));
        const juce::Point<float> p1 (p0.x + std::cos (a) * len, p0.y + std::sin (a) * len);
        const auto mid = (p0 + p1) * 0.5f + juce::Point<float> (-(p1.y - p0.y), p1.x - p0.x) * ((rng.nextFloat() - 0.5f) * 0.35f);
        juce::Path s; s.startNewSubPath (p0); s.quadraticTo (mid, p1);
        const float width = 0.14f + rng.nextFloat() * 0.22f;
        g.setColour (juce::Colours::black.withAlpha (0.10f));
        g.strokePath (s, juce::PathStrokeType (width), juce::AffineTransform::translation (0.0f, 0.25f));
        g.setColour (juce::Colours::white.withAlpha (0.07f + rng.nextFloat() * 0.12f));
        g.strokePath (s, juce::PathStrokeType (width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    // micro-scuffs
    for (int i = 0; i < (int) (w / 2.0f); ++i)
    {
        const juce::Point<float> p (rng.nextFloat() * w, rng.nextFloat() * h);
        const float a = rng.nextFloat() * juce::MathConstants<float>::twoPi, l = 0.8f + rng.nextFloat() * 2.5f;
        g.setColour (juce::Colours::white.withAlpha (0.05f + rng.nextFloat() * 0.05f));
        g.drawLine (p.x, p.y, p.x + std::cos (a) * l, p.y + std::sin (a) * l, 0.15f);
    }

    // 4. Boot scuffs around the footswitch(es): dull arcs and a little polish.
    for (int f = 0; f < footswitches; ++f)
    {
        const float fx = footswitches == 1 ? w * 0.5f : (f == 0 ? 68.0f : 172.0f);
        const juce::Point<float> c (fx, fsY);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.05f), c.x, c.y,
                                                 juce::Colours::white.withAlpha (0.0f), c.x + 30.0f, c.y, true));
        g.fillEllipse (juce::Rectangle<float> (60.0f, 50.0f).withCentre (c));
        for (int i = 0; i < 5; ++i)
        {
            const float r = 18.0f + rng.nextFloat() * 10.0f, a0 = rng.nextFloat() * juce::MathConstants<float>::twoPi;
            juce::Path arc; arc.addCentredArc (c.x, c.y, r, r * 0.8f, 0.0f, a0, a0 + 0.3f + rng.nextFloat() * 0.6f, true);
            g.setColour (juce::Colours::black.withAlpha (0.07f + rng.nextFloat() * 0.06f));
            g.strokePath (arc, juce::PathStrokeType (0.5f + rng.nextFloat() * 0.6f));
        }
    }

    // 5. Edge chips: paint knocked off down to bare aluminium, mostly on corners and the bottom edge.
    const int chips = 3 + rng.nextInt (4) + (w > 200.0f ? 3 : 0);
    for (int i = 0; i < chips; ++i)
    {
        juce::Point<float> p;
        const float t = rng.nextFloat();
        if (t < 0.45f)        // corner
        {
            const bool right = rng.nextBool(), bottom = rng.nextFloat() < 0.65f;
            const float off = 1.5f + rng.nextFloat() * 5.0f;
            p = { right ? w - off : off, bottom ? h - 1.5f - rng.nextFloat() * 5.0f : 1.5f + rng.nextFloat() * 5.0f };
        }
        else if (t < 0.8f)    p = { 6.0f + rng.nextFloat() * (w - 12.0f), h - 0.8f - rng.nextFloat() * 1.0f };
        else                  p = { rng.nextBool() ? 0.8f : w - 0.8f, 10.0f + rng.nextFloat() * (h - 20.0f) };

        const float rad = 0.6f + rng.nextFloat() * 1.6f;
        juce::Path chip;
        const int n = 7;
        for (int k = 0; k < n; ++k)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) k / (float) n;
            const float rr = rad * (0.6f + rng.nextFloat() * 0.6f);
            const juce::Point<float> q (p.x + std::cos (a) * rr * 1.3f, p.y + std::sin (a) * rr);
            if (k == 0) chip.startNewSubPath (q); else chip.lineTo (q);
        }
        chip.closeSubPath();
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.strokePath (chip, juce::PathStrokeType (0.35f));
        g.setColour (juce::Colour (0xffb7b9bb).withAlpha (0.85f));
        g.fillPath (chip);
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.fillPath (chip, juce::AffineTransform::scale (0.5f, 0.5f, p.x, p.y - rad * 0.2f));
    }
    return img;
}

inline const juce::Image& wear (const juce::String& name, float w, float h, int footswitches, float fsY, float corner)
{
    static std::map<juce::String, juce::Image> cache;
    const auto key = name + "|" + juce::String (w);
    auto it = cache.find (key);
    if (it == cache.end())
        it = cache.emplace (key, makeWear (name, w, h, footswitches, fsY, corner)).first;
    return it->second;
}

/** Conic "spun aluminium" disc: bright streaks where the light catches the turning marks.
    `rotation` turns the whole disc with its knob (radians, clockwise). */
inline void spunMetalDisc (juce::Graphics& g, juce::Rectangle<float> r);

/** The spun cap. Its light/dark sheen is the room light, so it doesn't turn with the knob and is
    cached per size; only the small machining marks are drawn turned. */
inline void spunMetal (juce::Graphics& g, juce::Rectangle<float> r, float rotation = 0.0f)
{
    const auto c = r.getCentre();
    const float rad = r.getWidth() * 0.5f;
    {
        static std::map<int, juce::Image> discs;   // message thread only
        const float dpr = g.getInternalContext().getPhysicalPixelScaleFactor();
        const int D = juce::jlimit (4, 1024, juce::roundToInt (r.getWidth() * dpr));
        auto& img = discs[D];
        if (! img.isValid())
        {
            if (discs.size() > 64) { discs.clear(); }
            auto& fresh = discs[D];
            fresh = juce::Image (juce::Image::ARGB, D, D, true);
            juce::Graphics dg (fresh);
            spunMetalDisc (dg, juce::Rectangle<float> (0.0f, 0.0f, (float) D, (float) D));
        }
        juce::Graphics::ScopedSaveState ss (g);
        g.setOpacity (1.0f);   // images take the current colour's alpha otherwise
        g.setImageResamplingQuality (juce::Graphics::mediumResamplingQuality);
        g.drawImage (discs[D], r);
    }
    // a few small machining marks: they ride round with the knob, so turning it is visible on the cap too
    static const float marks[][3] = { { 0.4f, 0.55f, 0.32f }, { 2.3f, 0.72f, 0.22f }, { 3.6f, 0.38f, 0.28f }, { 5.1f, 0.8f, 0.18f } };
    for (const auto& m : marks)
    {
        const float a0 = m[0] + rotation, rr = rad * m[1];
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, rr, rr, 0.0f, a0, a0 + m[2], true);
        g.setColour (juce::Colours::black.withAlpha (0.16f));
        g.strokePath (arc, juce::PathStrokeType (juce::jmax (0.15f, rad * 0.03f)));
    }
}

inline void spunMetalDisc (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float rotation = 0.0f;
    const auto c = r.getCentre();
    const float rad = r.getWidth() * 0.5f;
    const int steps = 48;
    const juce::Colour dark (0xff767a80), light (0xfff3f5f7);
    for (int i = 0; i < steps; ++i)
    {
        const float a0 = juce::MathConstants<float>::twoPi * (float) i / (float) steps;
        const float a1 = juce::MathConstants<float>::twoPi * (float) (i + 1) / (float) steps + 0.01f;
        const float am = (a0 + a1) * 0.5f;
        const float v = std::pow (0.5f + 0.5f * std::cos (2.0f * (am + 0.75f)), 1.6f);   // the sheen is the room light: it stays put while the knob turns
        juce::Path wedge;
        wedge.startNewSubPath (c);
        wedge.lineTo (c.x + std::cos (a0) * rad, c.y + std::sin (a0) * rad);
        wedge.lineTo (c.x + std::cos (a1) * rad, c.y + std::sin (a1) * rad);
        wedge.closeSubPath();
        g.setColour (dark.interpolatedWith (light, 0.15f + 0.85f * v));
        g.fillPath (wedge);
    }
    // turning rings
    for (float k = 0.25f; k < 1.0f; k += 0.17f)
    {
        g.setColour (juce::Colours::black.withAlpha (0.06f));
        g.drawEllipse (juce::Rectangle<float> (rad * 2 * k, rad * 2 * k).withCentre (c), juce::jmax (0.15f, rad * 0.02f));
    }
    juce::ignoreUnused (rotation);
}

} // namespace stompbox::ui::surface
