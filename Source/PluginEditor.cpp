#include "PluginEditor.h"
#include "ui/Bedroom.h"

namespace stompbox::ui
{

//==============================================================================
void TabButton::paintButton (juce::Graphics& g, bool over, bool)
{
    auto r = getLocalBounds().toFloat();
    const bool on = getToggleState();
    g.setColour (on ? colours::text : over ? colours::textSoft : colours::muted);
    g.setFont (Fonts::handRegular (25.2f));   // tabs: the plain (unbolded) handwriting
    g.drawText (getButtonText(), r.withTrimmedBottom (3.0f), juce::Justification::centred);
    if (on)
    {
        g.setColour (colours::accent);
        g.fillRect (r.removeFromBottom (3.0f));
    }
}

void SegmentButton::paintButton (juce::Graphics& g, bool over, bool)
{
    const auto r = getLocalBounds().toFloat();
    const bool on = getToggleState();
    if (on || over)
    {
        g.setColour (on ? colours::segmentOn : juce::Colours::white.withAlpha (0.05f));
        g.fillRoundedRectangle (r, 10.0f);
    }
    g.setColour (on ? colours::text : colours::muted);
    g.setFont (Fonts::mono (19.8f));
    g.drawText (getButtonText(), r, juce::Justification::centred);
}

//==============================================================================
MainView::MainView (StompBoxProcessor& p) : processor (p), pedalboard (p), ampCab (p), smoother (p)
{
    for (auto* b : { (juce::Button*) &pedalboardTab, (juce::Button*) &ampTab, (juce::Button*) &smootherTab })
    {
        b->setRadioGroupId (1);
        addAndMakeVisible (b);
    }
    pedalboardTab.onClick = [this] { showTab (0); };
    ampTab.onClick = [this] { showTab (1); };
    smootherTab.onClick = [this] { showTab (2); };


    for (int i = 0; i < 3; ++i)
    {
        sizeButtons[i].onClick = [this, i] { setBoardSize (i); };
        addChildComponent (sizeButtons[i]);
    }
    sizeButtons[0].setTooltip ("Small board: 6 slots in one row");
    sizeButtons[1].setTooltip ("Medium board: 10 slots, two rows of 5");
    sizeButtons[2].setTooltip ("Large board: 14 slots, two rows of 7");
    updateBoardSizeButtons();

    addChildComponent (pedalboard);
    addChildComponent (ampCab);
    addChildComponent (smoother);
    addChildComponent (sizePrompt);
    showTab (0);
}

void MainView::updateBoardSizeButtons()
{
    const int current = (int) processor.getBoard().getSize();
    for (int i = 0; i < 3; ++i)
        sizeButtons[i].setToggleState (i == current, juce::dontSendNotification);
}

void MainView::setBoardSize (int size)
{
    using stompbox::board::BoardModel;
    const auto current = processor.getBoard();
    if ((int) current.getSize() == size)
        return;

    // Would any pedals have to come off? Try it on a copy first.
    auto trial = current;
    trial.setSize ((BoardModel::Size) size);
    juce::StringArray shelved;
    int pedalsOn = 0, slotsUsed = 0;
    const auto& cat = stompbox::board::catalog();
    for (int i = 0; i < (int) cat.size(); ++i)
        if (current.isOnBoard (i))
        {
            ++pedalsOn; slotsUsed += cat[(size_t) i].slots;
            if (! trial.isOnBoard (i)) shelved.add (displayName (cat[(size_t) i]));
        }

    auto apply = [this, size]
    {
        processor.editBoard ([size] (BoardModel& b) { return b.setSize ((BoardModel::Size) size); });
        updateBoardSizeButtons();
    };

    if (shelved.isEmpty()) { apply(); return; }

    // Keep the current size selected until the user decides.
    updateBoardSizeButtons();
    const char* const names[3] = { "Small", "Medium", "Large" };
    const int slots[3] = { 6, 10, 14 };
    const int n = shelved.size();
    const auto list = n == 1 ? shelved[0]
                    : shelved.joinIntoString (", ", 0, n - 1) + " and " + shelved[n - 1];
    const auto title = juce::String ("Switch to the ") + names[size] + " board?";
    const auto body = juce::String ("The ") + names[size] + " board has " + juce::String (slots[size]) + " slots, but your pedals use "
                    + juce::String (slotsUsed) + ". If you switch, " + list + (n == 1 ? " goes" : " go") + " back to the shelf.\n\n"
                    + "To choose which pedals stay, take pedals off the board until they fit in " + juce::String (slots[size]) + " slots.";
    sizePrompt.show (title, body, juce::String ("Keep ") + names[(int) current.getSize()],
                     juce::String ("Switch anyway"), apply);
}

void MainView::showTab (int index)
{
    currentTab = index;
    pedalboardTab.setToggleState (index == 0, juce::dontSendNotification);
    ampTab.setToggleState (index == 1, juce::dontSendNotification);
    smootherTab.setToggleState (index == 2, juce::dontSendNotification);
    pedalboard.setVisible (index == 0);
    ampCab.setVisible (index == 1);
    smoother.setVisible (index == 2);
    for (auto& b : sizeButtons) b.setVisible (index == 0);
    updateBoardSizeButtons();
    repaint();
}

void MainView::resized()
{
    auto r = getLocalBounds();
    auto header = r.removeFromTop (headerHeight);

    auto tabs = header.withTrimmedLeft (382);   // room for the taped-up wordmark
    pedalboardTab.setBounds (tabs.removeFromLeft (150));
    tabs.removeFromLeft (16);
    ampTab.setBounds (tabs.removeFromLeft (140));
    tabs.removeFromLeft (16);
    smootherTab.setBounds (tabs.removeFromLeft (140));

    header.removeFromRight (24);
    auto sizes = header.removeFromRight (286).withSizeKeepingCentre (286, 60).reduced (4);   // 10% larger
    for (auto& b : sizeButtons)
        b.setBounds (sizes.removeFromLeft (92));

    pedalboard.setBounds (r);
    ampCab.setBounds (r);
    smoother.setBounds (r);
    sizePrompt.setBounds (getLocalBounds());
}

//==============================================================================
BoardSizePrompt::BoardSizePrompt()
{
    setWantsKeyboardFocus (true);
    keep.onClick = [this] { dismiss(); };
    confirm.onClick = [this] { auto a = confirmAction; dismiss(); if (a) a(); };
    confirm.setColour (juce::TextButton::buttonColourId, colours::accent);
    confirm.setColour (juce::TextButton::textColourOffId, colours::text);
    addAndMakeVisible (keep);
    addAndMakeVisible (confirm);
}

void BoardSizePrompt::show (const juce::String& t, const juce::String& b, const juce::String& keepLabel,
                            const juce::String& confirmLabel, std::function<void()> onConfirm)
{
    title = t; body = b; confirmAction = std::move (onConfirm);
    keep.setButtonText (keepLabel);
    confirm.setButtonText (confirmLabel);
    setVisible (true);
    toFront (true);
    resized();
    grabKeyboardFocus();
    repaint();
}

void BoardSizePrompt::dismiss()
{
    confirmAction = nullptr;
    setVisible (false);
}

juce::Rectangle<float> BoardSizePrompt::cardBounds() const
{
    return juce::Rectangle<float> (560.0f, 300.0f).withCentre (getLocalBounds().toFloat().getCentre());
}

void BoardSizePrompt::resized()
{
    auto buttons = cardBounds().reduced (32.0f).removeFromBottom (48.0f).toNearestInt();
    confirm.setBounds (buttons.removeFromRight (190));
    buttons.removeFromRight (12);
    keep.setBounds (buttons.removeFromRight (190));
}

void BoardSizePrompt::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.55f));
    const auto card = cardBounds();
    juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 40, { 0, 16 }).drawForRectangle (g, card.toNearestInt());
    g.setColour (colours::card);
    g.fillRoundedRectangle (card, 14.0f);
    g.setColour (colours::cardBorder);
    g.drawRoundedRectangle (card.reduced (0.5f), 14.0f, 1.0f);

    auto inner = card.reduced (32.0f, 28.0f);
    g.setColour (colours::text);
    g.setFont (Fonts::lettering (30.0f));
    g.drawText (title, inner.removeFromTop (44.0f), juce::Justification::centredLeft);
    inner.removeFromTop (10.0f);
    inner.removeFromBottom (68.0f);
    g.setColour (colours::textSoft);
    g.setFont (Fonts::mono (15.0f));
    juce::AttributedString as;
    as.append (body, Fonts::mono (15.0f), colours::textSoft);
    as.setLineSpacing (5.0f);
    as.setWordWrap (juce::AttributedString::byWord);
    as.draw (g, inner);
}

void BoardSizePrompt::mouseDown (const juce::MouseEvent& e)
{
    if (! cardBounds().contains (e.position)) dismiss();   // click outside = keep the board as it is
}

bool BoardSizePrompt::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { dismiss(); return true; }
    if (k == juce::KeyPress::returnKey) { keep.triggerClick(); return true; }
    return false;
}

void MainView::paint (juce::Graphics& g)
{
    g.fillAll (colours::background);
    auto header = getLocalBounds().removeFromTop (headerHeight).toFloat();
    g.setColour (colours::headerLine);
    g.fillRect (header.removeFromBottom (1.0f));

    bedroom::tapeWordmark (g, juce::Rectangle<float> (21.0f, 0.0f, 360.0f, (float) headerHeight), 1.5f);

    // Segment tracks
    auto track = [&] (juce::Component& first, juce::Component& last)
    {
        const auto r = juce::Rectangle<float> ((float) first.getX() - 4.0f, (float) first.getY() - 4.0f,
                                               (float) (last.getRight() - first.getX()) + 8.0f, (float) first.getHeight() + 8.0f);
        g.setColour (colours::card);
        g.fillRoundedRectangle (r, 13.0f);
        g.setColour (colours::cardBorder);
        g.drawRoundedRectangle (r.reduced (0.5f), 13.0f, 1.5f);
    };
    if (sizeButtons[0].isVisible())
    {
        track (sizeButtons[0], sizeButtons[2]);
        g.setColour (colours::muted);
        drawTracked (g, "BOARD", Fonts::mono (18.2f), 0.08f,
                     juce::Rectangle<float> ((float) sizeButtons[0].getX() - 92.0f, 0.0f, 77.0f, (float) headerHeight),
                     juce::Justification::right);
    }
}

} // namespace stompbox::ui

//==============================================================================
StompBoxEditor::StompBoxEditor (StompBoxProcessor& p)
    : AudioProcessorEditor (p), processor (p), view (p)
{
    using MV = stompbox::ui::MainView;
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (view);

    setResizable (true, true);
    setResizeLimits (MV::designWidth * 6 / 10, MV::designHeight * 6 / 10, MV::designWidth * 3 / 2, MV::designHeight * 3 / 2);
    getConstrainer()->setFixedAspectRatio ((double) MV::designWidth / MV::designHeight);
    const float scale = p.getEditorScale();   // 88% by default, then whatever size the user last chose
    setSize (juce::roundToInt (MV::designWidth * scale), juce::roundToInt (MV::designHeight * scale));
    sizeRestored = true;
}

StompBoxEditor::~StompBoxEditor()
{
    setLookAndFeel (nullptr);
}

void StompBoxEditor::paint (juce::Graphics& g)
{
    g.fillAll (stompbox::ui::colours::background);
}

void StompBoxEditor::resized()
{
    using MV = stompbox::ui::MainView;
    const float scale = (float) getWidth() / (float) MV::designWidth;
    view.setBounds (0, 0, MV::designWidth, MV::designHeight);
    view.setTransform (juce::AffineTransform::scale (scale));
    if (sizeRestored)
        processor.setEditorScale (scale);
}
