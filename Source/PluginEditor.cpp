#include "PluginEditor.h"

using namespace pg;

//==============================================================================
// LookAndFeel
LookAndFeel::LookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, col::bg);
    setColour (juce::TextButton::buttonColourId, col::panelHi);
    setColour (juce::TextButton::buttonOnColourId, col::accent);
    setColour (juce::TextButton::textColourOffId, col::text);
    setColour (juce::TextButton::textColourOnId, col::bg);
    setColour (juce::ToggleButton::textColourId, col::text);
    setColour (juce::ToggleButton::tickColourId, col::accent);
    setColour (juce::ToggleButton::tickDisabledColourId, col::dim);
    setColour (juce::Label::textColourId, col::dim);
    setColour (juce::ComboBox::backgroundColourId, col::panelHi);
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::arrowColourId, col::accent);
    setColour (juce::PopupMenu::backgroundColourId, col::panel);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::accent);
    setColour (juce::PopupMenu::highlightedTextColourId, col::bg);
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxBackgroundColourId, col::panelHi);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::rotarySliderFillColourId, col::accent);
    setColour (juce::Slider::rotarySliderOutlineColourId, col::stepOff);
    setColour (juce::Slider::thumbColourId, col::accent);
    setColour (juce::Slider::trackColourId, col::accent);
    setColour (juce::Slider::backgroundColourId, col::stepOff);
}

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& base, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    auto c = base;
    if (! b.isEnabled()) c = c.withMultipliedAlpha (0.35f);
    else if (down)       c = c.brighter (0.2f);
    else if (over)       c = c.brighter (0.08f);
    g.setColour (c);
    g.fillRoundedRectangle (r, 4.0f);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
    const float radius = juce::jmin (r.getWidth(), r.getHeight()) * 0.5f;
    const auto c = r.getCentre();
    const float angle = start + pos * (end - start);

    juce::Path track, value;
    track.addCentredArc (c.x, c.y, radius - 2, radius - 2, 0, start, end, true);
    value.addCentredArc (c.x, c.y, radius - 2, radius - 2, 0, start, angle, true);
    g.setColour (col::stepOff);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (col::accent);
    g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (col::panelHi);
    g.fillEllipse (juce::Rectangle<float> (radius * 1.2f, radius * 1.2f).withCentre (c));
    juce::Point<float> tip (c.x + (radius * 0.55f) * std::sin (angle), c.y - (radius * 0.55f) * std::cos (angle));
    g.setColour (col::text);
    g.drawLine ({ c, tip }, 2.0f);
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int h)
{
    return juce::Font (juce::FontOptions (juce::jmin (13.0f, h * 0.55f), juce::Font::bold));
}

//==============================================================================
// StepGrid
juce::Rectangle<float> StepGrid::cellBounds (int i) const
{
    const float w = getWidth() / (float) kPageSize;
    const float ledH = 14.0f, numH = 14.0f;
    return { i * w + 3.0f, ledH + 2.0f, w - 6.0f, getHeight() - ledH - numH - 4.0f };
}

juce::Rectangle<float> StepGrid::ledBounds (int i) const
{
    const float w = getWidth() / (float) kPageSize;
    return juce::Rectangle<float> (10.0f, 6.0f).withCentre ({ i * w + w * 0.5f, 7.0f });
}

int StepGrid::hit (juce::Point<float> p, bool& onLed) const
{
    const int i = juce::jlimit (0, kPageSize - 1, (int) (p.x / (getWidth() / (float) kPageSize)));
    onLed = p.y < 15.0f;
    return i;
}

void StepGrid::paint (juce::Graphics& g)
{
    auto& pat = proc.patterns[(size_t) proc.selectedPattern.load()];
    const int length = pat.length.load();
    const int playing = proc.currentStep.load();

    for (int i = 0; i < kPageSize; ++i)
    {
        const int s = page * kPageSize + i;
        auto& st = pat.steps[(size_t) lane][(size_t) s];
        const auto lvl = st.level.load();
        const bool inRange = s < length;

        auto r = cellBounds (i);
        juce::Colour c = col::stepOff;
        if (lvl == Soft)   c = col::soft;
        if (lvl == Medium) c = col::medium;
        if (lvl == Hard)   c = col::hard;
        if (! inRange)     c = c.withMultipliedAlpha (0.3f);

        // Beat grouping: every 4th step slightly brighter background
        if (lvl == Off && (i / 4) % 2 == 0) c = c.brighter (0.06f);

        g.setColour (c);
        g.fillRoundedRectangle (r, 5.0f);

        if (s == playing)
        {
            g.setColour (juce::Colours::white.withAlpha (0.9f));
            g.drawRoundedRectangle (r.reduced (1.0f), 5.0f, 2.5f);
        }

        // flam led
        g.setColour (st.flam.load() ? col::flamLed : col::stepOff);
        g.fillEllipse (ledBounds (i));

        // step number
        g.setColour (inRange ? col::dim : col::dim.withAlpha (0.35f));
        g.setFont (juce::FontOptions (11.0f));
        g.drawText (juce::String (s + 1), juce::Rectangle<float> (r.getX(), (float) getHeight() - 14.0f, r.getWidth(), 14.0f),
                    juce::Justification::centred);
    }
}

void StepGrid::apply (int cell)
{
    auto& st = proc.patterns[(size_t) proc.selectedPattern.load()].steps[(size_t) lane][(size_t) (page * kPageSize + cell)];
    switch (paintMode)
    {
        case Paint::Set:     st.level = paintLevel; if (flamMode) st.flam = true; break;
        case Paint::Erase:   st.level = (uint8_t) Off; st.flam = false; break;
        case Paint::FlamOn:  st.flam = true;  break;
        case Paint::FlamOff: st.flam = false; break;
        case Paint::None:    break;
    }
    repaint();
    if (onEdit) onEdit();
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    bool onLed = false;
    const int cell = hit (e.position, onLed);
    auto& st = proc.patterns[(size_t) proc.selectedPattern.load()].steps[(size_t) lane][(size_t) (page * kPageSize + cell)];

    if (onLed)
    {
        paintMode = st.flam.load() ? Paint::FlamOff : Paint::FlamOn;
    }
    else
    {
        // Shift = hard, Alt/Option = soft, otherwise the selected dynamic.
        paintLevel = e.mods.isShiftDown() ? (uint8_t) Hard : e.mods.isAltDown() ? (uint8_t) Soft : dynamic;
        paintMode = (st.level.load() == paintLevel) ? Paint::Erase : Paint::Set;
    }
    lastCell = cell;
    apply (cell);
}

void StepGrid::mouseDrag (const juce::MouseEvent& e)
{
    bool onLed = false;
    const int cell = hit (e.position, onLed);
    if (cell != lastCell)
    {
        lastCell = cell;
        apply (cell);
    }
}

//==============================================================================
// MidiDragArea
void MidiDragArea::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (col::panelHi);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (col::accent.withAlpha (0.6f));
    g.drawRoundedRectangle (r.reduced (1.0f), 4.0f, 1.0f);
    g.setColour (col::text);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText ("Drag MIDI", getLocalBounds(), juce::Justification::centred);
}

void MidiDragArea::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || e.getDistanceFromDragStart() < 6)
        return;
    dragging = true;

    const int p = proc.selectedPattern.load();
    const juce::String name = juce::String::formatted ("SuperPattern_%c%d.mid", 'A' + p / kPerBank, p % kPerBank + 1);
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile (name);
    proc.writePatternMidiFile (p, f);
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

//==============================================================================
// Editor
static void styleLabel (juce::Label& l, const juce::String& t)
{
    l.setText (t, juce::dontSendNotification);
    l.setJustificationType (juce::Justification::centred);
    l.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    l.setColour (juce::Label::textColourId, col::dim);
}

static void styleKnob (juce::Slider& s, double lo, double hi, double step, const juce::String& suffix)
{
    s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 56, 16);
    s.setRange (lo, hi, step);
    s.setTextValueSuffix (suffix);
}

juce::String SuperPatternEditor::noteName (int n) const
{
    return juce::MidiMessage::getMidiNoteName (n, true, true, 3);
}

SuperPatternEditor::SuperPatternEditor (SuperPatternProcessor& p)
    : AudioProcessorEditor (&p), proc (p), grid (p), dragArea (p)
{
    setLookAndFeel (&lnf);

    // ---- Left block
    enableBtn.onClick = [this] { proc.enabled = enableBtn.getToggleState(); };
    addAndMakeVisible (enableBtn);

    muteBtn.setClickingTogglesState (true);
    muteBtn.setTooltip ("Pattern playback on/off (mutes the pattern, sequencer keeps running)");
    muteBtn.onClick = [this] { proc.muted = ! muteBtn.getToggleState(); };
    addAndMakeVisible (muteBtn);

    runBtn.setClickingTogglesState (true);
    runBtn.setColour (juce::TextButton::buttonOnColourId, col::warm);
    runBtn.onClick = [this] { proc.running = runBtn.getToggleState(); };
    addAndMakeVisible (runBtn);

    for (int i = 0; i < kPerBank; ++i)
    {
        patternBtns[i].setButtonText (juce::String (i + 1));
        patternBtns[i].onClick = [this, i] { proc.requestPattern (bank * kPerBank + i); refreshFromProcessor(); };
        addAndMakeVisible (patternBtns[i]);
    }
    for (int i = 0; i < kBanks; ++i)
    {
        bankBtns[i].setButtonText (juce::String::charToString ((juce::juce_wchar) ('A' + i)));
        bankBtns[i].setColour (juce::TextButton::buttonOnColourId, col::warm);
        bankBtns[i].onClick = [this, i] { bank = i; refreshFromProcessor(); };
        addAndMakeVisible (bankBtns[i]);
    }

    // ---- Steps / resolution
    stepsSlider.setSliderStyle (juce::Slider::IncDecButtons);
    stepsSlider.setTextBoxStyle (juce::Slider::TextBoxAbove, false, 60, 22);
    stepsSlider.setRange (1, kMaxSteps, 1);
    stepsSlider.onValueChange = [this]
    {
        proc.patterns[(size_t) currentPattern()].length = (int) stepsSlider.getValue();
        refreshFromProcessor();
    };
    addAndMakeVisible (stepsSlider);
    styleLabel (stepsLbl, "STEPS");          addAndMakeVisible (stepsLbl);

    for (int i = 0; i < kNumResolutions; ++i)
        resolutionBox.addItem (kResolutionNames[i], i + 1);
    resolutionBox.onChange = [this]
    {
        proc.patterns[(size_t) currentPattern()].resolution = resolutionBox.getSelectedId() - 1;
    };
    addAndMakeVisible (resolutionBox);
    styleLabel (resLbl, "RESOLUTION");       addAndMakeVisible (resLbl);

    // ---- Shuffle
    shuffleBtn.setClickingTogglesState (true);
    shuffleBtn.onClick = [this] { proc.patterns[(size_t) currentPattern()].shuffle = shuffleBtn.getToggleState(); };
    addAndMakeVisible (shuffleBtn);
    styleKnob (shuffleKnob, 0, 100, 1, "%");
    shuffleKnob.onValueChange = [this] { proc.shuffleAmount = (float) shuffleKnob.getValue() / 100.0f; };
    addAndMakeVisible (shuffleKnob);
    styleLabel (shuffleLbl, "SHUFFLE AMT");  addAndMakeVisible (shuffleLbl);

    // ---- Edit steps pages
    const char* pageNames[4] = { "1-16", "17-32", "33-48", "49-64" };
    for (int i = 0; i < 4; ++i)
    {
        pageBtns[i].setButtonText (pageNames[i]);
        pageBtns[i].onClick = [this, i] { selectPage (i); };
        addAndMakeVisible (pageBtns[i]);
    }
    styleLabel (editLbl, "EDIT STEPS");      addAndMakeVisible (editLbl);

    // ---- Dynamic
    const char* dynNames[3] = { "Hard", "Medium", "Soft" };
    const juce::Colour dynCols[3] = { col::hard, col::medium, col::soft };
    for (int i = 0; i < 3; ++i)
    {
        dynBtns[i].setButtonText (dynNames[i]);
        dynBtns[i].setColour (juce::TextButton::buttonOnColourId, dynCols[i]);
        dynBtns[i].onClick = [this, i] { grid.dynamic = (uint8_t) (3 - i); refreshFromProcessor(); };
        addAndMakeVisible (dynBtns[i]);
    }
    styleLabel (dynLbl, "DYNAMIC");          addAndMakeVisible (dynLbl);

    // ---- Flam / gate
    flamBtn.setClickingTogglesState (true);
    flamBtn.setColour (juce::TextButton::buttonOnColourId, col::flamLed);
    flamBtn.setTooltip ("When on, new steps are entered with flam. Click the small dot above a step to toggle flam.");
    flamBtn.onClick = [this] { grid.flamMode = flamBtn.getToggleState(); };
    addAndMakeVisible (flamBtn);
    styleKnob (flamKnob, 1, 80, 1, " ms");
    flamKnob.onValueChange = [this] { proc.flamMs = (float) flamKnob.getValue(); };
    addAndMakeVisible (flamKnob);
    styleLabel (flamLbl, "FLAM TIME");       addAndMakeVisible (flamLbl);

    styleKnob (gateKnob, 5, 100, 1, "%");
    gateKnob.onValueChange = [this] { proc.gate = (float) gateKnob.getValue() / 100.0f; };
    addAndMakeVisible (gateKnob);
    styleLabel (gateLbl, "GATE");            addAndMakeVisible (gateLbl);

    // ---- Velocities
    for (auto* s : { &velHard, &velMed, &velSoft })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 34, 18);
        s->setRange (1, 127, 1);
        addAndMakeVisible (*s);
    }
    velHard.setColour (juce::Slider::trackColourId, col::hard);
    velMed .setColour (juce::Slider::trackColourId, col::medium);
    velSoft.setColour (juce::Slider::trackColourId, col::soft);
    velHard.onValueChange = [this] { proc.velHard = (int) velHard.getValue(); };
    velMed .onValueChange = [this] { proc.velMed  = (int) velMed.getValue(); };
    velSoft.onValueChange = [this] { proc.velSoft = (int) velSoft.getValue(); };
    styleLabel (velLbl, "VELOCITY  H / M / S"); addAndMakeVisible (velLbl);

    // ---- Select row
    for (int i = 0; i < kLanes; ++i)
    {
        laneBtns[i].onClick = [this, i] { selectLane (i); };
        laneBtns[i].setColour (juce::TextButton::buttonOnColourId, col::accent);
        addAndMakeVisible (laneBtns[i]);
    }
    noteSlider.setSliderStyle (juce::Slider::IncDecButtons);
    noteSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 64, 22);
    noteSlider.setRange (0, 127, 1);
    noteSlider.textFromValueFunction = [this] (double v) { return noteName ((int) v) + " (" + juce::String ((int) v) + ")"; };
    noteSlider.valueFromTextFunction = [] (const juce::String& t) { return (double) t.getIntValue(); };
    noteSlider.onValueChange = [this]
    {
        proc.lanes[(size_t) grid.lane].note = (int) noteSlider.getValue();
        refreshFromProcessor();
    };
    addAndMakeVisible (noteSlider);
    styleLabel (noteLbl, "NOTE");            addAndMakeVisible (noteLbl);

    chanSlider.setSliderStyle (juce::Slider::IncDecButtons);
    chanSlider.setTextBoxStyle (juce::Slider::TextBoxLeft, false, 36, 22);
    chanSlider.setRange (1, 16, 1);
    chanSlider.onValueChange = [this] { proc.lanes[(size_t) grid.lane].channel = (int) chanSlider.getValue(); };
    addAndMakeVisible (chanSlider);
    styleLabel (chanLbl, "MIDI CH");         addAndMakeVisible (chanLbl);

    // ---- Grid
    grid.onEdit = [this] { refreshFromProcessor(); };
    addAndMakeVisible (grid);

    // ---- Tools
    editBtn.onClick = [this] { showEditMenu(); };
    addAndMakeVisible (editBtn);

    exportBtn.onClick = [this]
    {
        const int pi = currentPattern();
        const auto name = juce::String::formatted ("SuperPattern_%c%d.mid", 'A' + pi / kPerBank, pi % kPerBank + 1);
        chooser = std::make_unique<juce::FileChooser> ("Save pattern as MIDI",
            juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile (name), "*.mid");
        chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles
                                | juce::FileBrowserComponent::warnAboutOverwriting,
                              [this, pi] (const juce::FileChooser& fc)
                              {
                                  auto f = fc.getResult();
                                  if (f != juce::File())
                                      proc.writePatternMidiFile (pi, f.withFileExtension ("mid"));
                              });
    };
    addAndMakeVisible (exportBtn);
    addAndMakeVisible (dragArea);

    styleLabel (outLbl, "MIDI OUT");
    addAndMakeVisible (outLbl);
    outBox.setTooltip ("Where the pattern is sent. In MPC Beats use the IAC Driver bus (enable it in Audio MIDI Setup).");
    outBox.onChange = [this]
    {
        const int id = outBox.getSelectedId();
        if (id == 1)      { proc.virtualOutEnabled = false; proc.setOutputDevice ({}); }
        else if (id == 2) { proc.virtualOutEnabled = true;  proc.setOutputDevice ({}); }
        else if (id >= 10 && id - 10 < outNames.size())
        {
            proc.virtualOutEnabled = false;
            proc.setOutputDevice (outNames[id - 10]);
        }
    };
    addAndMakeVisible (outBox);
    refreshBtn.setButtonText (juce::String::fromUTF8 ("\xe2\x86\xbb"));
    refreshBtn.setTooltip ("Refresh MIDI port list");
    refreshBtn.onClick = [this] { populateOutBox(); populateSyncBox(); };

    styleLabel (syncLbl, "SYNC IN");
    addAndMakeVisible (syncLbl);
    syncBox.setTooltip ("Follow MIDI clock (Start/Stop) from this port. In MPC: Preferences > MIDI/Sync > Sync Output = MIDI Clock.");
    syncBox.onChange = [this]
    {
        const int id = syncBox.getSelectedId();
        proc.setClockInput (id >= 10 && id - 10 < syncNames.size() ? syncNames[id - 10] : juce::String());
    };
    addAndMakeVisible (syncBox);
    addAndMakeVisible (refreshBtn);
    hostBtn.setTooltip ("Also send notes to the host. In MPC this goes to the selected track only, so keep it off there.");
    hostBtn.onClick = [this] { proc.hostOutEnabled = hostBtn.getToggleState(); };
    addAndMakeVisible (hostBtn);

    statusLbl.setJustificationType (juce::Justification::centredRight);
    statusLbl.setFont (juce::FontOptions (11.0f));
    addAndMakeVisible (statusLbl);

    // Initial values
    shuffleKnob.setValue (proc.shuffleAmount.load() * 100.0, juce::dontSendNotification);
    flamKnob.setValue (proc.flamMs.load(), juce::dontSendNotification);
    gateKnob.setValue (proc.gate.load() * 100.0, juce::dontSendNotification);
    velHard.setValue (proc.velHard.load(), juce::dontSendNotification);
    velMed .setValue (proc.velMed.load(),  juce::dontSendNotification);
    velSoft.setValue (proc.velSoft.load(), juce::dontSendNotification);
    hostBtn.setToggleState (proc.hostOutEnabled.load(), juce::dontSendNotification);
    populateOutBox();
    populateSyncBox();
    bank = currentPattern() / kPerBank;

    selectLane (0);
    refreshFromProcessor();

    setSize (1060, 360);
    startTimerHz (30);
}

SuperPatternEditor::~SuperPatternEditor()
{
    setLookAndFeel (nullptr);
}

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
        outNames.add (current);   // saved port that is offline right now

    for (int i = 0; i < outNames.size(); ++i)
        outBox.addItem (outNames[i], 10 + i);

    int sel = 1;
    if (current.isNotEmpty())                  sel = 10 + outNames.indexOf (current);
    else if (proc.virtualOutEnabled.load())    sel = 2;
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

void SuperPatternEditor::selectLane (int l)
{
    grid.lane = l;
    noteSlider.setValue (proc.lanes[(size_t) l].note.load(), juce::dontSendNotification);
    chanSlider.setValue (proc.lanes[(size_t) l].channel.load(), juce::dontSendNotification);
    noteSlider.updateText();
    refreshFromProcessor();
}

void SuperPatternEditor::selectPage (int pgIndex)
{
    grid.page = pgIndex;
    refreshFromProcessor();
}

void SuperPatternEditor::refreshFromProcessor()
{
    const int p = currentPattern();
    const int pending = proc.pendingPattern.load();
    auto& pat = proc.patterns[(size_t) p];
    const int length = pat.length.load();

    enableBtn.setToggleState (proc.enabled.load(), juce::dontSendNotification);
    muteBtn.setToggleState (! proc.muted.load(), juce::dontSendNotification);
    // RUN lights up while playing, whether started by RUN or by the host's Play.
    runBtn.setToggleState (proc.running.load() || (proc.isPlaying.load() && proc.enabled.load()), juce::dontSendNotification);

    for (int i = 0; i < kPerBank; ++i)
    {
        const int idx = bank * kPerBank + i;
        const bool isPending = idx == pending && (blink / 8) % 2 == 0;
        patternBtns[i].setToggleState (idx == p || isPending, juce::dontSendNotification);
    }
    for (int i = 0; i < kBanks; ++i)
        bankBtns[i].setToggleState (i == bank, juce::dontSendNotification);

    stepsSlider.setValue (length, juce::dontSendNotification);
    resolutionBox.setSelectedId (pat.resolution.load() + 1, juce::dontSendNotification);
    shuffleBtn.setToggleState (pat.shuffle.load(), juce::dontSendNotification);

    const int pages = (length - 1) / kPageSize + 1;
    if (grid.page >= 4) grid.page = 0;
    for (int i = 0; i < 4; ++i)
    {
        pageBtns[i].setToggleState (i == grid.page, juce::dontSendNotification);
        pageBtns[i].setAlpha (i < pages ? 1.0f : 0.45f);   // editable beyond length, like the original
    }

    for (int i = 0; i < 3; ++i)
        dynBtns[i].setToggleState (grid.dynamic == 3 - i, juce::dontSendNotification);

    for (int i = 0; i < kLanes; ++i)
    {
        laneBtns[i].setButtonText (juce::String (i + 1) + "  " + noteName (proc.lanes[(size_t) i].note.load()));
        laneBtns[i].setToggleState (i == grid.lane, juce::dontSendNotification);
    }

    const juce::String patName = juce::String::charToString ((juce::juce_wchar) ('A' + p / kPerBank)) + juce::String (p % kPerBank + 1);
    juce::String state = "stopped";
    if (proc.isPlaying.load())
        state = juce::String::fromUTF8 ("\xe2\x96\xb6 ")
                + (proc.clockDriven.load() ? "MIDI clock" : proc.hostIsPlaying.load() ? "host" : "RUN");
    statusLbl.setText ("Pattern " + patName + "   " + state, juce::dontSendNotification);
    grid.repaint();
}

void SuperPatternEditor::timerCallback()
{
    ++blink;
    refreshFromProcessor();
}

void SuperPatternEditor::showEditMenu()
{
    juce::PopupMenu m;
    const int p = currentPattern();
    const int lane = grid.lane;
    m.addSectionHeader ("Pattern");
    m.addItem ("Copy Pattern",  [this, p] { proc.copyPattern (p); });
    m.addItem ("Paste Pattern", proc.hasClipboard(), false, [this, p] { proc.pastePattern (p); refreshFromProcessor(); });
    m.addItem ("Clear Pattern", [this, p] { proc.clearPattern (p); });
    m.addSeparator();
    m.addItem ("Shift Pattern Left",  [this, p] { proc.shiftPattern (p, -1); });
    m.addItem ("Shift Pattern Right", [this, p] { proc.shiftPattern (p, +1); });
    m.addItem ("Randomize Pattern",   [this, p] { proc.randomize (p); });
    m.addItem ("Alter Pattern",       [this, p] { proc.alter (p); });
    m.addSectionHeader ("Selected lane (" + juce::String (lane + 1) + ")");
    m.addItem ("Shift Lane Left",  [this, p, lane] { proc.shiftPattern (p, -1, lane); });
    m.addItem ("Shift Lane Right", [this, p, lane] { proc.shiftPattern (p, +1, lane); });
    m.addItem ("Randomize Lane",   [this, p, lane] { proc.randomize (p, lane); });
    m.addItem ("Alter Lane",       [this, p, lane] { proc.alter (p, lane); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (editBtn));
}

void SuperPatternEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);

    auto header = getLocalBounds().removeFromTop (30).reduced (12, 0);
    g.setColour (col::text);
    g.setFont (juce::FontOptions (17.0f, juce::Font::bold));
    g.drawText ("SUPERPATTERN", header, juce::Justification::centredLeft);
    g.setColour (col::accent);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (juce::String::fromUTF8 ("pattern sequencer  \xc2\xb7  MIDI only"), header.withTrimmedLeft (150), juce::Justification::centredLeft);

    // Panels
    g.setColour (col::panel);
    g.fillRoundedRectangle (juce::Rectangle<float> (8, 34, (float) getWidth() - 16, 120), 8.0f);
    g.fillRoundedRectangle (juce::Rectangle<float> (8, 160, (float) getWidth() - 16, 156), 8.0f);

    g.setColour (col::dim);
    g.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    g.drawText ("SELECT", juce::Rectangle<int> (16, 166, 60, 30), juce::Justification::centredLeft);
}

void SuperPatternEditor::resized()
{
    statusLbl.setBounds (getWidth() - 260, 4, 248, 22);

    // ---- Top panel (y 34..154)
    const int top = 42;
    enableBtn.setBounds (16, top, 190, 22);
    muteBtn.setBounds (16, top + 28, 80, 26);
    runBtn.setBounds (16, top + 60, 80, 46);

    for (int i = 0; i < kPerBank; ++i)
        patternBtns[i].setBounds (106 + (i % 4) * 32, top + 28 + (i / 4) * 30, 30, 28);
    for (int i = 0; i < kBanks; ++i)
        bankBtns[i].setBounds (106 + i * 32, top + 88, 30, 22);

    int x = 250;
    stepsLbl.setBounds (x, top, 80, 16);
    stepsSlider.setBounds (x, top + 18, 80, 60);

    x += 92;
    resLbl.setBounds (x, top, 90, 16);
    resolutionBox.setBounds (x, top + 20, 90, 26);

    x += 102;
    shuffleBtn.setBounds (x, top + 2, 76, 26);
    shuffleLbl.setBounds (x - 4, top + 32, 84, 14);
    shuffleKnob.setBounds (x + 6, top + 46, 64, 58);

    x += 92;
    editLbl.setBounds (x, top, 70, 16);
    for (int i = 0; i < 4; ++i)
        pageBtns[i].setBounds (x, top + 18 + i * 22, 70, 21);

    x += 82;
    dynLbl.setBounds (x, top, 76, 16);
    for (int i = 0; i < 3; ++i)
        dynBtns[i].setBounds (x, top + 18 + i * 28, 76, 26);

    x += 88;
    flamBtn.setBounds (x, top + 2, 70, 26);
    flamLbl.setBounds (x - 6, top + 32, 82, 14);
    flamKnob.setBounds (x + 3, top + 46, 64, 58);

    x += 82;
    gateLbl.setBounds (x, top + 32, 64, 14);
    gateKnob.setBounds (x, top + 46, 64, 58);

    x += 76;
    velLbl.setBounds (x, top, getWidth() - x - 20, 16);
    velHard.setBounds (x, top + 22, getWidth() - x - 20, 22);
    velMed .setBounds (x, top + 48, getWidth() - x - 20, 22);
    velSoft.setBounds (x, top + 74, getWidth() - x - 20, 22);

    // ---- Select row (y 166..)
    const int selY = 168;
    const int laneW = 64;
    for (int i = 0; i < kLanes; ++i)
        laneBtns[i].setBounds (72 + i * (laneW + 4), selY, laneW, 28);

    const int nx = 72 + kLanes * (laneW + 4) + 12;
    noteLbl.setBounds (nx, selY - 4, 40, 14);
    noteSlider.setBounds (nx, selY + 8, 150, 24);
    chanLbl.setBounds (nx + 160, selY - 4, 60, 14);
    chanSlider.setBounds (nx + 160, selY + 8, getWidth() - nx - 180, 24);

    // ---- Steps
    grid.setBounds (16, selY + 38, getWidth() - 32, 104);

    // ---- Tools (bottom)
    const int ty = getHeight() - 36;
    editBtn.setBounds (12, ty, 90, 28);
    exportBtn.setBounds (108, ty, 90, 28);
    dragArea.setBounds (204, ty, 100, 28);
    outLbl.setBounds (310, ty, 60, 28);
    outBox.setBounds (370, ty, 190, 28);
    syncLbl.setBounds (566, ty, 56, 28);
    syncBox.setBounds (622, ty, 190, 28);
    refreshBtn.setBounds (818, ty, 32, 28);
    hostBtn.setBounds (858, ty, getWidth() - 866, 28);
}
