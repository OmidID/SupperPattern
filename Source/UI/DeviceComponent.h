#pragma once
#include "Theme.h"
#include "../PluginProcessor.h"

namespace sp::ui
{
//==============================================================================
/** The panel of a device type (what you see when it is expanded). */
class DeviceBody : public juce::Component
{
public:
    virtual int  getBodyHeight() const = 0;
    virtual void refresh (int /*blink*/) {}
    /** One-line information drawn in the header while the device is collapsed. */
    virtual void paintSummary (juce::Graphics&, juce::Rectangle<int>) {}
};

/** Creates the panel for a device (see DeviceUIRegistry.cpp). */
std::unique_ptr<DeviceBody> createBodyFor (SuperPatternProcessor&, Device&);

//==============================================================================
/** Generic rack unit: header (collapse, name, channel, run, bypass, move, remove) + body. */
class DeviceComponent : public juce::Component
{
public:
    DeviceComponent (SuperPatternProcessor&, Device&);

    static constexpr int headerHeight = 34;

    Device& getDevice() const { return device; }
    int  getDesiredHeight() const;
    void setCollapsed (bool);
    void refresh (int blink);

    std::function<void()> onLayoutChanged, onRemove;
    std::function<void (int)> onMove;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDoubleClick (const juce::MouseEvent&) override;

private:
    SuperPatternProcessor& proc;
    Device& device;
    std::unique_ptr<DeviceBody> body;

    juce::TextButton collapseBtn, runBtn { "RUN" }, bypassBtn { "BYPASS" };
    juce::TextButton upBtn, downBtn, removeBtn;
    juce::Label nameLabel;
    juce::ComboBox chBox;
    juce::Rectangle<int> summaryArea;
};
} // namespace sp::ui
