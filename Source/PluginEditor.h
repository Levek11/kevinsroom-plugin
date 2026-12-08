#pragma once

#include "PluginProcessor.h"
#include "ui/StompLookAndFeel.h"
#include "ui/AmpCabTab.h"
#include "ui/PedalboardTab.h"
#include "ui/SmootherTab.h"

namespace stompbox::ui
{

/** Text tab with an accent underline when selected. */
struct TabButton : juce::Button
{
    explicit TabButton (const juce::String& t) : juce::Button (t) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

/** One half of the Live / Studio switch. */
struct SegmentButton : juce::Button
{
    explicit SegmentButton (const juce::String& t) : juce::Button (t) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

/** Asks before switching to a board too small for the pedals on it. */
class BoardSizePrompt : public juce::Component
{
public:
    BoardSizePrompt();
    /** title/body: the question; confirm: the button label for going ahead. */
    void show (const juce::String& title, const juce::String& body, const juce::String& keepLabel,
               const juce::String& confirmLabel, std::function<void()> onConfirm);
    void dismiss();

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    juce::Rectangle<float> cardBounds() const;
    juce::String title, body;
    std::function<void()> confirmAction;
    juce::TextButton keep, confirm;
};

/** Everything inside the window, laid out at a fixed design size and scaled. */
class MainView : public juce::Component
{
public:
    static constexpr int designWidth = 1440, designHeight = 932, headerHeight = 96;   // header 50% taller; the window grows with it so the rooms keep their size

    explicit MainView (StompBoxProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

public:
    void showTab (int index);   // public so tests and screenshots can switch tabs
private:
    int currentTab = 0;
    void updateBoardSizeButtons();
    void setBoardSize (int size);

    StompBoxProcessor& processor;
    TabButton pedalboardTab { "Pedalboard" }, ampTab { "Amp / Cab" }, smootherTab { "Smoother" };
    SegmentButton sizeButtons[3] { SegmentButton { "Small" }, SegmentButton { "Medium" }, SegmentButton { "Large" } };
    PedalboardTab pedalboard;
    AmpCabTab ampCab;
    SmootherTab smoother;
    BoardSizePrompt sizePrompt;
};

} // namespace stompbox::ui

//==============================================================================
class StompBoxEditor : public juce::AudioProcessorEditor
{
public:
    explicit StompBoxEditor (StompBoxProcessor&);
    ~StompBoxEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    StompBoxProcessor& processor;
    bool sizeRestored = false;
    stompbox::ui::StompLookAndFeel lookAndFeel;
    stompbox::ui::MainView view;
    juce::TooltipWindow tooltips { this, 600 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StompBoxEditor)
};
