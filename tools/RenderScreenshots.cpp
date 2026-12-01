// Renders the screenshots in docs/images from demo content.
// Build with -DSP_BUILD_SCREENSHOTS=ON, run:  SuperPatternScreenshots <output-folder>
// (On a headless Linux machine run it under xvfb-run.)

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "DrumSequencer.h"
#include <iostream>

using namespace sp;
using namespace sp::drum;

namespace
{
struct DemoHead : juce::AudioPlayHead
{
    double ppq = 0;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (96.0);
        p.setPpqPosition (ppq);
        p.setIsPlaying (true);
        p.setTimeSignature (TimeSignature { 4, 4 });
        return p;
    }
};

void hits (DrumSequencer& d, int pattern, int lane, std::initializer_list<int> steps, Level level = Medium)
{
    for (int s : steps)
        d.patterns[(size_t) pattern].steps[(size_t) lane][(size_t) s].level = level;
}

void tie (DrumSequencer& d, int pattern, int lane, int from, int to)
{
    for (int s = from; s <= to; ++s)
        d.patterns[(size_t) pattern].steps[(size_t) lane][(size_t) s].tie = true;
}

DrumSequencer& add (SuperPatternProcessor& p, const juce::String& name, int channel)
{
    auto& d = *static_cast<DrumSequencer*> (p.addDevice (DrumSequencer::typeID));
    d.name = name;
    d.channel = channel;
    return d;
}

void buildDemo (SuperPatternProcessor& p)
{
    auto& drums = add (p, "Drums", 10);
    hits (drums, 0, 0, { 0, 6, 8, 11 }, Hard);                    // kick
    hits (drums, 0, 1, { 4, 12 }, Hard);                          // snare
    hits (drums, 0, 2, { 0, 2, 4, 6, 8, 10, 12, 14 }, Medium);    // closed hat
    hits (drums, 0, 2, { 1, 5, 9, 13 }, Soft);
    hits (drums, 0, 3, { 15 }, Medium);                           // open hat
    drums.patterns[0].steps[1][15].level = Soft;
    drums.patterns[0].steps[1][15].flam = true;
    drums.patterns[0].shuffle = true;
    drums.shuffleAmount = 0.35f;

    auto& bass = add (p, "Bass line", 2);
    bass.notes[0] = 36; bass.notes[1] = 39; bass.notes[2] = 43;
    hits (bass, 0, 0, { 0 }, Hard);   tie (bass, 0, 0, 1, 2);
    hits (bass, 0, 0, { 6 }, Medium);
    hits (bass, 0, 1, { 8 }, Hard);   tie (bass, 0, 1, 9, 11);
    hits (bass, 0, 2, { 14 }, Soft);
    bass.collapsed = true;

    auto& chords = add (p, "Chord stabs", 3);
    hits (chords, 0, 0, { 3, 10 }, Medium);
    chords.collapsed = true;

    auto& perc = add (p, "Percussion", 10);
    hits (perc, 0, 4, { 2, 7, 13 }, Soft);
    perc.collapsed = true;
    perc.bypass = true;
}

void play (SuperPatternProcessor& p, DemoHead& head, double beats)
{
    p.setPlayHead (&head);
    p.prepareToPlay (48000.0, 512);
    p.hostOutEnabled = false;
    juce::AudioBuffer<float> buf (2, 512);
    const double perBlock = 512.0 / (48000.0 * 60.0 / 96.0);
    for (double b = 0; b < beats; b += perBlock)
    {
        juce::MidiBuffer m;
        p.processBlock (buf, m);
        head.ppq += perBlock;
    }
}

void save (const juce::Image& img, const juce::File& file)
{
    file.deleteFile();
    juce::FileOutputStream os (file);
    juce::PNGImageFormat().writeImageToStream (img, os);
    std::cout << "wrote " << file.getFullPathName() << "\n";
}

juce::Image snapshot (juce::Component& c, juce::Rectangle<int> area, float scale)
{
    return c.createComponentSnapshot (area, true, scale);
}
} // namespace

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juce;
    const juce::File out (argc > 1 ? juce::File::getCurrentWorkingDirectory().getChildFile (argv[1])
                                   : juce::File::getCurrentWorkingDirectory().getChildFile ("docs/images"));
    out.createDirectory();
    constexpr float scale = 1.5f;

    // 1. Main view: rack with one expanded device and three collapsed ones, playing.
    {
        SuperPatternProcessor p;
        p.setOutputDevice ({});
        p.setClockInput ({});
        buildDemo (p);
        DemoHead head;
        play (p, head, 1.3);

        std::unique_ptr<SuperPatternEditor> ed (static_cast<SuperPatternEditor*> (p.createEditor()));
        ed->setSize (1240, 640);
        ed->setVisible (true);
        ed->refreshNow();
        save (snapshot (*ed, ed->getLocalBounds(), scale), out.getChildFile ("main.png"));

        // 2. Toolbar only
        save (snapshot (*ed, { 0, 0, 1240, 96 }, scale), out.getChildFile ("toolbar.png"));

        // 3. All devices collapsed
        for (auto* d : p.getDevices()) d->collapsed = true;
        p.rackVersion++;          // forces the editor to lay out again
        ed->refreshNow();
        ed->setSize (1240, 300);
        save (snapshot (*ed, ed->getLocalBounds(), scale), out.getChildFile ("collapsed.png"));
    }

    // 4. Long notes (tie) and flam close-up
    {
        SuperPatternProcessor p;
        p.setOutputDevice ({});
        p.setClockInput ({});
        auto& d = add (p, "Long notes", 1);
        hits (d, 0, 0, { 0 }, Hard);   tie (d, 0, 0, 1, 3);
        hits (d, 0, 0, { 4 }, Soft);
        hits (d, 0, 0, { 6 }, Medium); tie (d, 0, 0, 7, 7);
        hits (d, 0, 0, { 8 }, Hard);   tie (d, 0, 0, 9, 13);
        hits (d, 0, 0, { 15 }, Medium);
        d.patterns[0].steps[0][15].flam = true;
        d.patterns[0].steps[0][4].flam = true;

        std::unique_ptr<SuperPatternEditor> ed (static_cast<SuperPatternEditor*> (p.createEditor()));
        ed->setSize (1240, 520);
        ed->setVisible (true);
        ed->refreshNow();
        // the step grid sits at the lower part of the device
        save (snapshot (*ed, { 10, 96 + 10 + 34 + 128, 1220, 186 }, scale), out.getChildFile ("steps-tie-flam.png"));
    }

    // 5. Empty rack
    {
        SuperPatternProcessor p;
        p.setOutputDevice ({});
        p.setClockInput ({});
        std::unique_ptr<SuperPatternEditor> ed (static_cast<SuperPatternEditor*> (p.createEditor()));
        ed->setSize (1240, 420);
        ed->setVisible (true);
        ed->refreshNow();
        save (snapshot (*ed, ed->getLocalBounds(), scale), out.getChildFile ("empty-rack.png"));
    }
    return 0;
}
