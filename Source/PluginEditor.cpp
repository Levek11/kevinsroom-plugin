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
    const int sentBack = processor.editBoard ([size] (stompbox::board::BoardModel& b)
    {
        return b.setSize ((stompbox::board::BoardModel::Size) size);
    });
    updateBoardSizeButtons();
    if (sentBack > 0)
        pedalboard.showNote (juce::String (sentBack) + (sentBack == 1 ? " pedal didn't fit and went back to the shelf"
                                                                     : " pedals didn't fit and went back to the shelf"));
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
