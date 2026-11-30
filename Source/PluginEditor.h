#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

namespace pg
{
// Colour palette (original design)
namespace col
{
    const juce::Colour bg       { 0xff15171c };
    const juce::Colour panel    { 0xff1f232b };
    const juce::Colour panelHi  { 0xff2a2f3a };
    const juce::Colour stepOff  { 0xff323846 };
    const juce::Colour text     { 0xffd9dee8 };
    const juce::Colour dim      { 0xff7b8496 };
    const juce::Colour accent   { 0xff4fd1c5 };   // teal
    const juce::Colour warm     { 0xffffb454 };   // amber
    const juce::Colour soft     { 0xff3e7c8c };
    const juce::Colour medium   { 0xff4fd1c5 };
    const juce::Colour hard     { 0xffffb454 };
    const juce::Colour flamLed  { 0xffff5d73 };
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;
};

//==============================================================================
class StepGrid : public juce::Component
{
public:
    explicit StepGrid (SuperPatternProcessor& p) : proc (p) {}

    int lane = 0, page = 0;
    uint8_t dynamic = Medium;
    bool flamMode = false;
    std::function<void()> onEdit;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    juce::Rectangle<float> cellBounds (int i) const;
    juce::Rectangle<float> ledBounds (int i) const;
    int  hit (juce::Point<float> p, bool& onLed) const;
    void apply (int cell);

    SuperPatternProcessor& proc;
    enum class Paint { None, Set, Erase, FlamOn, FlamOff } paintMode = Paint::None;
    uint8_t paintLevel = Medium;
    int lastCell = -1;
};

//==============================================================================
class MidiDragArea : public juce::Component
{
public:
    explicit MidiDragArea (SuperPatternProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }
private:
    SuperPatternProcessor& proc;
    bool dragging = false;
};
} // namespace pg

//==============================================================================
class SuperPatternEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit SuperPatternEditor (SuperPatternProcessor&);
    ~SuperPatternEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshFromProcessor();
    void selectLane (int l);
    void selectPage (int pg);
    int  currentPattern() const { return proc.selectedPattern.load(); }
    void showEditMenu();
    juce::String noteName (int n) const;

    SuperPatternProcessor& proc;
    pg::LookAndFeel lnf;

    // Left block
    juce::ToggleButton enableBtn { "Enable Pattern Section" };
    juce::TextButton muteBtn { "Pattern" }, runBtn { "RUN" };
    juce::TextButton patternBtns[pg::kPerBank];
    juce::TextButton bankBtns[pg::kBanks];
    int bank = 0;

    // Middle block
    juce::Slider stepsSlider;
    juce::ComboBox resolutionBox;
    juce::TextButton shuffleBtn { "Shuffle" };
    juce::TextButton pageBtns[4];
    juce::TextButton dynBtns[3];
    juce::TextButton flamBtn { "Flam" };
    juce::Slider flamKnob, shuffleKnob, gateKnob;
    juce::Label flamLbl, shuffleLbl, gateLbl, stepsLbl, resLbl, editLbl, dynLbl;

    // Select row (lanes)
    juce::TextButton laneBtns[pg::kLanes];
    juce::Slider noteSlider, chanSlider;
    juce::Label noteLbl, chanLbl;

    pg::StepGrid grid;

    // Tools
    juce::TextButton editBtn { "Edit..." }, exportBtn { "Save .mid" };
    juce::ComboBox outBox;
    juce::TextButton refreshBtn;
    juce::ToggleButton hostBtn { "To host" };
    juce::Label outLbl;
    juce::StringArray outNames;
    void populateOutBox();
    juce::ComboBox syncBox;
    juce::Label syncLbl;
    juce::StringArray syncNames;
    void populateSyncBox();
    pg::MidiDragArea dragArea;
    juce::Slider velSoft, velMed, velHard;
    juce::Label velLbl, statusLbl;

    std::unique_ptr<juce::FileChooser> chooser;
    int blink = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SuperPatternEditor)
};
