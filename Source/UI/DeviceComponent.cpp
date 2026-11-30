#include "DeviceComponent.h"

namespace sp::ui
{
DeviceComponent::DeviceComponent (SuperPatternProcessor& p, Device& d)
    : proc (p), device (d), body (createBodyFor (p, d))
{
    collapseBtn.setTooltip ("Collapse / expand");
    collapseBtn.onClick = [this] { setCollapsed (! device.collapsed); };
    addAndMakeVisible (collapseBtn);

    nameLabel.setText (device.name, juce::dontSendNotification);
    nameLabel.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    nameLabel.setColour (juce::Label::textColourId, col::text);
    nameLabel.setEditable (false, true, false);   // double-click to rename
    nameLabel.setTooltip ("Double-click to rename");
    nameLabel.onTextChange = [this]
    {
        auto t = nameLabel.getText().trim();
        if (t.isEmpty()) t = device.name;
        device.name = t;
        nameLabel.setText (t, juce::dontSendNotification);
    };
    addAndMakeVisible (nameLabel);

    for (int ch = 1; ch <= 16; ++ch)
        chBox.addItem ("CH " + juce::String (ch), ch);
    chBox.setTooltip ("MIDI channel this device plays on");
    chBox.setSelectedId (device.channel.load(), juce::dontSendNotification);
    chBox.onChange = [this]
    {
        device.channel = chBox.getSelectedId();
    };
    addAndMakeVisible (chBox);

    runBtn.setClickingTogglesState (true);
    runBtn.setColour (juce::TextButton::buttonOnColourId, col::play);
    runBtn.setTooltip ("Run only this device (when the transport is stopped)");
    runBtn.onClick = [this] { device.running = runBtn.getToggleState(); };
    addAndMakeVisible (runBtn);

    bypassBtn.setClickingTogglesState (true);
    bypassBtn.setColour (juce::TextButton::buttonOnColourId, col::bypass);
    bypassBtn.setTooltip ("Bypass: this device sends nothing");
    bypassBtn.onClick = [this] { device.bypass = bypassBtn.getToggleState(); };
    addAndMakeVisible (bypassBtn);

    upBtn.setButtonText (utf8 ("\xe2\x96\xb2"));
    downBtn.setButtonText (utf8 ("\xe2\x96\xbc"));
    removeBtn.setButtonText (utf8 ("\xe2\x9c\x95"));
    upBtn.setTooltip ("Move up");
    downBtn.setTooltip ("Move down");
    removeBtn.setTooltip ("Remove");
    upBtn.onClick   = [this] { if (onMove) onMove (-1); };
    downBtn.onClick = [this] { if (onMove) onMove (+1); };
    removeBtn.onClick = [this]
    {
        juce::AlertWindow::showOkCancelBox (juce::MessageBoxIconType::QuestionIcon, "Remove device",
            "Remove \"" + device.name + "\"?", "Remove", "Cancel", this,
            juce::ModalCallbackFunction::create ([this] (int r) { if (r == 1 && onRemove) onRemove(); }));
    };
    for (auto* b : { &upBtn, &downBtn, &removeBtn })
        addAndMakeVisible (*b);

    if (body != nullptr)
        addChildComponent (*body);

    setCollapsed (device.collapsed);
}

int DeviceComponent::getDesiredHeight() const
{
    return device.collapsed || body == nullptr ? headerHeight : headerHeight + body->getBodyHeight();
}

void DeviceComponent::setCollapsed (bool c)
{
    device.collapsed = c;
    collapseBtn.setButtonText (utf8 (c ? "\xe2\x96\xb6" : "\xe2\x96\xbc"));
    if (body != nullptr)
        body->setVisible (! c);
    if (onLayoutChanged) onLayoutChanged();
    repaint();
}

void DeviceComponent::refresh (int blink)
{
    // RUN lights while the device plays, whether by itself or with the transport.
    runBtn.setToggleState (device.running.load() || device.isPlaying.load(), juce::dontSendNotification);
    bypassBtn.setToggleState (device.bypass.load(), juce::dontSendNotification);
    if (chBox.getSelectedId() != device.channel.load())
        chBox.setSelectedId (device.channel.load(), juce::dontSendNotification);
    if (! nameLabel.isBeingEdited() && nameLabel.getText() != device.name)
        nameLabel.setText (device.name, juce::dontSendNotification);

    if (body != nullptr && body->isVisible())
        body->refresh (blink);
    if (device.collapsed)
        repaint (summaryArea);
}

void DeviceComponent::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.y < headerHeight)
        setCollapsed (! device.collapsed);
}

void DeviceComponent::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (col::panel);
    g.fillRoundedRectangle (r, 8.0f);

    auto header = r.removeFromTop ((float) headerHeight);
    g.setColour (col::header);
    g.fillRoundedRectangle (header, 8.0f);
    if (! device.collapsed)
        g.fillRect (header.withTrimmedTop (header.getHeight() * 0.5f));

    // Coloured strip on the left: green playing, red bypassed
    juce::Colour stripe = col::dim.withAlpha (0.4f);
    if (device.bypass.load())         stripe = col::bypass;
    else if (device.isPlaying.load()) stripe = col::play;
    g.setColour (stripe);
    g.fillRoundedRectangle (juce::Rectangle<float> (0, 0, 4, (float) getHeight()), 2.0f);

    if (device.collapsed && body != nullptr)
        body->paintSummary (g, summaryArea);
    else if (auto* t = findDeviceType (device.typeId))
    {
        g.setColour (col::dim);
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (t->displayName, summaryArea, juce::Justification::centredLeft);
    }
}

void DeviceComponent::resized()
{
    auto h = getLocalBounds().removeFromTop (headerHeight).reduced (6, 4);
    collapseBtn.setBounds (h.removeFromLeft (26));
    h.removeFromLeft (6);
    nameLabel.setBounds (h.removeFromLeft (170));
    h.removeFromLeft (6);
    chBox.setBounds (h.removeFromLeft (78));
    h.removeFromLeft (6);
    runBtn.setBounds (h.removeFromLeft (56));
    h.removeFromLeft (4);
    bypassBtn.setBounds (h.removeFromLeft (70));

    removeBtn.setBounds (h.removeFromRight (26));
    h.removeFromRight (8);
    downBtn.setBounds (h.removeFromRight (26));
    h.removeFromRight (2);
    upBtn.setBounds (h.removeFromRight (26));
    h.removeFromRight (10);
    summaryArea = h.withTrimmedLeft (14);

    if (body != nullptr)
        body->setBounds (getLocalBounds().withTrimmedTop (headerHeight));
}
} // namespace sp::ui
