#include <map>
#include <algorithm>
#include <cstring>
#include "PedalPainter.h"
#include "board/Machines.h"
#include "board/Tapers.h"
#include "Bedroom.h"
#include "PedalSurface.h"
#include "StompLookAndFeel.h"

namespace stompbox::ui
{

using namespace board;

static juce::Colour col (std::uint32_t argb) { return juce::Colour (argb); }

juce::AffineTransform PedalPainter::transformFor (const PedalDef& def, juce::Rectangle<float> b)
{
    const float s = b.getWidth() / def.width();
    return juce::AffineTransform::scale (s).translated (b.getX(), b.getY());
}

juce::Point<float> PedalPainter::footswitchCentre (const PedalDef& def, int which)
{
    if (def.footswitches == 2)
        return { which == 0 ? 68.0f : 172.0f, footswitchY };
    return { def.width() * 0.5f, footswitchY };
}

int PedalPainter::controlAt (const PedalDef& def, juce::Point<float> p)
{
    for (size_t i = 0; i < def.controls.size(); ++i)
    {
        const auto& c = def.controls[i];
        juce::Rectangle<float> r;
        switch (c.kind)
        {
            case ControlDef::Kind::knob:   r = juce::Rectangle<float> (c.size, c.size).withCentre ({ c.x, c.y }).expanded (2.0f); break;
            case ControlDef::Kind::toggle: r = juce::Rectangle<float> (12.0f, c.size + 6.0f).withCentre ({ c.x, c.y }); break;
            case ControlDef::Kind::slider: r = juce::Rectangle<float> (10.0f, c.size + 6.0f).withCentre ({ c.x, c.y }); break;
        }
        if (r.contains (p))
            return (int) i;
    }
    return -1;
}

//==============================================================================
// Open Sky and Time Machine: knobs whose meaning depends on the machine.
namespace mc = stompbox::board::machines;

static bool isBigDigital (const PedalDef& def)
{
    return std::strcmp (def.id, "openSky") == 0 || std::strcmp (def.id, "timeMachine") == 0;
}

static float valueOf (const PedalDef& def, const BoardModel::PedalState& st, const char* id)
{
    for (size_t k = 0; k < def.controls.size(); ++k)
        if (std::strcmp (def.controls[k].id, id) == 0)
            return k < st.values.size() ? st.values[k] : def.controls[k].defaultValue;
    return 0.0f;
}

/** The role of a machine-dependent knob, or nullptr if it's a fixed one. */
static const mc::KnobRole* roleOf (const PedalDef& def, const BoardModel::PedalState& st, const char* id)
{
    if (std::strcmp (def.id, "openSky") == 0)
    {
        const int m = mc::stepIndex (valueOf (def, st, "type"), mc::numReverbs);
        if (std::strcmp (id, "param1") == 0) return &mc::reverbParams[m][0];
        if (std::strcmp (id, "param2") == 0) return &mc::reverbParams[m][1];
    }
    else if (std::strcmp (def.id, "timeMachine") == 0)
    {
        const int m = mc::stepIndex (valueOf (def, st, "type"), mc::numDelays);
        static const char* const ids[5] = { "filter", "grit", "speed", "depth", "tweak" };
        for (int k = 0; k < 5; ++k)
            if (std::strcmp (id, ids[k]) == 0) return &mc::delayKnobs[m][k];
    }
    return nullptr;
}

static juce::String secondsText (double s)
{
    return s < 1.0 ? juce::String (juce::roundToInt (s * 1000.0)) + " ms" : juce::String (s, s < 10.0 ? 2 : 1) + " s";
}

static juce::String bigDigitalValue (const PedalDef& def, const BoardModel::PedalState& st, const ControlDef& c, float v)
{
    if (auto* role = roleOf (def, st, c.id))
    {
        if (const int steps = mc::countSteps (role->steps); steps > 0)
            return juce::StringArray::fromTokens (role->steps, "|", "")[mc::stepIndex (v, steps)];
        if (std::strcmp (role->label, "RISE") == 0)
            return secondsText (std::strcmp (def.id, "openSky") == 0 ? mc::riseSeconds (v) : mc::delayRiseSeconds (v));
        return juce::String (v * 10.0f, 1);
    }
    if (std::strcmp (def.id, "openSky") == 0)
    {
        const int m = mc::stepIndex (valueOf (def, st, "type"), mc::numReverbs);
        if (std::strcmp (c.id, "decay") == 0)    return secondsText (mc::decaySeconds (m, v));
        if (std::strcmp (c.id, "predelay") == 0) return secondsText (mc::preDelaySeconds (v));
        if (std::strcmp (c.id, "level") == 0)
        {
            const float db = (v - 0.5f) * 12.0f;
            return (db > 0.05f ? "+" : "") + juce::String (db, 1) + " dB";
        }
    }
    else if (std::strcmp (c.id, "time") == 0)
    {
        const int m = mc::stepIndex (valueOf (def, st, "type"), mc::numDelays);
        if (valueOf (def, st, "sync") < 0.5f)
            return mc::divisionNames[mc::stepIndex (v, mc::numDivisions)];
        return juce::String (juce::roundToInt (mc::freeDelayMs (m, valueOf (def, st, "tweak"), v))) + " ms";
    }
    return juce::String (v * 10.0f, 1);
}

juce::String PedalPainter::labelText (const PedalDef& def, const BoardModel::PedalState& st, int index)
{
    const auto& c = def.controls[(size_t) index];
    if (auto* role = roleOf (def, st, c.id))
        return role->label;
    return c.label;
}

juce::String PedalPainter::displayText (const PedalDef& def, const BoardModel::PedalState& st)
{
    if (std::strcmp (def.id, "openSky") == 0)
    {
        const int m = mc::stepIndex (valueOf (def, st, "type"), mc::numReverbs);
        return juce::String (mc::reverbNames[m]) + "  " + secondsText (mc::decaySeconds (m, valueOf (def, st, "decay")));
    }
    if (std::strcmp (def.id, "timeMachine") == 0)
    {
        const int m = mc::stepIndex (valueOf (def, st, "type"), mc::numDelays);
        const float t = valueOf (def, st, "time");
        const juce::String time = valueOf (def, st, "sync") < 0.5f
                                    ? juce::String (mc::divisionNames[mc::stepIndex (t, mc::numDivisions)])
                                    : juce::String (juce::roundToInt (mc::freeDelayMs (m, valueOf (def, st, "tweak"), t))) + "ms";
        return juce::String (mc::delayNames[m]) + "  " + time;
    }
    return def.displayText;
}

static juce::String hzText (double hz)
{
    return hz >= 1000.0 ? juce::String (hz / 1000.0, hz >= 10000.0 ? 1 : 2) + " kHz" : juce::String (juce::roundToInt (hz)) + " Hz";
}

static juce::String dbText (double db)
{
    return (db > 0.05 ? "+" : "") + juce::String (std::abs (db) < 0.05 ? 0.0 : db, 1) + " dB";
}

/** Suppressor and Para Tone: real units. Returns "" for other pedals. */
static juce::String unitValue (const PedalDef& def, const ControlDef& c, float v)
{
    namespace tp = stompbox::board::tapers;
    const auto is = [&] (const char* id) { return std::strcmp (c.id, id) == 0; };
    if (std::strcmp (def.id, "suppressor") == 0)
    {
        if (is ("threshold")) { double db; return tp::gateThreshold (v, db) ? juce::String (juce::roundToInt (db)) + " dB" : juce::String ("OFF"); }
        if (is ("reduction")) return dbText (tp::gateReductionDb (v));
        if (is ("release"))   return secondsText (tp::gateReleaseSeconds (v));
    }
    else if (std::strcmp (def.id, "paraTone") == 0)
    {
        if (is ("lowQ") || is ("midQ") || is ("highQ")) return "Q " + juce::String (tp::bandQ (v), 1);
        if (is ("lowFreq"))  return hzText (tp::lowFreq (v));
        if (is ("midFreq"))  return hzText (tp::midFreq (v));
        if (is ("highFreq")) return hzText (tp::highFreq (v));
        if (is ("lowGain") || is ("midGain") || is ("highGain")) return dbText (tp::bandGainDb (v));
        if (is ("volume")) return v <= 0.0f ? juce::String ("OFF") : dbText (v < 0.5f ? (v - 0.5) * 60.0 : (v - 0.5) * 30.0);
    }
    return {};
}

juce::String PedalPainter::valueText (const PedalDef& def, const BoardModel::PedalState& st, int index)
{
    const auto& c = def.controls[(size_t) index];
    const float v = st.values[(size_t) index];
    if (auto u = unitValue (def, c, v); u.isNotEmpty())
        return u;
    if (isBigDigital (def) && c.kind == ControlDef::Kind::knob && c.positions <= 1)
        return bigDigitalValue (def, st, c, v);
    if (c.msMax > 0.0f)
    {
        for (size_t k = 0; k < def.controls.size(); ++k)
            if (std::strcmp (def.controls[k].id, c.lockedBy) == 0 && st.values[k] < 0.5f)
                return "SYNC";
        return juce::String (juce::roundToInt (c.msMin * std::pow (c.msMax / c.msMin, v))) + " ms";
    }
    if (c.kind == ControlDef::Kind::toggle || c.positions > 1)
    {
        const auto names = juce::StringArray::fromTokens (c.positionNames, "|", "");
        const int pos = juce::roundToInt (v * (float) (c.positions - 1));
        return juce::isPositiveAndBelow (pos, names.size()) ? names[pos] : juce::String (pos + 1);
    }
    if (c.kind == ControlDef::Kind::slider)
    {
        const float db = (v - 0.5f) * 30.0f;   // GE-7 style +-15 dB bands and level
        return (db > 0.05f ? "+" : "") + juce::String (db, 1) + " dB";
    }
    return juce::String (v * 10.0f, 1);
}

//==============================================================================
/** Q legends: a wide arch on the left (fully CCW = wide Q) and a narrow peak on
    the right (fully CW = tight Q); the sweep runs smoothly between them. */
static void drawQIcons (juce::Graphics& g, const ControlDef& c, juce::Colour ink)
{
    const float r = c.size * 0.5f;
    auto arch = [&] (juce::Point<float> base, float halfWidth, float height, float sharp)
    {
        // A bell: flat feet, rising to a peak; sharp = 0 round .. 1 pointed
        juce::Path p;
        const int steps = 16;
        for (int k = 0; k <= steps; ++k)
        {
            const float t = -1.0f + 2.0f * (float) k / (float) steps;
            const float round = std::pow (std::cos (t * 1.5707963f), 1.0f + 3.0f * sharp);
            const juce::Point<float> pt { base.x + t * halfWidth, base.y - height * round };
            if (k == 0) p.startNewSubPath (pt); else p.lineTo (pt);
        }
        g.strokePath (p, juce::PathStrokeType (0.55f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    };
    g.setColour (ink.withAlpha (0.9f));
    arch ({ c.x - r - 4.2f, c.y + 1.2f }, 3.2f, 2.6f, 0.0f);   // wide
    arch ({ c.x + r + 4.2f, c.y + 1.2f }, 1.1f, 2.8f, 1.0f);   // narrow
}

static void drawKnobFace (juce::Graphics& g, const ControlDef& c, float value)
{
    const auto r = juce::Rectangle<float> (c.size, c.size).withCentre ({ c.x, c.y });
    const float rad = c.size * 0.5f;
    const auto cap = col (c.cap);
    const bool dark = cap.getPerceivedBrightness() < 0.3f;
    const bool metal = ! dark && cap.getPerceivedBrightness() > 0.6f && cap.getSaturation() < 0.25f;   // white/cream caps become machined aluminium
    const float ang = knobAngle (value);
    auto polar = [&] (float k) { return juce::Point<float> (c.x + std::sin (ang) * rad * k, c.y - std::cos (ang) * rad * k); };

    if (metal)
    {
        // Machined aluminium knob (Empress-style): knurled chrome skirt, spun top, black line.
        surface::spunMetal (g, r, ang);
        const int ridges = juce::jlimit (24, 60, (int) (c.size * 2.0f));
        for (int k = 0; k < ridges; ++k)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) k / (float) ridges + ang;   // ridges turn with the knob
            g.setColour (k % 2 == 0 ? juce::Colours::black.withAlpha (0.28f) : juce::Colours::white.withAlpha (0.35f));
            g.drawLine (c.x + std::sin (a) * rad * 0.83f, c.y - std::cos (a) * rad * 0.83f,
                        c.x + std::sin (a) * rad * 0.995f, c.y - std::cos (a) * rad * 0.995f, juce::jmax (0.18f, c.size * 0.028f));
        }
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.drawEllipse (r.reduced (0.2f), juce::jmax (0.25f, c.size * 0.02f));
        const auto top = r.reduced (c.size * 0.16f);
        g.setColour (juce::Colours::black.withAlpha (0.3f));
        g.drawEllipse (top.expanded (c.size * 0.01f), juce::jmax (0.25f, c.size * 0.025f));
        surface::spunMetal (g, top, ang);
        g.setColour (juce::Colours::white.withAlpha (0.6f));
        g.drawEllipse (top.reduced (0.15f).translated (0.0f, c.size * 0.01f), juce::jmax (0.2f, c.size * 0.015f));
        g.setColour (juce::Colour (0xff111214));
        g.drawLine ({ polar (0.1f), polar (0.8f) }, juce::jmax (0.5f, c.size * 0.07f));
        const auto glint = juce::Rectangle<float> (c.size * 0.4f, c.size * 0.22f).withCentre ({ c.x - c.size * 0.14f, c.y - c.size * 0.26f });
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.45f), glint.getCentreX(), glint.getCentreY(),
                                                 juce::Colours::white.withAlpha (0.0f), glint.getRight(), glint.getCentreY(), true));
        g.fillEllipse (glint);
        return;
    }

    // Skirt, lit from above.
    g.setGradientFill (juce::ColourGradient (cap.brighter (dark ? 0.6f : 0.25f), 0.0f, r.getY(),
                                             cap.darker (dark ? 0.6f : 0.35f), 0.0f, r.getBottom(), false));
    g.fillEllipse (r);

    // Knurling around the edge.
    const int ridges = juce::jlimit (20, 48, (int) (c.size * 1.6f));
    for (int k = 0; k < ridges; ++k)
    {
        const float a = juce::MathConstants<float>::twoPi * (float) k / (float) ridges + ang;   // turns with the knob
        const float lit = 0.5f + 0.5f * -std::cos (a);   // brighter on top (the light stays put)
        g.setColour (k % 2 == 0 ? juce::Colours::white.withAlpha (0.05f + 0.12f * lit) : juce::Colours::black.withAlpha (0.22f));
        g.drawLine (c.x + std::sin (a) * rad * 0.84f, c.y - std::cos (a) * rad * 0.84f,
                    c.x + std::sin (a) * rad * 0.99f, c.y - std::cos (a) * rad * 0.99f, juce::jmax (0.18f, c.size * 0.025f));
    }

    if (dark)
    {
        // Black skirt with a spun-aluminium cap; the pointer line runs across both.
        const auto top = r.reduced (c.size * 0.19f);
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillEllipse (top.expanded (c.size * 0.03f).translated (0.0f, c.size * 0.02f));
        surface::spunMetal (g, top, ang);
        g.setColour (juce::Colours::white.withAlpha (0.55f));
        g.drawEllipse (top.reduced (0.15f), juce::jmax (0.2f, c.size * 0.02f));
        g.setColour (col (c.pointer));
        g.drawLine ({ polar (0.66f), polar (0.97f) }, juce::jmax (0.6f, c.size * 0.085f));
        g.setColour (juce::Colour (0xff1c1d20));
        g.drawLine ({ polar (0.12f), polar (0.58f) }, juce::jmax (0.4f, c.size * 0.055f));
    }
    else
    {
        // Coloured plastic: a glossy domed top with a specular highlight.
        const auto top = r.reduced (c.size * 0.12f);
        g.setGradientFill (juce::ColourGradient (cap.brighter (0.45f), top.getX() + top.getWidth() * 0.35f, top.getY() + top.getHeight() * 0.3f,
                                                 cap.darker (0.12f), top.getRight(), top.getBottom(), true));
        g.fillEllipse (top);
        g.setColour (juce::Colours::black.withAlpha (0.15f));
        g.drawEllipse (top, juce::jmax (0.2f, c.size * 0.02f));
        juce::Path ptr;
        ptr.addRoundedRectangle (-c.size * 0.045f, -rad * 0.86f, c.size * 0.09f, rad * 0.62f, c.size * 0.04f);
        g.setColour (col (c.pointer));
        g.fillPath (ptr, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
    }

    // Specular glint (fixed light, top-left), so turning a knob doesn't move the light.
    const auto glint = juce::Rectangle<float> (c.size * 0.42f, c.size * 0.24f).withCentre ({ c.x - c.size * 0.14f, c.y - c.size * 0.24f });
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (dark ? 0.35f : 0.5f), glint.getCentreX(), glint.getCentreY(),
                                             juce::Colours::white.withAlpha (0.0f), glint.getRight(), glint.getCentreY(), true));
    g.fillEllipse (glint);
}

/** A knob with a little height: seen from slightly above and in front, like the footswitch,
    so a short band of the knob's side shows below its top face. */
static void drawKnob (juce::Graphics& g, const ControlDef& c, float value)
{
    const float rad = c.size * 0.5f;
    const float lift = c.size * 0.16f;
    const auto base = juce::Rectangle<float> (c.size, c.size).withCentre ({ c.x, c.y });
    const auto cap = col (c.cap);
    const bool dark = cap.getPerceivedBrightness() < 0.3f;
    const bool metal = ! dark && cap.getPerceivedBrightness() > 0.6f && cap.getSaturation() < 0.25f;

    // shadows on the pedal: soft cast down-right, tight contact at the base
    g.setColour (juce::Colours::black.withAlpha (0.25f));
    g.fillEllipse (base.expanded (c.size * 0.08f).translated (c.size * 0.1f, c.size * 0.12f));
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillEllipse (base.expanded (c.size * 0.02f).translated (c.size * 0.02f, c.size * 0.04f));

    // the side of the knob: a short cylinder, lit from the left
    juce::Path side;
    side.addRectangle (base.getX(), c.y - lift, base.getWidth(), lift);
    side.addEllipse (base);
    juce::Colour sl, sm, sd;
    if (metal)      { sl = juce::Colour (0xffc2c5ca); sm = juce::Colour (0xff767a81); sd = juce::Colour (0xff2c2e33); }   // darker than the spun top so the two read apart
    else if (dark)  { sl = juce::Colour (0xff4a4a50); sm = juce::Colour (0xff1d1d20); sd = juce::Colour (0xff060607); }
    else            { sl = cap.brighter (0.25f);      sm = cap.darker (0.2f);         sd = cap.darker (0.7f); }
    juce::ColourGradient sg (sm, base.getX(), 0.0f, sd, base.getRight(), 0.0f, false);
    sg.addColour (0.25, sl);
    sg.addColour (0.55, sm);
    g.setGradientFill (sg);
    g.fillPath (side);
    // knurling running down the side, following the curve
    {
        juce::Graphics::ScopedSaveState s (g);
        g.reduceClipRegion (side);
        const int ridges = juce::jlimit (12, 30, (int) (c.size * 0.9f));
        const float step = juce::MathConstants<float>::pi / (float) ridges;
        const float phase = std::fmod (knobAngle (value) + 10.0f * juce::MathConstants<float>::twoPi, step);   // the side ridges slide round as it turns
        for (int k = 0; k <= ridges + 1; ++k)
        {
            const float th = -juce::MathConstants<float>::halfPi + step * (float) k - phase;
            if (th <= -juce::MathConstants<float>::halfPi || th >= juce::MathConstants<float>::halfPi) continue;
            const float x = c.x + std::sin (th) * rad;
            g.setColour (juce::Colours::black.withAlpha (metal ? 0.4f : 0.35f));
            g.drawLine (x, c.y - lift, x, c.y + std::cos (th) * rad, juce::jmax (0.2f, c.size * 0.02f));
        }
    }
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawEllipse (base, juce::jmax (0.2f, c.size * 0.015f));

    // the top face, lifted by the knob's height
    auto top = c;
    top.y -= lift;
    drawKnobFace (g, top, value);
}

static void drawToggle (juce::Graphics& g, const ControlDef& c, float value)
{
    // A real mini toggle: washer, chamfered hex nut, threaded collar, chrome bat lever.
    const float h = c.size;
    const juce::Point<float> ctr (c.x, c.y);
    const juce::Colour nLight (0xfff4f5f7), nMid (0xffb3b6bb), nDark (0xff5a5d63);

    // shadow on the pedal
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillEllipse (juce::Rectangle<float> (h * 1.15f, h * 1.1f).withCentre (ctr.translated (h * 0.06f, h * 0.1f)));

    // washer
    const auto washer = juce::Rectangle<float> (h * 1.08f, h * 1.08f).withCentre (ctr);
    g.setGradientFill (juce::ColourGradient (nLight, washer.getX(), washer.getY(), nDark, washer.getRight(), washer.getBottom(), false));
    g.fillEllipse (washer);
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.drawEllipse (washer, juce::jmax (0.2f, h * 0.02f));

    // hex nut with chamfered corners, each facet lit by the top-left light
    const float nr = h * 0.5f;
    {
        juce::Graphics::ScopedSaveState s2 (g);
        juce::Path round; round.addEllipse (juce::Rectangle<float> (nr * 1.86f, nr * 1.86f).withCentre (ctr));
        g.reduceClipRegion (round);
        for (int k = 0; k < 6; ++k)
        {
            const float a0 = juce::MathConstants<float>::pi / 6.0f + juce::MathConstants<float>::twoPi * (float) k / 6.0f;
            const float a1 = a0 + juce::MathConstants<float>::twoPi / 6.0f;
            const float lit = 0.5f + 0.5f * std::cos ((a0 + a1) * 0.5f + 2.35f);
            juce::Path facet;
            facet.startNewSubPath (ctr);
            facet.lineTo (ctr.x + std::cos (a0) * nr, ctr.y + std::sin (a0) * nr);
            facet.lineTo (ctr.x + std::cos (a1) * nr, ctr.y + std::sin (a1) * nr);
            facet.closeSubPath();
            g.setColour (nDark.interpolatedWith (nLight, 0.2f + 0.75f * lit));
            g.fillPath (facet);
        }
        juce::Path topFace;
        for (int k = 0; k < 6; ++k)
        {
            const float a = juce::MathConstants<float>::pi / 6.0f + juce::MathConstants<float>::twoPi * (float) k / 6.0f;
            const juce::Point<float> q (ctr.x + std::cos (a) * nr * 0.84f, ctr.y + std::sin (a) * nr * 0.84f);
            if (k == 0) topFace.startNewSubPath (q); else topFace.lineTo (q);
        }
        topFace.closeSubPath();
        g.setGradientFill (juce::ColourGradient (nLight, ctr.x - nr, ctr.y - nr, nMid, ctr.x + nr, ctr.y + nr, false));
        g.fillPath (topFace);
    }

    // threaded collar and the dark hole the lever comes out of
    const auto collar = juce::Rectangle<float> (h * 0.56f, h * 0.56f).withCentre (ctr);
    g.setGradientFill (juce::ColourGradient (nMid, collar.getX(), collar.getY(), nDark.darker (0.4f), collar.getRight(), collar.getBottom(), false));
    g.fillEllipse (collar);
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.drawEllipse (collar.reduced (h * 0.05f), juce::jmax (0.2f, h * 0.02f));
    g.setColour (juce::Colour (0xff0d0d0f));
    g.fillEllipse (juce::Rectangle<float> (h * 0.3f, h * 0.3f).withCentre (ctr));

    // the bat lever: a tapered chrome rod leaning towards the chosen position, with a rounded tip
    const int pos = juce::roundToInt (value * (float) (c.positions - 1));
    const float t = c.positions > 1 ? (float) pos / (float) (c.positions - 1) : 0.0f;   // 0 = up
    const float lean = (t - 0.5f) * 2.0f;                                              // -1 up, 0 centre, +1 down
    // the lever stands mostly upright, tilted ~25 degrees; seen from above, its tip sits only a little way off centre
    const juce::Point<float> tip (ctr.x, ctr.y + lean * h * 0.3f - h * 0.05f);
    auto rod = [&] (juce::Point<float> a, juce::Point<float> b, float w0, float w1)
    {
        const auto d = (b - a); const float len = std::max (0.001f, d.getDistanceFromOrigin());
        const juce::Point<float> n (-d.y / len, d.x / len);
        juce::Path p;
        p.startNewSubPath (a + n * w0); p.lineTo (b + n * w1); p.lineTo (b - n * w1); p.lineTo (a - n * w0); p.closeSubPath();
        return p;
    };
    // lever shadow, thrown down-right
    // the lever is tall, so its shadow falls well away from it, down-right
    // when the lever leans up its shadow still falls down-right from the base, so angle it further down
    const auto shadowTip = tip.translated (h * 0.34f, h * (lean < -0.01f ? 0.68f : 0.4f));
    g.setColour (juce::Colours::black.withAlpha (0.255f));   // 15% lighter than before
    g.fillPath (rod (ctr, shadowTip, h * 0.08f, h * 0.09f));
    g.fillEllipse (juce::Rectangle<float> (h * 0.24f, h * 0.24f).withCentre (shadowTip));
    // rod
    const auto rp = rod (ctr, tip, h * 0.09f, h * 0.075f);
    // across the stem: a chrome highlight on the left
    juce::ColourGradient chrome (nDark, ctr.x - h * 0.1f, 0.0f, nDark.darker (0.3f), ctr.x + h * 0.1f, 0.0f, false);
    chrome.addColour (0.3, nLight);
    chrome.addColour (0.6, nMid);
    g.setGradientFill (chrome);
    g.fillPath (rp);
    // along the stem: nearly black where it leaves the hole, through dark grey, to full silver at the tip
    juce::ColourGradient depthFade (juce::Colour (0xff0c0c0e), ctr.x, ctr.y, juce::Colours::transparentBlack, tip.x, tip.y, false);
    depthFade.addColour (0.35, juce::Colour (0xff2a2b2f).withAlpha (0.75f));
    depthFade.addColour (0.7, juce::Colour (0xff6a6d73).withAlpha (0.3f));
    g.setGradientFill (depthFade);
    g.fillPath (rp);
    // rounded tip
    const auto tipR = juce::Rectangle<float> (h * 0.26f, h * 0.26f).withCentre (tip);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white, tipR.getX() + tipR.getWidth() * 0.3f, tipR.getY() + tipR.getHeight() * 0.3f,
                                             nDark, tipR.getRight(), tipR.getBottom(), true));
    g.fillEllipse (tipR);
    g.setColour (juce::Colours::black.withAlpha (0.3f));
    g.drawEllipse (tipR, juce::jmax (0.15f, h * 0.015f));
}

static void drawSlider (juce::Graphics& g, const ControlDef& c, float value)
{
    const auto track = juce::Rectangle<float> (4.0f, c.size).withCentre ({ c.x, c.y });
    g.setColour (juce::Colour (0xff2a2622));
    g.fillRoundedRectangle (track, 2.0f);
    const float y = track.getBottom() - 3.0f - value * (c.size - 6.0f);
    const auto capR = juce::Rectangle<float> (10.0f, 6.0f).withCentre ({ c.x, y });
    g.setColour (juce::Colour (0xff1b1b1b));
    g.fillRoundedRectangle (capR, 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.fillRect (capR.getX() + 1.0f, capR.getBottom() - 0.8f, capR.getWidth() - 2.0f, 0.8f);
}

static void drawFootswitch (juce::Graphics& g, juce::Point<float> c, float r, bool hover, float press = 0.0f)
{
    // A real soft-touch stomp switch, seen from slightly above and in front:
    // washer, chamfered hex nut, threaded collar, then a nickel plunger cap standing proud.
    const juce::Colour nLight (0xfff4f1ea), nMid (0xffbab6ac), nDark (0xff66625b);

    // contact shadow
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillEllipse (juce::Rectangle<float> (r * 2.5f, r * 2.3f).withCentre ({ c.x + 0.8f, c.y + 2.2f }));

    // washer
    const auto washer = juce::Rectangle<float> (r * 2.42f, r * 2.42f).withCentre (c);
    g.setGradientFill (juce::ColourGradient (nLight, washer.getX(), washer.getY(), nDark, washer.getRight(), washer.getBottom(), false));
    g.fillEllipse (washer);
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawEllipse (washer, 0.4f);

    // hex nut: hexagon with its corners chamfered round
    const float nr = r * 1.16f;
    juce::Path hex;
    for (int k = 0; k < 6; ++k)
    {
        const float a = juce::MathConstants<float>::pi / 6.0f + juce::MathConstants<float>::twoPi * (float) k / 6.0f;
        const juce::Point<float> q (c.x + std::cos (a) * nr, c.y + std::sin (a) * nr);
        if (k == 0) hex.startNewSubPath (q); else hex.lineTo (q);
    }
    hex.closeSubPath();
    {
        juce::Graphics::ScopedSaveState s2 (g);
        juce::Path round; round.addEllipse (juce::Rectangle<float> (nr * 1.86f, nr * 1.86f).withCentre (c));
        g.reduceClipRegion (round);
        g.setColour (juce::Colours::black.withAlpha (0.4f));
        g.fillPath (hex, juce::AffineTransform::translation (0.0f, 0.8f));
        // six facets, each catching the top-left light differently
        for (int k = 0; k < 6; ++k)
        {
            const float a0 = juce::MathConstants<float>::pi / 6.0f + juce::MathConstants<float>::twoPi * (float) k / 6.0f;
            const float a1 = a0 + juce::MathConstants<float>::twoPi / 6.0f;
            const float mid = (a0 + a1) * 0.5f;
            const float lit = 0.5f + 0.5f * std::cos (mid - (-2.35f));   // light from the top-left
            juce::Path facet;
            facet.startNewSubPath (c);
            facet.lineTo (c.x + std::cos (a0) * nr, c.y + std::sin (a0) * nr);
            facet.lineTo (c.x + std::cos (a1) * nr, c.y + std::sin (a1) * nr);
            facet.closeSubPath();
            g.setColour (nDark.interpolatedWith (nLight, 0.2f + 0.75f * lit));
            g.fillPath (facet);
        }
        // flat top of the nut
        juce::Path top;
        for (int k = 0; k < 6; ++k)
        {
            const float a = juce::MathConstants<float>::pi / 6.0f + juce::MathConstants<float>::twoPi * (float) k / 6.0f;
            const juce::Point<float> q (c.x + std::cos (a) * nr * 0.86f, c.y + std::sin (a) * nr * 0.86f);
            if (k == 0) top.startNewSubPath (q); else top.lineTo (q);
        }
        top.closeSubPath();
        g.setGradientFill (juce::ColourGradient (nLight.withAlpha (0.95f), c.x - nr, c.y - nr, nMid, c.x + nr, c.y + nr, false));
        g.fillPath (top);
        g.setColour (juce::Colours::black.withAlpha (0.25f));
        g.strokePath (hex, juce::PathStrokeType (0.4f));
    }

    // threaded collar
    const auto collar = juce::Rectangle<float> (r * 1.5f, r * 1.5f).withCentre (c);
    g.setGradientFill (juce::ColourGradient (nMid, collar.getX(), collar.getY(), nDark.darker (0.3f), collar.getRight(), collar.getBottom(), false));
    g.fillEllipse (collar);
    for (float k = 0.82f; k < 1.0f; k += 0.06f)
    {
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.drawEllipse (collar.reduced (collar.getWidth() * (1.0f - k) * 0.5f), 0.35f);
    }

    // plunger: a short nickel cylinder, top face lifted up by its height
    const float pr = r * 0.62f, ph = r * 0.24f * (1.0f - 0.85f * press);   // pressed: the plunger sinks into the collar   // near top-down: only a sliver of the cylinder side shows
    const auto base = juce::Rectangle<float> (pr * 2, pr * 2).withCentre (c);
    const auto cap  = base.translated (0.0f, -ph);
    g.setColour (juce::Colours::black.withAlpha (0.4f));
    g.fillEllipse (base.expanded (0.6f).translated (0.6f, 0.6f));
    {
        juce::Path side;
        side.addRectangle (base.getX(), cap.getCentreY(), base.getWidth(), ph);
        side.addEllipse (base);
        juce::ColourGradient sg (nDark, base.getX(), 0.0f, nDark.darker (0.4f), base.getRight(), 0.0f, false);
        sg.addColour (0.28, nLight);
        sg.addColour (0.5, nMid);
        sg.addColour (0.85, nDark.darker (0.2f));
        g.setGradientFill (sg);
        g.fillPath (side);
    }
    // top face: flat, softly spun, warm nickel
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xfffbf8f1), cap.getX() + cap.getWidth() * 0.35f, cap.getY() + cap.getHeight() * 0.3f,
                                             juce::Colour (0xffaaa59a), cap.getRight(), cap.getBottom(), true));
    g.fillEllipse (cap);
    for (float k = 0.3f; k < 1.0f; k += 0.18f)
    {
        g.setColour (juce::Colours::black.withAlpha (0.05f));
        g.drawEllipse (cap.reduced (cap.getWidth() * (1.0f - k) * 0.5f), 0.3f);
    }
    g.setColour (juce::Colours::white.withAlpha (0.8f));
    {
        juce::Path rim; rim.addCentredArc (cap.getCentreX(), cap.getCentreY(), pr - 0.4f, pr - 0.4f, 0.0f, -2.3f, -0.6f, true);
        g.strokePath (rim, juce::PathStrokeType (0.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.drawEllipse (cap, 0.35f);
    if (press > 0.0f)   // pushed down into the collar, the top catches a little less light
    {
        g.setColour (juce::Colours::black.withAlpha (0.14f * press));
        g.fillEllipse (cap);
    }

    if (hover)
    {
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawEllipse (washer.expanded (1.5f), 2.0f);
    }
}

static void drawLed (juce::Graphics& g, juce::Point<float> c, bool on)
{
    const auto b = juce::Rectangle<float> (6.0f, 6.0f).withCentre (c);
    const auto bez = b.expanded (1.6f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xffeceef0), 0.0f, bez.getY(), juce::Colour (0xff5d6066), 0.0f, bez.getBottom(), false));
    g.fillEllipse (bez);
    if (on)
    {
        g.setColour (juce::Colour (0xffff4a3d).withAlpha (0.35f));
        g.fillEllipse (b.expanded (3.0f));
        g.setColour (juce::Colour (0xffff4a3d));
    }
    else
        g.setColour (juce::Colour (0xff4a1210));
    g.fillEllipse (b);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.8f : 0.35f));
    g.fillEllipse (juce::Rectangle<float> (2.0f, 1.4f).withCentre ({ c.x - 0.9f, c.y - 1.2f }));
}

static void drawLettering (juce::Graphics& g, const juce::String& text, juce::Font font, float tracking,
                           juce::Colour colour, float centreY, float width)
{
    const auto lines = juce::StringArray::fromLines (text);
    const float lineH = font.getHeight() * (lines.size() > 1 ? 0.74f : 1.15f);   // handwriting font has tall ascent/descent: stack two-line names tightly
    float y = centreY - lineH * (float) lines.size() * 0.5f;
    g.setColour (colour);
    for (const auto& line : lines)
    {
        drawTracked (g, line, font, tracking, { 0.0f, y, width, lineH }, juce::Justification::centred);
        y += lineH;
    }
}

/** Width of text as drawTracked lays it out. */
static float trackedWidth (const juce::String& text, const juce::Font& font, float tracking)
{
    float x = 0.0f;
    for (auto ch : text)
        x += juce::GlyphArrangement::getStringWidth (font, juce::String::charToString (ch)) + tracking * font.getHeight();
    return x - (text.isEmpty() ? 0.0f : tracking * font.getHeight());
}

static void drawDecor (juce::Graphics& g, const PedalDef& def, const BoardModel::PedalState& st, const PedalPainter::Look& look)
{
    switch (def.decor)
    {
        case PedalDef::Decor::display:
        {
            const auto screen = juce::Rectangle<float> (15.0f, 14.0f, 78.0f, 22.0f);
            g.setColour (bedroom::lcd (g, screen));
            // As large as the screen allows (long names shrink to fit)
            const auto words = PedalPainter::displayText (def, st).toUpperCase();
            float size = 12.5f;
            while (size > 8.0f && trackedWidth (words, Fonts::ui (size, true), 0.04f) > screen.getWidth() - 6.0f)
                size -= 0.25f;
            drawTracked (g, words, Fonts::ui (size, true), 0.04f, screen, juce::Justification::centred);

            // Machine LEDs either side of the TYPE knob: 4 on the left, 3 on the right
            const int machine = mc::stepIndex (valueOf (def, st, "type"), 7);
            for (int side = 0; side < 2; ++side)
                for (int i = 0; i < (side == 0 ? 4 : 3); ++i)
                {
                    const bool lit = (side == 0 ? i : 4 + i) == machine;
                    const auto d = juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ side == 0 ? 33.0f : 75.0f, 45.0f + 7.0f * (float) i });
                    g.setColour (lit ? juce::Colour (0xff8dff7a) : juce::Colour (0xff0d3a47));
                    g.fillEllipse (d);
                }
            break;
        }
        case PedalDef::Decor::tuner:
        {
            const auto screen = juce::Rectangle<float> (14.0f, 10.0f, 84.0f, 40.0f);
            const auto lcdInk = bedroom::lcd (g, screen, 3.0f);

            // Static look on the shelf; live on the board (dark while bypassed).
            juce::String name = def.displayText;
            int lit = 3;              // centre LED
            bool show = true;
            if (look.liveCount >= 2)
            {
                show = look.live[1] > 0.5f;
                if (look.live[0] < 0.0f)
                {
                    name = "-";
                    lit = -1;
                }
                else
                {
                    static const char* const names[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
                    const int n = juce::roundToInt (look.live[0]);
                    const float cents = (look.live[0] - (float) n) * 100.0f;
                    name = names[((n % 12) + 12) % 12];
                    // In tune (within 3 cents): the centre LED; else 1-3 LEDs out by 1/3/~17+ cents steps.
                    if (std::abs (cents) <= 3.0f) lit = 3;
                    else lit = 3 + (cents > 0.0f ? 1 : -1) * juce::jlimit (1, 3, 1 + (int) (std::abs (cents) / 17.0f));
                }
            }
            if (show)
            {
                const auto on = lcdInk, sharpFlat = juce::Colour (0xff8a1d14);
                g.setColour (lit == 3 ? on : sharpFlat);
                g.setFont (Fonts::ui (15.0f, true));
                g.drawText (name, screen.withHeight (26.0f).translated (0.0f, 3.0f), juce::Justification::centred);
                for (int i = 0; i < 7; ++i)
                {
                    g.setColour (i == lit ? (i == 3 ? on : sharpFlat) : lcdInk.withAlpha (0.15f));
                    g.fillRect (juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ 38.0f + 6.0f * (float) i, 39.0f }));
                }
            }
            break;
        }
        case PedalDef::Decor::meter:
        {
            // Gain-reduction meter: 2 dB a dot, green / amber / red.
            const int litDots = look.liveCount >= 1 ? juce::jlimit (0, 10, juce::roundToInt (look.live[0] / 2.0f)) : -1;
            for (int i = 0; i < 10; ++i)
            {
                auto c = col (def.displayColour);
                if (i < litDots)
                    c = i < 5 ? juce::Colour (0xff6dff6a) : i < 8 ? juce::Colour (0xffffc23a) : juce::Colour (0xffff4a3a);
                g.setColour (c);
                g.fillEllipse (juce::Rectangle<float> (4.0f, 4.0f).withCentre ({ 24.5f + 7.0f * (float) i, 70.5f }));
            }
            break;
        }
        case PedalDef::Decor::none:
            break;
    }
}


/** The pedal name 10% larger than its designed size, shrunk back (never below the original) where it
    would run into the controls or display above it, the LED or controls below it, or the pedal's edges. */
static float nameSizeFor (const PedalDef& def, float tracking)
{
    const auto lines = juce::StringArray::fromLines (def.name);
    const float w = def.width();
    float topLimit = 0.0f, bottomLimit = PedalPainter::ledY - 5.0f;
    for (const auto& c : def.controls)
    {
        const float half = c.kind == ControlDef::Kind::slider ? c.size * 0.5f : c.size * 0.5f;
        if (c.y < def.nameY) topLimit = std::max (topLimit, c.y + half + 7.5f);   // control + its label
        else                 bottomLimit = std::min (bottomLimit, c.y - half - 1.0f);
    }
    switch (def.decor)
    {
        case PedalDef::Decor::display: topLimit = std::max (topLimit, 37.0f); break;
        case PedalDef::Decor::tuner:   topLimit = std::max (topLimit, 51.0f); break;
        case PedalDef::Decor::meter:   topLimit = std::max (topLimit, 73.5f); break;
        case PedalDef::Decor::none:    break;
    }
    auto fits = [&] (float size)
    {
        const auto font = Fonts::lettering (size);
        const float fh = font.getHeight();
        const float lineH = fh * (lines.size() > 1 ? 0.74f : 1.15f);
        const float half = (float) (lines.size() - 1) * lineH * 0.5f + fh * 0.42f;   // visible ink, not the font box
        if (def.nameY - half < topLimit || def.nameY + half > bottomLimit) return false;
        for (const auto& l : lines)
        {
            const float lw = juce::GlyphArrangement::getStringWidth (font, l) + tracking * fh * (float) (l.length() - 1);
            if (lw > w - 14.0f) return false;
        }
        return true;
    };
    for (float sz = def.nameSize * 1.1f; sz > def.nameSize; sz -= 0.1f)
        if (fits (sz)) return sz;
    return def.nameSize;
}

//==============================================================================
namespace
{
    /** Everything that can change how a pedal looks, flattened for comparison. */
    std::vector<float> lookKey (const BoardModel::PedalState& st, const PedalPainter::Look& look, float w, float scale)
    {
        std::vector<float> k;
        k.reserve (st.values.size() + 20);
        k.push_back (w); k.push_back (scale);
        k.push_back (st.on ? 1.0f : 0.0f); k.push_back (st.onB ? 1.0f : 0.0f);
        for (float v : st.values) k.push_back (v);
        k.push_back (look.hover ? 1.0f : 0.0f);
        k.push_back ((float) look.footswitchHover); k.push_back ((float) look.footswitchPressed);
        k.push_back (look.footswitchPressed >= 0 ? look.pressAmount : 0.0f);
        k.push_back (look.showCategory ? 1.0f : 0.0f); k.push_back (look.showLabels ? 1.0f : 0.0f);
        k.push_back ((float) look.activeControl);
        k.push_back ((float) look.liveCount);
        for (int i = 0; i < look.liveCount; ++i) k.push_back (look.live[(size_t) i]);
        return k;
    }

    struct CachedPedal { std::vector<float> key; juce::Image image; juce::uint32 lastUsed = 0; };
    std::map<const PedalDef*, std::vector<CachedPedal>>& pedalCache()
    {
        static std::map<const PedalDef*, std::vector<CachedPedal>> c;   // message thread only
        return c;
    }
    std::map<const PedalDef*, std::map<juce::String, juce::Image>>& bodyCache()
    {
        static std::map<const PedalDef*, std::map<juce::String, juce::Image>> c;   // message thread only
        return c;
    }
    constexpr float cachePadL = 34.0f, cachePadT = 30.0f, cachePadR = 44.0f, cachePadB = 52.0f;   // room for shadows (design units)
}

void PedalPainter::draw (juce::Graphics& g, const PedalDef& def, const BoardModel::PedalState& st,
                         juce::Rectangle<float> bounds, const Look& look)
{
    if (bounds.getWidth() < 1.0f) return;
    const float dpr = g.getInternalContext().getPhysicalPixelScaleFactor();
    const float s = bounds.getWidth() / def.width();            // design units -> component pixels
    const float px = s * dpr;                                    // design units -> device pixels
    if (px <= 0.0f || px > 12.0f) { drawDirect (g, def, st, bounds, look, 0); return; }

    auto key = lookKey (st, look, bounds.getWidth(), dpr);
    auto& entries = pedalCache()[&def];
    static juce::uint32 clock = 0;
    ++clock;

    const CachedPedal* hit = nullptr;
    for (auto& e : entries)
        if (e.key == key) { e.lastUsed = clock; hit = &e; break; }

    if (hit == nullptr)
    {
        const int W = juce::roundToInt ((def.width() + cachePadL + cachePadR) * px);
        const int H = juce::roundToInt ((PedalDef::height + cachePadT + cachePadB) * px);
        auto local = look; local.alpha = 1.0f;
        const auto inner = juce::Rectangle<float> (cachePadL * s, cachePadT * s, bounds.getWidth(), bounds.getHeight());

        // The body (box, paint, wear, name) doesn't depend on any setting, so it's rendered once per
        // size and reused; only the moving parts are drawn on top. Keeps knob turning smooth in close-ups.
        auto& bodies = bodyCache()[&def];
        const auto bodyKey = juce::String (bounds.getWidth(), 2) + "@" + juce::String (dpr, 3) + (look.showCategory ? "c" : "");
        auto& bodyImg = bodies[bodyKey];
        if (! bodyImg.isValid())
        {
            if (bodies.size() > 4) { bodies.clear(); }
            auto& fresh = bodyCache()[&def][bodyKey];
            fresh = juce::Image (juce::Image::ARGB, juce::jmax (1, W), juce::jmax (1, H), true);
            juce::Graphics bg (fresh);
            bg.addTransform (juce::AffineTransform::scale (dpr));
            drawDirect (bg, def, st, inner, local, 1);
        }
        const auto& bodyImage = bodyCache()[&def][bodyKey];

        juce::Image img (juce::Image::ARGB, juce::jmax (1, W), juce::jmax (1, H), true);
        {
            juce::Graphics ig (img);
            ig.setOpacity (1.0f);
            ig.drawImageAt (bodyImage, 0, 0);
            ig.addTransform (juce::AffineTransform::scale (dpr));
            drawDirect (ig, def, st, inner, local, 2);
        }
        const size_t maxEntries = (size_t) W * (size_t) H > 1200000 ? 2 : 6;   // close-ups are big: keep fewer
        while (entries.size() >= maxEntries)
        {
            auto oldest = std::min_element (entries.begin(), entries.end(), [] (auto& a, auto& b) { return a.lastUsed < b.lastUsed; });
            entries.erase (oldest);
        }
        entries.push_back ({ std::move (key), img, clock });
        hit = &entries.back();
    }

    // Snap to the device-pixel grid so the cached image lands 1:1 (no resampling blur).
    const float ox = std::round ((bounds.getX() - cachePadL * s) * dpr) / dpr;
    const float oy = std::round ((bounds.getY() - cachePadT * s) * dpr) / dpr;
    juce::Graphics::ScopedSaveState ss (g);
    g.setOpacity (look.alpha);
    g.setImageResamplingQuality (juce::Graphics::lowResamplingQuality);
    g.drawImageTransformed (hit->image, juce::AffineTransform::scale (1.0f / dpr).translated (ox, oy));
}

void PedalPainter::drawDirect (juce::Graphics& g, const PedalDef& def, const BoardModel::PedalState& st,
                               juce::Rectangle<float> bounds, const Look& look, int layer)
{
    // layer 0 = everything; 1 = the body only (box, finish, name, category: never changes);
    // 2 = the moving parts only (screen, controls, LEDs, footswitches, hover).
    const bool drawBody = layer != 2, drawLive = layer != 1;
    juce::Graphics::ScopedSaveState save (g);
    g.addTransform (transformFor (def, bounds));
    if (look.alpha < 1.0f)
        g.beginTransparencyLayer (look.alpha);

    const float w = def.width(), h = PedalDef::height;
    const auto body = juce::Rectangle<float> (0.0f, 0.0f, w, h);
    const auto bodyColour = col (def.body).withMultipliedSaturation (std::strcmp (def.id, "goldenHour") == 0 ? 0.835f : 0.78f).withMultipliedBrightness (0.96f);   // a little less toy-like
    const auto text = col (def.text);

    if (drawBody)
    {
    // Shadow, enclosure, finish
    // A real box: seen from slightly above and in front, so the front wall shows below the face.
    const float depth = 11.0f;
    const auto box = body.withBottom (h + depth);
    juce::DropShadow (juce::Colours::black.withAlpha (0.4f), 24, { 9, 16 }).drawForRectangle (g, box.toNearestInt());    // cast shadow, light from top-left
    juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 5, { 2, 2 }).drawForRectangle (g, box.toNearestInt());      // contact shadow where it meets the board
    {
        // front wall: same paint, in shade; lit a touch on the left, darker towards the right
        const auto wall = juce::Rectangle<float> (0.0f, h - 12.0f, w, depth + 12.0f);
        juce::ColourGradient side (bodyColour.darker (0.5f), 0.0f, 0.0f, bodyColour.darker (1.1f), w, 0.0f, false);
        side.addColour (0.15, bodyColour.darker (0.4f));
        g.setGradientFill (side);
        g.fillRoundedRectangle (wall, 10.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, 0.0f, h, juce::Colours::black.withAlpha (0.45f), 0.0f, h + depth, false));
        g.fillRoundedRectangle (wall, 10.0f);
        // right-hand wall in deeper shade (light comes from the left)
        g.setGradientFill (juce::ColourGradient (juce::Colours::transparentBlack, w - 5.0f, 0.0f, juce::Colours::black.withAlpha (0.35f), w, 0.0f, false));
        g.fillRoundedRectangle (box, 10.0f);
        // a hint of the bottom edge catching light from the board
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.drawHorizontalLine ((int) (h + depth - 1.0f), 10.0f, w - 10.0f);
    }
    g.setColour (bodyColour.darker (0.45f));
    g.fillRoundedRectangle (body, 10.0f);
    const auto face = body.reduced (0.9f).withTrimmedBottom (1.2f);
    g.setGradientFill (juce::ColourGradient (bodyColour.brighter (0.08f), 0.0f, 0.0f, bodyColour.darker (0.1f), 0.0f, h, false));
    g.fillRoundedRectangle (face, 9.3f);
    {
        juce::Graphics::ScopedSaveState s2 (g);
        juce::Path clip; clip.addRoundedRectangle (face, 9.3f);
        g.reduceClipRegion (clip);
        g.drawImageTransformed (surface::wear (def.name, w, h, def.footswitches, footswitchY, 10.0f),
                                juce::AffineTransform::scale (1.0f / surface::pxPerUnit));
        // Anisotropic sheen: the lamp stretched into a soft diagonal band across the brushing,
        // with a fainter second band lower down.
        auto band = [&] (float cx, float cy, float halfWidth, float alpha)
        {
            const juce::Point<float> dir (0.7071f, 0.7071f);    // across the band = along the grain, so the band crosses it
            juce::ColourGradient gr (juce::Colours::white.withAlpha (0.0f), cx - dir.x * halfWidth, cy - dir.y * halfWidth,
                                     juce::Colours::white.withAlpha (0.0f), cx + dir.x * halfWidth, cy + dir.y * halfWidth, false);
            gr.addColour (0.5, juce::Colours::white.withAlpha (alpha));
            gr.addColour (0.35, juce::Colours::white.withAlpha (alpha * 0.35f));
            gr.addColour (0.65, juce::Colours::white.withAlpha (alpha * 0.35f));
            g.setGradientFill (gr);
            g.fillRect (face);
        };
        band (w * 0.45f, h * 0.18f, 46.0f, 0.13f);
        band (w * 0.6f,  h * 0.72f, 34.0f, 0.05f);
        // falloff away from the light: the far corner sits a little in shadow
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), w * 0.3f, h * 0.25f,
                                                 juce::Colours::black.withAlpha (0.16f), w * 1.05f, h * 1.05f, false));
        g.fillRect (face);
    }
    // rolled edge: light on the top lip, shadow along the bottom
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.drawLine (9.0f, 1.2f, w - 9.0f, 1.2f, 0.7f);
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawRoundedRectangle (face.reduced (0.4f), 9.0f, 0.6f);
    // the rounded front lip: a soft highlight just above the turn, a dark crease at it
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.0f), 0.0f, h - 5.0f, juce::Colours::white.withAlpha (0.14f), 0.0f, h - 1.5f, false));
    g.fillRect (juce::Rectangle<float> (8.0f, h - 5.0f, w - 16.0f, 3.5f));
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.drawLine (9.0f, h + 0.2f, w - 9.0f, h + 0.2f, 0.8f);

    }

    if (drawLive)
    {
    drawDecor (g, def, st, look);

    // Controls
    for (size_t i = 0; i < def.controls.size(); ++i)
    {
        const auto& c = def.controls[i];
        const float v = i < st.values.size() ? st.values[i] : c.defaultValue;
        switch (c.kind)
        {
            case ControlDef::Kind::knob:   drawKnob (g, c, v); if (c.qIcons) drawQIcons (g, c, text); break;
            case ControlDef::Kind::toggle: drawToggle (g, c, v); break;
            case ControlDef::Kind::slider: drawSlider (g, c, v); break;
        }
    }

    // Labels, after all the controls so none of them covers a label. Where a
    // control sits close below, the label shrinks just enough to clear it.
    if (look.showLabels)
        for (size_t i = 0; i < def.controls.size(); ++i)
        {
            if (look.activeControl == (int) i) continue;   // its value tag is drawn last, on top of everything
            const auto& c = def.controls[i];
            const float below = c.kind == ControlDef::Kind::knob ? c.size * 0.5f + 1.5f
                              : c.kind == ControlDef::Kind::toggle ? c.size * 0.5f + 2.5f
                              : c.size * 0.5f + 1.5f;
            const float labelW = c.kind == ControlDef::Kind::slider ? 16.0f : 44.0f;
            float fontH = c.kind == ControlDef::Kind::slider ? 3.5f : 4.8f;
            const auto label = PedalPainter::labelText (def, st, (int) i);
            const float halfText = juce::jmin (labelW, trackedWidth (label, Fonts::label (fontH), 0.08f)) * 0.5f;
            for (const auto& o : def.controls)
            {
                if (&o == &c || o.y <= c.y || std::abs (o.x - c.x) > o.size * 0.5f + halfText + 0.5f) continue;
                const float room = (o.y - o.size * 0.5f) - (c.y + below) - 1.05f;
                fontH = juce::jmin (fontH, juce::jmax (3.2f, room / 1.1f));
            }
            const auto area = juce::Rectangle<float> (labelW, fontH + 1.5f).withCentre ({ c.x, c.y + below + fontH * 0.6f });
            g.setColour (text.withAlpha (0.9f));
            drawTracked (g, label, Fonts::label (fontH), 0.08f, area, juce::Justification::centred);
        }

    }

    if (drawBody)
    {
    // Name: 10% larger than designed, or as large as fits between the controls above and the LED below
    {
        const float tracking = def.slots == 2 ? 0.08f : 0.05f;
        const float size = nameSizeFor (def, tracking);
        drawLettering (g, def.name, Fonts::lettering (size), tracking, text, def.nameY, w);
    }

    }

    // LED(s), footswitch(es), category
    for (int f = 0; f < (drawLive ? def.footswitches : 0); ++f)
    {
        const auto fs = footswitchCentre (def, f);
        drawLed (g, { fs.x, ledY }, f == 0 ? st.on : st.onB);
        drawFootswitch (g, fs, footswitchRadius, look.footswitchHover == f, look.footswitchPressed == f ? look.pressAmount : 0.0f);
    }
    if (look.showCategory && drawBody)
    {
        g.setColour (text.withAlpha (0.8f));
        drawTracked (g, def.category, Fonts::label (8.5f), 0.16f, { 0.0f, categoryY - 5.0f, w, 10.0f }, juce::Justification::centred);
    }

    // "Click to open" hover
    if (look.hover && drawLive)
    {
        g.setColour (juce::Colours::white.withAlpha (0.05f));
        g.fillRoundedRectangle (body, 10.0f);
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.drawRoundedRectangle (juce::Rectangle<float> (0.0f, 0.0f, w, h).expanded (4.0f), 13.0f, 2.0f);
    }

    // The value being set: about twice the size of the labels, on a dark tag,
    // over everything else (knobs, name, footswitch)
    if (drawLive && look.showLabels && look.activeControl >= 0 && look.activeControl < (int) def.controls.size())
    {
        const int i = look.activeControl;
        const auto& c = def.controls[(size_t) i];
        const float below = c.kind == ControlDef::Kind::knob ? c.size * 0.5f + 1.5f
                          : c.kind == ControlDef::Kind::toggle ? c.size * 0.5f + 2.5f
                          : c.size * 0.5f + 1.5f;
        const auto value = PedalPainter::valueText (def, st, i);
        const float valueH = c.kind == ControlDef::Kind::slider ? 5.6f : 7.6f;
        const auto font = Fonts::label (valueH);
        const float tw = trackedWidth (value, font, 0.04f) + valueH * 0.9f;
        const auto tag = juce::Rectangle<float> (tw, valueH * 1.35f).withCentre ({ c.x, c.y + below + valueH * 0.72f });
        g.setColour (juce::Colours::black.withAlpha (0.35f));
        g.fillRoundedRectangle (tag.translated (0.0f, 0.6f).expanded (0.4f), valueH * 0.32f);   // soft drop shadow
        g.setColour (juce::Colour (0xff141414).withAlpha (0.92f));
        g.fillRoundedRectangle (tag, valueH * 0.3f);
        g.setColour (juce::Colours::white);
        drawTracked (g, value, font, 0.04f, tag, juce::Justification::centred);
    }

    if (look.alpha < 1.0f)
        g.endTransparencyLayer();
}

} // namespace stompbox::ui
