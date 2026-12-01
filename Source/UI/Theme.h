#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace sp::ui
{
namespace col
{
    const juce::Colour bg       { 0xff15171c };
    const juce::Colour toolbar  { 0xff1b1e25 };
    const juce::Colour panel    { 0xff1f232b };
    const juce::Colour panelHi  { 0xff2a2f3a };
    const juce::Colour header   { 0xff262b35 };
    const juce::Colour stepOff  { 0xff323846 };
    const juce::Colour text     { 0xffd9dee8 };
    const juce::Colour dim      { 0xff7b8496 };
    const juce::Colour accent   { 0xff4fd1c5 };
    const juce::Colour warm     { 0xffffb454 };
    const juce::Colour soft     { 0xff3e7c8c };
    const juce::Colour medium   { 0xff4fd1c5 };
    const juce::Colour hard     { 0xffffb454 };
    const juce::Colour flamLed  { 0xffff5d73 };
    const juce::Colour bypass   { 0xffe0566b };
    const juce::Colour play     { 0xff5ad17a };
    // Melody Pattern Sequencer accent
    const juce::Colour melody   { 0xffa78bfa };
    const juce::Colour melodyLo { 0xff3b3458 };
    const juce::Colour tie      { 0xfff472b6 };
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;
};

void styleLabel (juce::Label&, const juce::String& text);
void styleKnob (juce::Slider&, double lo, double hi, double step, const juce::String& suffix);
juce::String utf8 (const char*);
} // namespace sp::ui
