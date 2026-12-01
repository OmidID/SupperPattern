// Engine tests: timing, transport, devices, ties, state and project files.
// Run with ctest (cmake -DSP_BUILD_TESTS=ON). On Linux CI they run under xvfb.

#include "PluginProcessor.h"
#include "DrumSequencer.h"
#include <iostream>

using namespace sp;
using namespace sp::drum;

static int failures = 0;
#define CHECK(cond) do { if (! (cond)) { ++failures; std::cerr << "FAILED: " #cond "  (" << __FILE__ << ":" << __LINE__ << ")\n"; } } while (0)
#define CHECK_NEAR(a, b, tol) CHECK (std::abs ((double) (a) - (double) (b)) <= (tol))

namespace
{
constexpr double sr = 48000.0;
constexpr int block = 512;

struct FakeHead : juce::AudioPlayHead
{
    double ppq = 0, bpm = 120;
    bool playing = false, reportPlaying = true;

    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p;
        p.setBpm (bpm);
        p.setPpqPosition (ppq);
        p.setIsPlaying (playing && reportPlaying);
        p.setTimeSignature (TimeSignature { 4, 4 });
        return p;
    }
};

struct Event { long sample; juce::MidiMessage msg; };

struct Rig
{
    SuperPatternProcessor proc;
    FakeHead head;
    long t = 0;

    Rig()
    {
        proc.setPlayHead (&head);
        proc.prepareToPlay (sr, block);
        proc.hostOutEnabled = true;    // read events from the plugin MIDI out
        proc.setOutputDevice ({});
        proc.virtualOutEnabled = false;
        proc.setClockInput ({});
    }

    std::vector<Event> run (double seconds)
    {
        std::vector<Event> ev;
        juce::AudioBuffer<float> buf (2, block);
        const int blocks = (int) std::ceil (seconds * sr / block);
        for (int b = 0; b < blocks; ++b)
        {
            juce::MidiBuffer m;
            proc.processBlock (buf, m);
            for (auto md : m)
                ev.push_back ({ t + md.samplePosition, md.getMessage() });
            t += block;
            if (head.playing)
                head.ppq += block / (sr * 60.0 / head.bpm);
        }
        return ev;
    }

    DrumSequencer& addDrum() { return *static_cast<DrumSequencer*> (proc.addDevice (DrumSequencer::typeID)); }
};

std::vector<long> noteOns (const std::vector<Event>& ev, int note = -1, int channel = -1)
{
    std::vector<long> r;
    for (auto& e : ev)
        if (e.msg.isNoteOn() && (note < 0 || e.msg.getNoteNumber() == note) && (channel < 0 || e.msg.getChannel() == channel))
            r.push_back (e.sample);
    return r;
}

std::vector<long> noteOffs (const std::vector<Event>& ev, int note)
{
    std::vector<long> r;
    for (auto& e : ev)
        if (e.msg.isNoteOff() && e.msg.getNoteNumber() == note)
            r.push_back (e.sample);
    return r;
}

//==============================================================================
void testHostTiming()
{
    Rig r;
    auto& d = r.addDrum();
    d.channel = 1;
    for (int s : { 0, 4, 8, 12 })
        d.patterns[0].steps[0][(size_t) s].level = Hard;

    r.head.playing = true;
    const auto on = noteOns (r.run (2.1), 36);       // 120 BPM: one beat = 24000 samples
    CHECK (on.size() == 5);
    if (on.size() == 5)
    {
        CHECK_NEAR (on[0], 0, 1);
        CHECK_NEAR (on[1], 24000, 1);
        CHECK_NEAR (on[2], 48000, 1);
        CHECK_NEAR (on[3], 72000, 1);
        CHECK_NEAR (on[4], 96000, 1);                 // loops after 16 steps
    }
}

void testShuffleAndFlam()
{
    Rig r;
    auto& d = r.addDrum();
    d.patterns[0].shuffle = true;
    d.shuffleAmount = 0.5f;
    d.patterns[0].steps[0][0].level = Medium;
    d.patterns[0].steps[0][1].level = Medium;
    d.patterns[0].steps[1][4].level = Hard;
    d.patterns[0].steps[1][4].flam = true;

    r.head.playing = true;
    const auto ev = r.run (0.6);
    const auto kick = noteOns (ev, 36);
    CHECK (kick.size() == 2);
    if (kick.size() == 2)
        CHECK_NEAR (kick[1], 6000 + 1500, 1);         // 2nd 16th delayed by 25 %

    const auto snare = noteOns (ev, 38);
    CHECK (snare.size() == 2);                        // grace + main hit
    if (snare.size() == 2)
        CHECK_NEAR (snare[1] - snare[0], 0.020 * sr, 2);
}

void testTies()
{
    Rig r;
    auto& d = r.addDrum();
    d.patterns[0].steps[0][0].level = Hard;
    for (int k = 1; k < 4; ++k) d.patterns[0].steps[0][(size_t) k].tie = true;
    d.patterns[0].steps[0][4].level = Medium;

    CHECK (DrumSequencer::tiesAfter (d.patterns[0], 0, 0, 16) == 3);

    r.head.playing = true;
    const auto ev = r.run (0.7);
    const auto on = noteOns (ev, 36), off = noteOffs (ev, 36);
    CHECK (on.size() == 2 && off.size() == 2);
    if (on.size() == 2 && off.size() == 2)
    {
        CHECK_NEAR (on[0], 0, 1);
        CHECK_NEAR (off[0], 3.5 * 6000, 1);           // 3 tied steps + 50 % gate
        CHECK_NEAR (on[1], 24000, 1);
    }

    d.alter (0, 0);                                    // long note stays in one piece
    int heads = 0, longest = 0;
    for (int s = 0; s < 16; ++s)
        if (d.patterns[0].steps[0][(size_t) s].level.load() != Off)
        {
            ++heads;
            longest = juce::jmax (longest, DrumSequencer::tiesAfter (d.patterns[0], 0, s, 16));
        }
    CHECK (heads == 2);
    CHECK (longest == 3);
}

void testPatternSwitchOnBar()
{
    Rig r;
    auto& d = r.addDrum();
    d.notes[9] = 60;
    d.patterns[1].steps[9][0].level = Hard;
    d.patterns[1].length = 4;

    r.head.playing = true;
    r.head.ppq = 1.0;
    r.run (0.05);                                      // now playing
    d.requestPattern (1);
    CHECK (d.pendingPattern.load() == 1);
    const auto on = noteOns (r.run (2.0), 60);
    CHECK (! on.empty());
    if (! on.empty())
        CHECK_NEAR (on[0], 3.0 * 24000, block);        // switches on bar 2 (ppq 4)
    CHECK (d.selectedPattern.load() == 1);
}

void testChannelsBypassSoloAndPlayAll()
{
    Rig r;
    auto& a = r.addDrum();
    auto& b = r.addDrum();
    a.channel = 1;
    b.channel = 2;
    a.patterns[0].steps[0][0].level = Hard;
    b.patterns[0].steps[1][0].level = Hard;

    r.head.playing = true;
    auto ev = r.run (0.1);
    CHECK (noteOns (ev, 36, 1).size() == 1);
    CHECK (noteOns (ev, 38, 2).size() == 1);

    r.head.ppq = 0;
    b.bypass = true;
    ev = r.run (0.1);
    CHECK (noteOns (ev, 38).empty());
    b.bypass = false;

    // transport stopped: only the device started with RUN plays
    r.head.playing = false;
    r.run (0.05);
    b.running = true;
    ev = r.run (0.1);
    CHECK (noteOns (ev, 36).empty());
    CHECK (noteOns (ev, 38, 2).size() == 1);
    r.proc.stopAll();
    r.run (0.05);
    CHECK (! b.isPlaying.load());

    // SYNC off + PLAY ALL uses the internal tempo
    r.proc.syncEnabled = false;
    r.proc.internalBpm = 60.0f;
    r.proc.playAll = true;
    a.patterns[0].steps[0][4].level = Hard;
    ev = r.run (1.2);
    const auto on = noteOns (ev, 36);
    CHECK (on.size() == 2);
    if (on.size() == 2)
        CHECK_NEAR (on[1] - on[0], sr, block);         // one beat at 60 BPM
    r.proc.stopAll();
}

void testSilentHost()
{
    // Like MPC Beats: the host never says "playing" but the position moves.
    Rig r;
    auto& d = r.addDrum();
    d.patterns[0].steps[0][0].level = Hard;
    d.patterns[0].steps[0][4].level = Hard;
    r.head.playing = true;
    r.head.reportPlaying = false;
    CHECK (noteOns (r.run (1.1), 36).size() == 2);
}

void testMidiClock()
{
    Rig r;
    r.proc.setPlayHead (nullptr);
    auto& d = r.addDrum();
    d.patterns[0].steps[0][0].level = Hard;

    juce::MidiInputCallback& cb = r.proc;
    juce::AudioBuffer<float> buf (2, block);
    const double tickMs = 500.0 / 24.0;       // 120 BPM
    const double start = juce::Time::getMillisecondCounterHiRes();
    double nextTick = start;
    cb.handleIncomingMidiMessage (nullptr, juce::MidiMessage::midiStart());

    int hits = 0;
    for (int b = 0; b < 120; ++b)
    {
        const double until = start + (b + 1) * (block * 1000.0 / sr);
        while (juce::Time::getMillisecondCounterHiRes() < until)
            if (juce::Time::getMillisecondCounterHiRes() >= nextTick)
            {
                cb.handleIncomingMidiMessage (nullptr, juce::MidiMessage::midiClock());
                nextTick += tickMs;
            }
        juce::MidiBuffer m;
        r.proc.processBlock (buf, m);
        for (auto md : m) hits += md.getMessage().isNoteOn() ? 1 : 0;
    }
    CHECK (r.proc.clockDriven.load());
    CHECK (hits >= 1);
    CHECK_NEAR (r.proc.currentBpm.load(), 120.0, 3.0);

    cb.handleIncomingMidiMessage (nullptr, juce::MidiMessage::midiStop());
    juce::MidiBuffer m;
    r.proc.processBlock (buf, m);
    CHECK (! r.proc.transportPlaying.load());
}

void testRackAndState()
{
    SuperPatternProcessor p;
    auto* a = p.addDevice (DrumSequencer::typeID);
    auto* b = p.addDevice (DrumSequencer::typeID);
    CHECK (a->name == "Pattern 1" && b->name == "Pattern 2");
    p.removeDevice (a);
    auto* c = p.addDevice (DrumSequencer::typeID);
    CHECK (c->name == "Pattern 3");
    p.moveDevice (c, -1);
    CHECK (p.getDevices().front() == c);

    b->name = "Bass groove";
    b->channel = 2;
    b->collapsed = true;
    static_cast<DrumSequencer*> (b)->patterns[3].steps[2][7].level = Soft;
    static_cast<DrumSequencer*> (b)->patterns[3].steps[2][8].tie = true;

    juce::MemoryBlock mb;
    p.getStateInformation (mb);
    SuperPatternProcessor q;
    q.setStateInformation (mb.getData(), (int) mb.getSize());
    const auto devices = q.getDevices();
    CHECK (devices.size() == 2);
    if (devices.size() == 2)
    {
        CHECK (devices[1]->name == "Bass groove");
        CHECK (devices[1]->channel.load() == 2);
        CHECK (devices[1]->collapsed);
        auto* qb = static_cast<DrumSequencer*> (devices[1]);
        CHECK (qb->patterns[3].steps[2][7].level.load() == Soft);
        CHECK (qb->patterns[3].steps[2][8].tie.load());
    }
}

void testVersion1Migration()
{
    juce::XmlElement root ("SuperPattern");
    root.setAttribute ("version", 1);
    for (int l = 0; l < kLanes; ++l)
    {
        auto* e = root.createNewChildElement ("Lane");
        e->setAttribute ("note", 40 + l);
        e->setAttribute ("channel", 5);
    }
    auto* pe = root.createNewChildElement ("Pattern");
    pe->setAttribute ("length", 8);
    pe->setAttribute ("l0", "3000");

    juce::MemoryBlock mb;
    juce::AudioProcessor::copyXmlToBinary (root, mb);
    SuperPatternProcessor p;
    p.setStateInformation (mb.getData(), (int) mb.getSize());
    CHECK (p.getDevices().size() == 1);
    if (p.getDevices().size() == 1)
    {
        auto* d = static_cast<DrumSequencer*> (p.getDevices()[0]);
        CHECK (d->channel.load() == 5);
        CHECK (d->notes[0].load() == 40);
        CHECK (d->patterns[0].length.load() == 8);
        CHECK (d->patterns[0].steps[0][0].level.load() == Hard);
    }
}

void testProjectFiles()
{
    auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SuperPatternTests");
    dir.deleteRecursively();
    dir.createDirectory();

    SuperPatternProcessor p;
    auto* d = static_cast<DrumSequencer*> (p.addDevice (DrumSequencer::typeID));
    d->name = "Kick line";
    d->patterns[0].steps[0][5].level = Hard;
    p.internalBpm = 97.0f;

    const auto file = dir.getChildFile ("My Song.superpattern");
    CHECK (p.saveProject (file));
    CHECK (p.getRecentProjects()[0] == file.getFullPathName());

    SuperPatternProcessor q;
    q.addDevice (DrumSequencer::typeID);
    CHECK (q.loadProject (file));
    CHECK (q.getDevices().size() == 1);
    CHECK (q.getDevices()[0]->name == "Kick line");
    CHECK_NEAR (q.internalBpm.load(), 97.0, 0.01);
    CHECK (q.getProjectFile() == file);

    for (int i = 0; i < 25; ++i)
        p.saveProject (dir.getChildFile ("p" + juce::String (i) + ".superpattern"));
    CHECK (p.getRecentProjects().size() == 20);

    q.newProject();
    CHECK (q.getDevices().empty());
    CHECK (q.getProjectFile() == juce::File());
    dir.deleteRecursively();
}

void testMidiExport()
{
    DrumSequencer d;
    d.patterns[0].steps[0][0].level = Hard;
    d.patterns[0].steps[0][1].tie = true;
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sp_test.mid");
    d.writeMidiFile (0, 120.0, f);

    juce::FileInputStream in (f);
    juce::MidiFile mf;
    CHECK (mf.readFrom (in));
    int ons = 0;
    double onTime = -1, offTime = -1;
    if (mf.getNumTracks() > 0)
        for (auto* e : *mf.getTrack (0))
        {
            if (e->message.isNoteOn())  { ++ons; onTime = e->message.getTimeStamp(); }
            if (e->message.isNoteOff()) offTime = e->message.getTimeStamp();
        }
    CHECK (ons == 1);
    CHECK_NEAR (offTime - onTime, 1.5 * 0.25 * 960, 1);   // tied: 1 step + 50 % gate
    f.deleteFile();
}
} // namespace

int main()
{
    // Keep the user's real recent-project list untouched.
    const auto settingsDir = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SuperPatternTestSettings");
    settingsDir.deleteRecursively();
    #if JUCE_WINDOWS
     _putenv_s ("SUPERPATTERN_SETTINGS_DIR", settingsDir.getFullPathName().toRawUTF8());
    #else
     setenv ("SUPERPATTERN_SETTINGS_DIR", settingsDir.getFullPathName().toRawUTF8(), 1);
    #endif

    juce::ScopedJuceInitialiser_GUI juce;

    testHostTiming();
    testShuffleAndFlam();
    testTies();
    testPatternSwitchOnBar();
    testChannelsBypassSoloAndPlayAll();
    testSilentHost();
    testMidiClock();
    testRackAndState();
    testVersion1Migration();
    testProjectFiles();
    testMidiExport();

    if (failures == 0)
        std::cout << "All SuperPattern engine tests passed.\n";
    else
        std::cerr << failures << " check(s) failed.\n";
    return failures == 0 ? 0 : 1;
}
