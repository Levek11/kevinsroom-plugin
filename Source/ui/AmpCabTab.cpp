#include "AmpCabTab.h"
#include "Bedroom.h"
#include "AmpLook.h"
#include <cstdlib>
#include "../PluginProcessor.h"

namespace stompbox::ui
{

static const juce::String dot = juce::String::charToString ((juce::juce_wchar) 0x00b7);

//==============================================================================
AmpKnob::AmpKnob (juce::AudioProcessorValueTreeState& state, const char* paramID, const juce::String& l)
    : label (l), attachment (state, paramID, slider)
{
    slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::degreesToRadians (-140.0f), juce::degreesToRadians (140.0f), true);
    slider.setMouseDragSensitivity (220);
    slider.setDoubleClickReturnValue (true, 0.5);
    slider.setTitle (l);
    slider.setLookAndFeel (&amplook::knobLnF());   // chickenhead knobs
    slider.setPopupDisplayEnabled (false, false, nullptr);
    slider.onDragStart = slider.onDragEnd = slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}

void AmpKnob::resized()
{
    // padded so the knob's shadow has room (see amplook::knobShadowPad)
    slider.setBounds (getLocalBounds().removeFromTop (getWidth() - amplook::knobShadowPad));
}

void AmpKnob::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat().withTrimmedTop ((float) (getWidth() - 2 * amplook::knobShadowPad) + 4.0f);
    const bool dragging = slider.isMouseButtonDown();
    g.setColour (dragging ? juce::Colour (0xff120d05) : juce::Colour (0xff2a2112));   // engraved into the gold plate
    drawTracked (g, dragging ? juce::String (slider.getValue() * 10.0, 1) : label,
                 Fonts::label (13.0f), 0.1f, area.removeFromTop (17.0f), juce::Justification::centred);
}

//==============================================================================
ChannelSwitch::ChannelSwitch (juce::RangedAudioParameter& param)
    : attachment (param, [this] (float v) { update (v); })
{
    normal.onClick = [this] { attachment.setValueAsCompleteGesture (0.0f); };
    topBoost.onClick = [this] { attachment.setValueAsCompleteGesture (1.0f); };
    normal.setTitle ("Normal channel");
    topBoost.setTitle ("Top Boost channel");
    addAndMakeVisible (normal);
    addAndMakeVisible (topBoost);
    attachment.sendInitialUpdate();
}

void ChannelSwitch::update (float v)
{
    normal.setToggleState (v < 0.5f, juce::dontSendNotification);
    topBoost.setToggleState (v >= 0.5f, juce::dontSendNotification);
}

void ChannelSwitch::resized()
{
    // stacked: Normal on top, Top Boost below
    auto r = getLocalBounds().reduced (3);
    normal.setBounds (r.removeFromTop ((r.getHeight() - 2) / 2));
    r.removeFromTop (2);
    topBoost.setBounds (r);
}

void ChannelSwitch::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    // recessed slot cut into the plate
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    g.fillRoundedRectangle (r.translated (0.0f, 1.0f), 6.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff050505), 0.0f, r.getY(), juce::Colour (0xff1a1a1c), 0.0f, r.getBottom(), false));
    g.fillRoundedRectangle (r, 6.0f);
}

void ChannelSwitch::Segment::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto r = getLocalBounds().toFloat();
    const bool on = getToggleState();
    if (on)
    {
        g.setColour (colours::accent);
        g.fillRoundedRectangle (r, 4.0f);
    }
    else if (over)
    {
        g.setColour (juce::Colours::white.withAlpha (0.06f));
        g.fillRoundedRectangle (r, 4.0f);
    }
    g.setColour (on ? juce::Colours::white : colours::muted);
    drawTracked (g, getButtonText(), Fonts::label (13.0f), 0.08f, r, juce::Justification::centred);
}

//==============================================================================
CabCard::CabCard (StompBoxProcessor& p) : processor (p)
{
    for (int side = 0; side < 2; ++side)
    {
        auto& sl = slots[(size_t) side];
        sl.load.onClick = [this, side] { chooseFile (side); };
        sl.clear.onClick = [this, side] { processor.clearIR (side); error.clear(); refresh(); };
        sl.load.setTooltip ("Load a WAV or AIFF cab impulse response. It's copied into the project, so it travels with it.");
        addAndMakeVisible (sl.load);
        addAndMakeVisible (sl.clear);
    }
    link.setTooltip ("Linked: one IR on both amps. Unlinked: a different IR on the left and right amps.");
    link.onClick = [this] { processor.setCabLinked (link.getToggleState()); refresh(); };
    addAndMakeVisible (link);
    refresh();
    startTimerHz (5);
}

// The sidebar is drawn about 25% larger than it used to be (same width), so it's easy to read.
int CabCard::preferredHeight() const
{
    return linked ? 330 : 440;
}

void CabCard::timerCallback()
{
    if (processor.getIRVersion() != shownVersion)
        refresh();
}

void CabCard::refresh()
{
    shownVersion = processor.getIRVersion();
    const bool wasLinked = linked;
    linked = processor.isCabLinked();
    link.setToggleState (linked, juce::dontSendNotification);

    for (int side = 0; side < 2; ++side)
    {
        auto& sl = slots[(size_t) side];
        const auto ir = processor.getIR (side);
        sl.valid = ir.isValid();
        if (sl.valid)
        {
            sl.name = ir.name;
            sl.detail = juce::String (ir.samples.getNumSamples() * 1000.0 / ir.sampleRate, 0) + " ms  " + dot + "  "
                      + juce::String (ir.sampleRate / 1000.0, 1) + " kHz"
                      + (linked ? "  " + dot + "  applied to L and R" : juce::String());
            sl.overview = ir.overview (48);
        }
        else
        {
            sl.name = "No IR loaded";
            sl.detail = side == 0 ? (linked ? "Using a basic speaker filter. Load your York Audio or ToneFactor IR."
                                            : "Empty: uses the right IR, or a basic speaker filter")
                                  : "Empty: uses the left IR";
            sl.overview.clear();
        }
        sl.clear.setEnabled (sl.valid);
    }
    const bool showRight = ! linked;
    slots[1].load.setVisible (showRight);
    slots[1].clear.setVisible (showRight);

    if (wasLinked != linked && onHeightChanged)
        onHeightChanged();
    resized();
    repaint();
}

void CabCard::chooseFile (int side)
{
    chooser = std::make_unique<juce::FileChooser> (linked ? "Load a cab IR" : (side == 0 ? "Load the left cab IR" : "Load the right cab IR"),
                                                   processor.getLastIRFolder(), "*.wav;*.aif;*.aiff");
    juce::Component::SafePointer<CabCard> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [safe, side] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        const auto file = fc.getResult();
        if (file == juce::File()) return;
        const auto r = safe->processor.loadIRFile (file, side);
        safe->error = r.failed() ? r.getErrorMessage() : juce::String();
        safe->refresh();
    });
}

void CabCard::resized()
{
    auto r = getLocalBounds().reduced (22);
    link.setBounds (r.getRight() - 118, r.getY() - 4, 118, 26);

    if (linked)
    {
        r.removeFromTop (17 + 15 + 80 + 15 + 55 + 15);
        auto row = r.removeFromTop (42);
        slots[0].load.setBounds (row.removeFromLeft (130));
        row.removeFromLeft (10);
        slots[0].clear.setBounds (row.removeFromLeft (90));
        return;
    }

    r.removeFromTop (17 + 15);
    for (int side = 0; side < 2; ++side)
    {
        auto slot = r.removeFromTop (134);
        auto row = slot.removeFromBottom (36);
        slots[(size_t) side].load.setBounds (row.removeFromLeft (126));
        row.removeFromLeft (10);
        slots[(size_t) side].clear.setBounds (row.removeFromLeft (84));
        r.removeFromTop (15);
    }
}

void CabCard::paintOverview (juce::Graphics& g, juce::Rectangle<float> wave, const std::vector<float>& ov, const juce::String& emptyText)
{
    g.setColour (juce::Colour (0xff141416));
    g.fillRoundedRectangle (wave, 8.0f);
    if (ov.empty())
    {
        g.setColour (colours::faint);
        g.setFont (Fonts::mono (15.0f));
        g.drawText (emptyText, wave, juce::Justification::centred);
        return;
    }
    auto inner = wave.reduced (10.0f, 6.0f);
    const float bw = inner.getWidth() / (float) ov.size();
    for (size_t i = 0; i < ov.size(); ++i)
    {
        const float v = juce::jlimit (0.04f, 1.0f, std::sqrt (ov[i]));
        const float t = (float) i / (float) ov.size();
        g.setColour (colours::accent.interpolatedWith (juce::Colour (0xff3a2f1d), t));
        g.fillRoundedRectangle (inner.getX() + (float) i * bw, inner.getCentreY() - v * inner.getHeight() * 0.5f,
                                juce::jmax (1.5f, bw - 2.0f), v * inner.getHeight(), 1.0f);
    }
}

void CabCard::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (colours::card);
    g.fillRoundedRectangle (bounds, 12.0f);
    g.setColour (colours::cardBorder);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 12.0f, 1.0f);

    auto r = bounds.reduced (22.0f);
    g.setColour (colours::muted);
    drawTracked (g, "CAB IR", Fonts::mono (14.0f), 0.12f, r.removeFromTop (17.0f), juce::Justification::left);
    r.removeFromTop (15.0f);

    if (linked)
    {
        const auto& sl = slots[0];
        auto nameArea = r.removeFromTop (80.0f);
        g.setColour (colours::text);
        g.setFont (Fonts::ui (19.0f, true));
        g.drawText (sl.name, nameArea.removeFromTop (26.0f), juce::Justification::left, true);
        g.setColour (colours::muted);
        g.setFont (Fonts::mono (14.0f));
        g.drawFittedText (sl.detail, nameArea.toNearestInt(), juce::Justification::topLeft, 3, 1.0f);
        r.removeFromTop (15.0f);
        paintOverview (g, r.removeFromTop (55.0f), sl.overview, "Empty");
        r.removeFromTop (15.0f + 42.0f + 15.0f);
    }
    else
    {
        for (int side = 0; side < 2; ++side)
        {
            const auto& sl = slots[(size_t) side];
            auto slot = r.removeFromTop (134.0f);
            auto head = slot.removeFromTop (24.0f);
            g.setColour (colours::accent);
            drawTracked (g, side == 0 ? "LEFT" : "RIGHT", Fonts::mono (13.0f), 0.12f, head.removeFromLeft (58.0f), juce::Justification::left);
            g.setColour (sl.valid ? colours::text : colours::muted);
            g.setFont (Fonts::ui (17.0f, true));
            g.drawText (sl.name, head, juce::Justification::left, true);
            g.setColour (colours::muted);
            g.setFont (Fonts::mono (14.0f));
            g.drawText (sl.detail, slot.removeFromTop (20.0f), juce::Justification::left, true);
            slot.removeFromTop (5.0f);
            paintOverview (g, slot.removeFromTop (35.0f), sl.overview, side == 0 ? "Empty" : "Empty: same as left");
            r.removeFromTop (15.0f);
        }
    }

    g.setFont (Fonts::mono (14.0f));
    if (error.isNotEmpty())
    {
        g.setColour (juce::Colour (0xffe07a6f));
        g.drawFittedText (error, r.toNearestInt(), juce::Justification::topLeft, 4, 1.0f);
    }
    else
    {
        g.setColour (colours::faint);
        g.drawFittedText (linked ? juce::String ("Saved inside the project, so it travels with it.")
                                 : juce::String ("Two different IRs are lined up automatically, so the guitar stays full in mono. Saved in the project."),
                          r.toNearestInt(), juce::Justification::topLeft, 4, 1.0f);
    }
}

void CabCard::LinkSwitch::paintButton (juce::Graphics& g, bool over, bool)
{
    auto r = getLocalBounds().toFloat();
    const bool on = getToggleState();
    auto pill = r.removeFromRight (38.0f).withSizeKeepingCentre (38.0f, 20.0f);
    g.setColour (on ? colours::accent : colours::segmentOn);
    g.fillRoundedRectangle (pill, 10.0f);
    g.setColour (juce::Colours::white);
    g.fillEllipse (juce::Rectangle<float> (15.0f, 15.0f).withCentre ({ on ? pill.getRight() - 10.0f : pill.getX() + 10.0f, pill.getCentreY() }));
    g.setColour (over ? colours::text : colours::muted);
    g.setFont (Fonts::mono (14.0f));
    g.drawText ("Link L/R", r.withTrimmedRight (8.0f), juce::Justification::centredRight);
}

//==============================================================================
OutputCard::OutputCard (juce::AudioProcessorValueTreeState& state)
    : attachment (state, "outputLevel", slider)
{
    slider.setSliderStyle (juce::Slider::LinearHorizontal);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setDoubleClickReturnValue (true, -4.0);
    slider.setTitle ("Output level");
    slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}

void OutputCard::resized()
{
    slider.setBounds (getLocalBounds().reduced (22).withTrimmedTop (17 + 15 + 22 + 6).removeFromTop (30));
}

void OutputCard::paint (juce::Graphics& g)
{
    auto bounds = getLocalBounds().toFloat();
    g.setColour (colours::card);
    g.fillRoundedRectangle (bounds, 12.0f);
    g.setColour (colours::cardBorder);
    g.drawRoundedRectangle (bounds.reduced (0.5f), 12.0f, 1.0f);

    auto r = bounds.reduced (22.0f);
    g.setColour (colours::muted);
    drawTracked (g, "OUTPUT", Fonts::mono (14.0f), 0.12f, r.removeFromTop (17.0f), juce::Justification::left);
    r.removeFromTop (15.0f);
    const double v = slider.getValue();
    g.setColour (colours::textSoft);
    g.setFont (Fonts::mono (15.5f));
    g.drawText ("Level  " + dot + "  " + juce::String (v > 0 ? "+" : "") + juce::String (v, 1) + " dB",
                r.removeFromTop (22.0f), juce::Justification::left);
}

//==============================================================================
AmpCabTab::AmpCabTab (StompBoxProcessor& p)
    : processor (p),
      channel (*p.apvts.getParameter ("ampChannel")),
      volume (p.apvts, "ampVolume", "VOLUME"),
      treble (p.apvts, "ampTreble", "TREBLE"),
      bass   (p.apvts, "ampBass",   "BASS"),
      cut    (p.apvts, "ampCut",    "CUT"),
      master (p.apvts, "ampMaster", "MASTER"),
      cabCard (p),
      outputCard (p.apvts)
{
    setOpaque (true);
    for (auto* c : std::initializer_list<juce::Component*> { &channel, &volume, &treble, &bass, &cut, &master, &cabCard, &outputCard })
        addAndMakeVisible (c);
    cabCard.onHeightChanged = [this] { resized(); };
}

juce::Rectangle<float> AmpCabTab::ampBounds() const
{
    const auto main = getLocalBounds().withTrimmedRight (asideWidth).toFloat();
    // The amp has the room to itself now: bigger, standing on the floor.
    return juce::Rectangle<float> (870.0f, 526.0f).withCentre ({ main.getCentreX(), main.getY() + 420.0f });
}

juce::Rectangle<float> AmpCabTab::controlPanelBounds() const
{
    return ampBounds().reduced (22.0f).removeFromTop (128.0f);
}

void AmpCabTab::resized()
{
    const auto panel = controlPanelBounds().toNearestInt();
    channel.setBounds (panel.getX() + 34, panel.getCentreY() - 37, 128, 74);

    const int knobW = 63, labelH = 25;   // knobs and labels 5% larger
    const int left = panel.getX() + 230, right = panel.getRight() - 84;
    const int gap = (right - left - 5 * knobW) / 4;   // spread the knobs across the wider plate
    int x = left;
    const int y = panel.getCentreY() - (knobW + labelH) / 2 + 4;
    for (auto* k : { &volume, &treble, &bass, &cut, &master })
    {
        k->setBounds (x - amplook::knobShadowPad, y, knobW + 2 * amplook::knobShadowPad, knobW + labelH);
        x += knobW + gap;
    }

    auto aside = getLocalBounds().removeFromRight (asideWidth).reduced (22, 24);
    cabCard.setBounds (aside.removeFromTop (cabCard.preferredHeight()));
    aside.removeFromTop (18);
    outputCard.setBounds (aside.removeFromTop (128));
}

void AmpCabTab::paint (juce::Graphics& g)
{
    // Nothing painted here moves (the knobs and switch are their own components), so it's cached.
    cache.draw (g, getLocalBounds(), {}, [this] (juce::Graphics& cg) { paintRoom (cg); });
}

void AmpCabTab::paintRoom (juce::Graphics& g)
{
    const auto main = getLocalBounds().withTrimmedRight (asideWidth).toFloat();

    // --- Room: the minimal room, on acoustic foam (the Smoother tab keeps the plain wall)
    bedroom::minimalRoom (g, main, bedroom::Wall::foam);

    // --- The amp ------------------------------------------------------------------
    const auto amp = ampBounds();

    // floor shadow: soft and wide, then tight contact under the feet
    for (int k = 0; k < 6; ++k)
    {
        g.setColour (juce::Colours::black.withAlpha (0.08f));
        g.fillEllipse (amp.getX() - 10.0f + (float) k * 6.0f, amp.getBottom() - 12.0f + (float) k, amp.getWidth() + 30.0f - (float) k * 12.0f, 40.0f - (float) k * 4.0f);
    }
    // rubber feet
    for (float fx : { amp.getX() + 40.0f, amp.getRight() - 96.0f })
    {
        const auto foot = juce::Rectangle<float> (56.0f, 12.0f).withPosition (fx, amp.getBottom() - 5.0f);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2a2a2c), 0.0f, foot.getY(), juce::Colour (0xff050506), 0.0f, foot.getBottom(), false));
        g.fillRoundedRectangle (foot, 5.0f);
    }

    amplook::handle (g, { amp.getCentreX(), amp.getY() + 1.0f }, 200.0f);

    // cabinet in pebbled tolex, lit from the top-left
    {
        juce::Graphics::ScopedSaveState s (g);
        juce::Path box; box.addRoundedRectangle (amp, 14.0f);
        juce::DropShadow (juce::Colours::black.withAlpha (0.5f), 24, { 6, 10 }).drawForPath (g, box);
        g.reduceClipRegion (box);
        g.setColour (juce::Colour (0xff18181b));
        g.fillRect (amp);
        amplook::drawTexture (g, amplook::tolex (amp.getWidth(), amp.getHeight()), amp);
        g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.10f * amplook::lighting), amp.getX(), amp.getY(),
                                                 juce::Colours::black.withAlpha (0.35f * amplook::lighting), amp.getX() + amp.getWidth() * 0.45f, amp.getBottom(), false));
        g.fillRect (amp);
        // rounded edges: a lit top lip, darker sides
        g.setColour (juce::Colours::white.withAlpha (0.16f));
        g.fillRect (amp.withHeight (2.0f).reduced (12.0f, 0.0f).translated (0.0f, 1.0f));
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), amp.getRight() - 16.0f, 0.0f, juce::Colours::black.withAlpha (0.4f), amp.getRight(), 0.0f, false));
        g.fillRect (amp.withLeft (amp.getRight() - 16.0f));
    }
    for (int c = 0; c < 4; ++c) amplook::cornerCap (g, amp, c);

    // control plate: brushed gold, screwed to the cabinet
    const auto panel = controlPanelBounds();
    {
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.fillRoundedRectangle (panel.expanded (1.5f).translated (0.0f, 2.0f), 4.0f);
        juce::Graphics::ScopedSaveState s (g);
        juce::Path plate; plate.addRoundedRectangle (panel, 3.0f);
        g.reduceClipRegion (plate);
        juce::ColourGradient gold (juce::Colour (0xffe6c886), panel.getX(), panel.getY(), juce::Colour (0xffa47f3c), panel.getRight(), panel.getBottom(), false);
        gold.addColour (0.5, juce::Colour (0xffcdaa62));
        g.setGradientFill (gold);
        g.fillRect (panel);
        amplook::drawTexture (g, amplook::brushed (panel.getWidth(), panel.getHeight()), panel);
        // a soft band of reflected light across the brushing
        juce::ColourGradient band (juce::Colours::white.withAlpha (0.0f), panel.getX() + panel.getWidth() * 0.15f, 0.0f,
                                   juce::Colours::white.withAlpha (0.0f), panel.getX() + panel.getWidth() * 0.55f, 0.0f, false);
        band.addColour (0.5, juce::Colours::white.withAlpha (0.2f * amplook::lighting));
        g.setGradientFill (band);
        g.fillRect (panel);
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.0f), 0.0f, panel.getCentreY(), juce::Colours::black.withAlpha (0.18f * amplook::lighting), 0.0f, panel.getBottom(), false));
        g.fillRect (panel);
        g.setColour (juce::Colours::white.withAlpha (0.5f));
        g.drawHorizontalLine ((int) panel.getY(), panel.getX(), panel.getRight());
    }
    for (float sx : { panel.getX() + 9.0f, panel.getRight() - 9.0f })
        for (float sy : { panel.getY() + 9.0f, panel.getBottom() - 9.0f })
            amplook::screw (g, { sx, sy }, 2.4f, juce::Colour (0xffb08c4a));

    // pilot lamp
    const auto lampC = juce::Point<float> (panel.getRight() - 40.0f, panel.getCentreY() - 8.0f);
    amplook::jewelLamp (g, lampC, 7.0f, true);
    g.setColour (juce::Colour (0xff2a2112));
    drawTracked (g, "ON", Fonts::label (13.0f), 0.1f, juce::Rectangle<float> (44.0f, 17.0f).withCentre ({ lampC.x, lampC.y + 25.0f }), juce::Justification::centred);

    // piping between the plate and the grille, then the grille with its own piping
    auto grille = amp.reduced (22.0f).withTrimmedTop (128.0f + 20.0f);
    amplook::piping (g, juce::Line<float> (amp.getX() + 22.0f, grille.getY() - 9.0f, amp.getRight() - 22.0f, grille.getY() - 9.0f), 2.6f);
    amplook::grilleCloth (g, grille);
    amplook::piping (g, grille.expanded (1.0f), 4.0f, 3.4f);

    // cast badge, top-left of the cloth
    amplook::badge (g, "ROYAL 30", Fonts::lettering (41.0f), { grille.getX() + 34.0f, grille.getY() + 20.0f });

    // --- aside --------------------------------------------------------------------
    const auto aside = getLocalBounds().removeFromRight (asideWidth).toFloat();
    g.setColour (colours::aside);
    g.fillRect (aside);
    g.setColour (colours::headerLine);
    g.drawVerticalLine ((int) aside.getX(), aside.getY(), aside.getBottom());
}

} // namespace stompbox::ui
