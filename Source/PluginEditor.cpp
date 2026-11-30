#include "PluginEditor.h"

using namespace sp::ui;

//==============================================================================
void SuperPatternEditor::RackContent::paint (juce::Graphics& g)
{
    if (! empty)
        return;

    auto r = getLocalBounds().reduced (40).toFloat();
    g.setColour (col::panelHi);
    const float dash[] = { 8.0f, 6.0f };
    juce::Path p;
    p.addRoundedRectangle (r, 12.0f);
    juce::Path dashed;
    juce::PathStrokeType (2.0f).createDashedStroke (dashed, p, dash, 2);
    g.fillPath (dashed);

    g.setColour (col::text);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("The rack is empty", r.withTrimmedBottom (r.getHeight() * 0.5f - 6), juce::Justification::centredBottom);
    g.setColour (col::dim);
    g.setFont (juce::FontOptions (14.0f));
    g.drawText (utf8 ("Click \xe2\x80\x9c+ ADD DEVICE\xe2\x80\x9d to add a pattern"), r.withTrimmedTop (r.getHeight() * 0.5f + 6),
                juce::Justification::centredTop);
}

//==============================================================================
SuperPatternEditor::SuperPatternEditor (SuperPatternProcessor& p)
    : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lnf);

    // ---- Toolbar row 1 -----------------------------------------------------------
    addBtn.setButtonText (utf8 ("+  ADD DEVICE  \xe2\x96\xbe"));
    addBtn.setColour (juce::TextButton::buttonColourId, col::accent);
    addBtn.setColour (juce::TextButton::textColourOffId, col::bg);
    addBtn.onClick = [this] { showAddMenu(); };
    addAndMakeVisible (addBtn);

    playBtn.setButtonText (utf8 ("\xe2\x96\xb6  PLAY ALL"));
    playBtn.setColour (juce::TextButton::buttonOnColourId, col::play);
    playBtn.setTooltip ("Start every device together (internal transport)");
    playBtn.onClick = [this] { proc.playAll = true; };
    addAndMakeVisible (playBtn);

    stopBtn.setButtonText (utf8 ("\xe2\x96\xa0  STOP ALL"));
    stopBtn.setTooltip ("Stop every device, including ones running on their own");
    stopBtn.onClick = [this] { proc.stopAll(); };
    addAndMakeVisible (stopBtn);

    syncBtn.setClickingTogglesState (true);
    syncBtn.setColour (juce::TextButton::buttonOnColourId, col::warm);
    syncBtn.setTooltip ("On: follow MIDI clock / host. Off: use the BPM here and the PLAY / STOP buttons.");
    syncBtn.onClick = [this] { proc.syncEnabled = syncBtn.getToggleState(); };
    addAndMakeVisible (syncBtn);

    bpmSlider.setSliderStyle (juce::Slider::LinearBar);
    bpmSlider.setRange (40.0, 300.0, 0.1);
    bpmSlider.setTextValueSuffix (" BPM");
    bpmSlider.setColour (juce::Slider::trackColourId, col::accent.withAlpha (0.35f));
    bpmSlider.setTooltip ("Internal tempo (used when SYNC is off or nothing is sending clock)");
    bpmSlider.onValueChange = [this] { proc.internalBpm = (float) bpmSlider.getValue(); };
    addAndMakeVisible (bpmSlider);

    statusLbl.setJustificationType (juce::Justification::centredRight);
    statusLbl.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    statusLbl.setColour (juce::Label::textColourId, col::text);
    addAndMakeVisible (statusLbl);

    // ---- Toolbar row 2 -----------------------------------------------------------
    styleLabel (outLbl, "MIDI OUT");  addAndMakeVisible (outLbl);
    outBox.setTooltip ("Where notes are sent. For MPC Beats use the IAC Driver bus.");
    outBox.onChange = [this]
    {
        const int id = outBox.getSelectedId();
        if (id == 1)      { proc.virtualOutEnabled = false; proc.setOutputDevice ({}); }
        else if (id == 2) { proc.virtualOutEnabled = true;  proc.setOutputDevice ({}); }
        else if (id >= 10 && id - 10 < outNames.size()) { proc.virtualOutEnabled = false; proc.setOutputDevice (outNames[id - 10]); }
    };
    addAndMakeVisible (outBox);

    styleLabel (syncLbl, "SYNC IN");  addAndMakeVisible (syncLbl);
    syncBox.setTooltip ("Follow MIDI clock (Start / Stop) from this port. In MPC: Sync Output = MIDI Clock.");
    syncBox.onChange = [this]
    {
        const int id = syncBox.getSelectedId();
        proc.setClockInput (id >= 10 && id - 10 < syncNames.size() ? syncNames[id - 10] : juce::String());
    };
    addAndMakeVisible (syncBox);

    refreshBtn.setButtonText (utf8 ("\xe2\x86\xbb"));
    refreshBtn.setTooltip ("Refresh MIDI port lists");
    refreshBtn.onClick = [this] { populateOutBox(); populateSyncBox(); };
    addAndMakeVisible (refreshBtn);

    hostBtn.setTooltip ("Also send notes to the host's plugin MIDI out. In MPC this goes to the selected track - keep it off.");
    hostBtn.onClick = [this] { proc.hostOutEnabled = hostBtn.getToggleState(); };
    addAndMakeVisible (hostBtn);

    collapseAllBtn.onClick = [this] { for (auto& c : deviceComps) c->setCollapsed (true); };
    expandAllBtn.onClick   = [this] { for (auto& c : deviceComps) c->setCollapsed (false); };
    settingsBtn.setButtonText (utf8 ("\xe2\x9a\x99  Settings"));
    settingsBtn.onClick = [this] { showSettingsMenu(); };
    addAndMakeVisible (settingsBtn);
    addAndMakeVisible (collapseAllBtn);
    addAndMakeVisible (expandAllBtn);

    // ---- Rack ---------------------------------------------------------------------
    viewport.setViewedComponent (&content, false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (10);
    addAndMakeVisible (viewport);

    bpmSlider.setValue (proc.internalBpm.load(), juce::dontSendNotification);
    syncBtn.setToggleState (proc.syncEnabled.load(), juce::dontSendNotification);
    hostBtn.setToggleState (proc.hostOutEnabled.load(), juce::dontSendNotification);
    populateOutBox();
    populateSyncBox();

    setResizable (true, true);
    setResizeLimits (1100, 420, 2400, 2000);
    setSize (1100, 820);

    syncRack();
    startTimerHz (30);
}

SuperPatternEditor::~SuperPatternEditor()
{
    deviceComps.clear();
    setLookAndFeel (nullptr);
}

//==============================================================================
void SuperPatternEditor::showAddMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Add device");
    for (auto& t : sp::getDeviceTypes())
    {
        const auto id = t.id;
        m.addItem (t.displayName, [this, id] { addDevice (id); });
    }
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (addBtn));
}

void SuperPatternEditor::showSettingsMenu()
{
    juce::PopupMenu m;
    m.addSectionHeader ("Note preview");
    m.addItem ("Play note when a Select button is clicked", true, proc.previewOnSelect.load(),
               [this] { proc.previewOnSelect = ! proc.previewOnSelect.load(); });
    m.addItem ("Play note when the Note value changes", true, proc.previewOnNoteChange.load(),
               [this] { proc.previewOnNoteChange = ! proc.previewOnNoteChange.load(); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (settingsBtn));
}

void SuperPatternEditor::addDevice (const juce::String& typeId)
{
    if (proc.addDevice (typeId) == nullptr)
    {
        juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::InfoIcon, "Rack full",
            "The rack can hold " + juce::String (SuperPatternProcessor::kMaxDevices) + " devices.");
        return;
    }
    syncRack();
    // Scroll to the new device at the bottom.
    viewport.setViewPosition (0, juce::jmax (0, content.getHeight() - viewport.getHeight()));
}

void SuperPatternEditor::syncRack()
{
    seenRackVersion = proc.rackVersion.load();
    const auto devices = proc.getDevices();

    // Keep existing components (they hold UI state such as the selected lane).
    std::vector<std::unique_ptr<DeviceComponent>> next;
    for (auto* d : devices)
    {
        auto it = std::find_if (deviceComps.begin(), deviceComps.end(),
                                [d] (auto& c) { return c != nullptr && &c->getDevice() == d; });
        if (it != deviceComps.end())
        {
            next.push_back (std::move (*it));
            continue;
        }

        auto comp = std::make_unique<DeviceComponent> (proc, *d);
        comp->onLayoutChanged = [this] { layoutRack(); };
        comp->onMove = [this, d] (int dir) { proc.moveDevice (d, dir); syncRack(); };
        comp->onRemove = [this, d]
        {
            // Deferred: the component that asked is destroyed by syncRack().
            juce::Component::SafePointer<SuperPatternEditor> self (this);
            juce::MessageManager::callAsync ([self, d]
            {
                if (self != nullptr) { self->proc.removeDevice (d); self->syncRack(); }
            });
        };
        content.addAndMakeVisible (*comp);
        next.push_back (std::move (comp));
    }
    deviceComps = std::move (next);   // components of removed devices are destroyed here

    content.empty = deviceComps.empty();
    layoutRack();
}

void SuperPatternEditor::layoutRack()
{
    const int w = viewport.getWidth() - viewport.getScrollBarThickness() - 2;
    int y = 10;
    for (auto& c : deviceComps)
    {
        c->setBounds (10, y, w - 20, c->getDesiredHeight());
        y += c->getDesiredHeight() + 10;
    }
    content.setSize (w, juce::jmax (y, viewport.getHeight()));
    content.repaint();
}

//==============================================================================
void SuperPatternEditor::populateOutBox()
{
    outBox.clear (juce::dontSendNotification);
    outNames.clear();
    outBox.addItem ("None", 1);
    if (proc.hasVirtualPort())
        outBox.addItem (proc.getVirtualPortName() + " (virtual)", 2);
    for (auto& d : juce::MidiOutput::getAvailableDevices())
        if (! d.name.startsWith ("SuperPattern"))
            outNames.add (d.name);
    const auto current = proc.getOutputDeviceName();
    if (current.isNotEmpty() && ! outNames.contains (current))
        outNames.add (current);
    for (int i = 0; i < outNames.size(); ++i)
        outBox.addItem (outNames[i], 10 + i);

    int sel = 1;
    if (current.isNotEmpty())               sel = 10 + outNames.indexOf (current);
    else if (proc.virtualOutEnabled.load()) sel = 2;
    outBox.setSelectedId (sel, juce::dontSendNotification);
}

void SuperPatternEditor::populateSyncBox()
{
    syncBox.clear (juce::dontSendNotification);
    syncNames.clear();
    syncBox.addItem ("None", 1);
    for (auto& d : juce::MidiInput::getAvailableDevices())
        if (! d.name.startsWith ("SuperPattern"))
            syncNames.add (d.name);
    const auto current = proc.getClockInputName();
    if (current.isNotEmpty() && ! syncNames.contains (current))
        syncNames.add (current);
    for (int i = 0; i < syncNames.size(); ++i)
        syncBox.addItem (syncNames[i], 10 + i);
    syncBox.setSelectedId (current.isNotEmpty() ? 10 + syncNames.indexOf (current) : 1, juce::dontSendNotification);
}

void SuperPatternEditor::refreshToolbar()
{
    const bool playing = proc.transportPlaying.load();
    playBtn.setToggleState (playing, juce::dontSendNotification);
    syncBtn.setToggleState (proc.syncEnabled.load(), juce::dontSendNotification);

    const bool external = proc.clockDriven.load() || proc.hostDriven.load();
    if (! bpmSlider.isMouseButtonDown())
        bpmSlider.setValue (external ? proc.currentBpm.load() : (double) proc.internalBpm.load(), juce::dontSendNotification);
    bpmSlider.setEnabled (! external);

    int running = 0;
    for (auto* d : proc.getDevices())
        running += d->isPlaying.load() ? 1 : 0;

    juce::String s;
    if (proc.clockDriven.load())     s = utf8 ("\xe2\x96\xb6 MIDI clock");
    else if (proc.hostDriven.load()) s = utf8 ("\xe2\x96\xb6 host");
    else if (playing)                s = utf8 ("\xe2\x96\xb6 internal");
    else                             s = utf8 ("\xe2\x96\xa0 stopped");
    s << "   " << juce::String (proc.currentBpm.load(), 1) << " BPM   "
      << running << " / " << (int) deviceComps.size() << " playing";
    statusLbl.setText (s, juce::dontSendNotification);
}

void SuperPatternEditor::timerCallback()
{
    ++blink;
    if (proc.rackVersion.load() != seenRackVersion)
        syncRack();
    refreshToolbar();
    for (auto& c : deviceComps)
        c->refresh (blink);
}

//==============================================================================
void SuperPatternEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
    g.setColour (col::toolbar);
    g.fillRect (getLocalBounds().removeFromTop (toolbarHeight));
    g.setColour (col::panelHi);
    g.fillRect (0, toolbarHeight - 1, getWidth(), 1);

    g.setColour (col::text);
    g.setFont (juce::FontOptions (20.0f, juce::Font::bold));
    g.drawText ("SUPERPATTERN", 16, 12, 200, 30, juce::Justification::centredLeft);
    g.setColour (col::accent);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (utf8 ("MIDI pattern rack"), 16, 38, 200, 14, juce::Justification::centredLeft);
}

void SuperPatternEditor::resized()
{
    // Row 1
    auto row1 = juce::Rectangle<int> (0, 10, getWidth(), 40).reduced (12, 0);
    row1.removeFromLeft (190);
    addBtn.setBounds (row1.removeFromLeft (160));
    row1.removeFromLeft (16);
    playBtn.setBounds (row1.removeFromLeft (120));
    row1.removeFromLeft (6);
    stopBtn.setBounds (row1.removeFromLeft (120));
    row1.removeFromLeft (16);
    syncBtn.setBounds (row1.removeFromLeft (80));
    row1.removeFromLeft (6);
    bpmSlider.setBounds (row1.removeFromLeft (150).reduced (0, 4));
    row1.removeFromLeft (10);
    statusLbl.setBounds (row1);

    // Row 2
    auto row2 = juce::Rectangle<int> (0, 58, getWidth(), 28).reduced (12, 0);
    row2.removeFromLeft (190);
    outLbl.setBounds (row2.removeFromLeft (62));
    outBox.setBounds (row2.removeFromLeft (190));
    row2.removeFromLeft (12);
    syncLbl.setBounds (row2.removeFromLeft (56));
    syncBox.setBounds (row2.removeFromLeft (190));
    row2.removeFromLeft (6);
    refreshBtn.setBounds (row2.removeFromLeft (30));
    row2.removeFromLeft (12);
    hostBtn.setBounds (row2.removeFromLeft (90));
    settingsBtn.setBounds (row2.removeFromRight (100));
    row2.removeFromRight (12);
    expandAllBtn.setBounds (row2.removeFromRight (96));
    row2.removeFromRight (6);
    collapseAllBtn.setBounds (row2.removeFromRight (100));

    viewport.setBounds (getLocalBounds().withTrimmedTop (toolbarHeight));
    layoutRack();
}
