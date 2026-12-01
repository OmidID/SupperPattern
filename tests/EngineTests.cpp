// Engine tests: timing, transport, devices, ties, state and project files.
// Run with ctest (cmake -DSP_BUILD_TESTS=ON). On Linux CI they run under xvfb.

#include "PluginProcessor.h"
#include "DrumSequencer.h"
#include "MelodySequencer.h"
#include "SandboxAccess.h"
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
    MelodySequencer& addMelody() { return *static_cast<MelodySequencer*> (proc.addDevice (MelodySequencer::typeID)); }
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

    // Recent projects keep a security-scoped bookmark on macOS (sandbox); forgetting removes it.
    p.restoreRecentProjectAccess();
    const juce::File newest (p.getRecentProjects()[0]);
    p.forgetRecentProject (newest);
    CHECK (! p.getRecentProjects().contains (newest.getFullPathName()));
    dir.deleteRecursively();
}

void testSandboxBookmarks()
{
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("SuperPatternBookmark.superpattern");
    f.replaceWithText ("<SuperPattern/>");
    const auto bookmark = sandbox::createBookmark (f);
   #if JUCE_MAC
    CHECK (bookmark.isNotEmpty());
    CHECK (sandbox::resolveBookmark (bookmark).getFullPathName() == f.getFullPathName());
   #else
    CHECK (bookmark.isEmpty());
   #endif
    CHECK (sandbox::resolveBookmark ("not a bookmark") == juce::File());
    CHECK (sandbox::resolveBookmark ({}) == juce::File());
    f.deleteFile();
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

//==============================================================================
// Melody Pattern Sequencer
namespace
{
void flatMelody (MelodySequencer& m, int p, float value)
{
    for (auto& c : m.patterns[(size_t) p].contour) c = value;
}

std::vector<int> pitchesOf (const std::vector<Event>& ev)
{
    std::vector<int> r;
    for (auto& e : ev)
        if (e.msg.isNoteOn()) r.push_back (e.msg.getNoteNumber());
    return r;
}

void testMelodyRhythm()
{
    melody::PatternData d;
    d.ring = 16; d.hits = 4; d.rotate = 0;
    std::vector<int> hits;
    for (int s = 0; s < 16; ++s) if (MelodySequencer::isHit (d, s)) hits.push_back (s);
    CHECK ((hits == std::vector<int> { 0, 4, 8, 12 }));

    d.rotate = 1;
    hits.clear();
    for (int s = 0; s < 16; ++s) if (MelodySequencer::isHit (d, s)) hits.push_back (s);
    CHECK ((hits == std::vector<int> { 1, 5, 9, 13 }));

    d.ring = 32; d.hits = 5; d.rotate = 0;
    int count = 0;
    for (int s = 0; s < 32; ++s) count += MelodySequencer::isHit (d, s) ? 1 : 0;
    CHECK (count == 5);
    CHECK (MelodySequencer::isHit (d, 0));
    CHECK (MelodySequencer::isHit (d, 32));          // the ring repeats

    // Ties have their own ring: there can be more ties than notes.
    d.ring = 16; d.hits = 2; d.ties = 8;
    int ties = 0;
    for (int s = 0; s < 16; ++s) ties += MelodySequencer::isTie (d, s) ? 1 : 0;
    CHECK (ties == 8);
    CHECK (! MelodySequencer::isTie (d, 0));

    // A rhythm note on the same step wins over the tie.
    d.hits = 4; d.ties = 16;
    CHECK (MelodySequencer::isTie (d, 4) && ! MelodySequencer::isTieStep (d, 4));
    CHECK (MelodySequencer::isTieStep (d, 5));
}

void testMelodyTonalityAndRange()
{
    Rig r;
    auto& m = r.addMelody();
    m.key = 2;            // D
    m.mode = 1;           // Dorian
    m.octave = 2;         // D2 .. D5
    auto& p = m.patterns[0];
    p.hits = 16;
    p.harmony = (int) melody::Harmony::Scale;

    r.head.playing = true;
    const auto notes = pitchesOf (r.run (8.0));          // 4 bars at 120 BPM
    CHECK (notes.size() > 40);
    const int low = (2 + 2) * 12 + 2;
    for (int n : notes)
    {
        const int pc = ((n - 2) % 12 + 12) % 12;
        bool inScale = false;
        for (int st : melody::kModeSteps[1]) inScale = inScale || st == pc;
        CHECK (inScale);
        CHECK (n >= low && n <= low + 36);
    }

    // Chord tones only: each note belongs to the chord of its bar.
    m.mode = 0; m.key = 0;
    p.harmony = (int) melody::Harmony::Chord;
    const auto d = m.snapshot (0);
    const auto t = m.tonality();
    for (int k = 0; k < MelodySequencer::loopSteps (d); ++k)
    {
        const int pitch = MelodySequencer::pitchAt (d, t, k);
        if (pitch < 0) continue;
        const int degree = d.chords[(k / 16) % d.bars];
        const int pc = pitch % 12;
        bool chordTone = false;
        for (int i : { 0, 2, 4 }) chordTone = chordTone || melody::kModeSteps[0][(degree + i) % 7] == pc;
        CHECK (chordTone);
    }
}

std::vector<Event> pitchWheels (const std::vector<Event>& ev)
{
    std::vector<Event> r;
    for (auto& e : ev)
        if (e.msg.isPitchWheel()) r.push_back (e);
    return r;
}

void testMelodyTies()
{
    // Same pitch: the rhythm note is held through the ties. No extra notes, no bend.
    {
        Rig r;
        auto& m = r.addMelody();
        auto& p = m.patterns[0];
        flatMelody (m, 0, 0.5f);
        p.hits = 4; p.ties = 16; p.arpNotes = 1;          // tie on every step
        r.head.playing = true;
        const auto ev = r.run (2.05);                     // one bar
        const auto ons = pitchesOf (ev);
        CHECK (ons.size() == 5);                          // only the 4 rhythm notes + the next downbeat
        CHECK (pitchWheels (ev).empty());
        const auto off = noteOffs (ev, ons.empty() ? 0 : ons[0]);
        CHECK (! off.empty());
        if (! off.empty())
            CHECK (off[0] > 3 * 6000);                    // held through the tied steps 1-3
    }
    // Different pitch: NO second note. The held note is bent to the new pitch.
    {
        Rig r;
        auto& m = r.addMelody();
        m.bendRange = 12;
        m.glide = 0.5f;
        auto& p = m.patterns[0];
        p.harmony = (int) melody::Harmony::Scale;
        flatMelody (m, 0, 0.6f);
        for (int k = 0; k < 8; ++k) p.contour[(size_t) k] = 0.5f;
        p.hits = 1;                                       // one rhythm note on step 0
        p.ties = 1; p.tieRotate = 9;                      // one tie, on step 8
        const auto d = m.snapshot (0);
        const auto t = m.tonality();
        CHECK (MelodySequencer::isTieStep (d, 8));
        const int first = MelodySequencer::pitchAt (d, t, 0), second = MelodySequencer::pitchAt (d, t, 8);
        CHECK (first != second && std::abs (second - first) <= 12);
        CHECK (MelodySequencer::noteAt (d, t, 8, 0.8f, 100, 0).pitch < 0);   // a tie never starts a note
        const auto bend = MelodySequencer::bendAt (d, t, 8);
        CHECK (bend.valid && bend.base == first && bend.from == 0 && bend.to == second - first);

        r.head.playing = true;
        const auto ev = r.run (2.05);                     // to the next downbeat
        const auto ons = pitchesOf (ev);
        // No note-on for the tie: only the rhythm notes on step 0 and on the next downbeat (step 16,
        // where the melody is already at the higher pitch).
        CHECK (ons.size() == 2 && ons[0] == first && ons[1] == second);
        const auto pw = pitchWheels (ev);
        CHECK (pw.size() >= 3);
        if (pw.size() >= 3)
        {
            CHECK (pw.front().sample >= 48000);           // the slide starts at step 8 (two beats)
            CHECK (pw.front().msg.getPitchWheelValue() != 8192);
            const auto& peak = pw[pw.size() - 2];         // last point of the slide
            CHECK (peak.msg.getPitchWheelValue() == MelodySequencer::bendValue (second - first, 12));
            CHECK (peak.sample <= 48000 + 3000 + 1);      // glide = half a step
            CHECK_NEAR (pw.back().sample, 96000, 1);      // reset at the next rhythm note...
            CHECK (pw.back().msg.getPitchWheelValue() == 8192);
            const auto on = noteOns (ev, second);
            CHECK (on.size() == 1 && pw.back().sample <= on[0]);   // ...before its note-on
        }
    }
    // Bend values: centre, full range, clamped.
    CHECK (MelodySequencer::bendValue (0, 12) == 8192);
    CHECK (MelodySequencer::bendValue (12, 12) == 16383);
    CHECK (MelodySequencer::bendValue (-12, 12) == 0);
    CHECK (MelodySequencer::bendValue (30, 12) == 16383);
    // Ties without any rhythm note never sound.
    {
        MelodySequencer m;
        auto& p = m.patterns[0];
        flatMelody (m, 0, 0.5f);
        p.hits = 0; p.ties = 8;
        const auto d = m.snapshot (0);
        const auto t = m.tonality();
        for (int k = 0; k < 16; ++k)
        {
            CHECK (MelodySequencer::noteAt (d, t, k, 0.8f, 100, 0).pitch < 0);
            CHECK (! MelodySequencer::bendAt (d, t, k).valid);
        }
    }
}

void testMelodyArpeggio()
{
    MelodySequencer m;
    auto& p = m.patterns[0];
    flatMelody (m, 0, 0.3f);
    p.hits = 16; p.arpNotes = 3; p.arpMode = (int) melody::Arp::Up;
    p.harmony = (int) melody::Harmony::Chord;
    for (auto& c : p.chords) c = 0;                       // C major everywhere
    const auto d = m.snapshot (0);
    const auto t = m.tonality();

    std::vector<int> seqPitches;
    for (int k = 0; k < 6; ++k) seqPitches.push_back (MelodySequencer::pitchAt (d, t, k));
    CHECK (seqPitches[0] < seqPitches[1] && seqPitches[1] < seqPitches[2]);    // goes up
    CHECK (seqPitches[3] == seqPitches[0] && seqPitches[4] == seqPitches[1]); // and repeats
    for (int n : seqPitches)
        CHECK (n % 12 == 0 || n % 12 == 4 || n % 12 == 7);
}

void testMelodyChordNames()
{
    melody::Tonality t;     // C major
    const char* expected[7] = { "C", "Dm", "Em", "F", "G", "Am", "Bdim" };
    for (int i = 0; i < 7; ++i)
        CHECK (MelodySequencer::chordName (t, i) == expected[i]);
    CHECK (MelodySequencer::romanName (t, 0) == "I");
    CHECK (MelodySequencer::romanName (t, 5) == "vi");
    t.mode = 5;             // C minor
    CHECK (MelodySequencer::chordName (t, 0) == "Cm");
    CHECK (MelodySequencer::chordName (t, 2) == "D#");
    CHECK (MelodySequencer::numPositions (t) == 22);   // 3 octaves of 7 steps
}

void testMelodyState()
{
    SuperPatternProcessor proc;
    auto& m = *static_cast<MelodySequencer*> (proc.addDevice (MelodySequencer::typeID));
    m.key = 9; m.mode = 7; m.octave = 1; m.gate = 0.6f; m.swing = 0.3f; m.bendRange = 2; m.glide = 1.5f;
    auto& p = m.patterns[5];
    p.bars = 8; p.ring = 32; p.hits = 11; p.rotate = 3; p.ties = 4; p.tieRotate = 1;
    p.arpNotes = 4; p.arpMode = 2; p.harmony = 1; p.resolution = 2;
    p.chords[6] = 2;
    p.contour[17] = melody::kRest;
    p.contour[18] = 0.42f;

    juce::MemoryBlock mb;
    proc.getStateInformation (mb);
    SuperPatternProcessor other;
    other.setStateInformation (mb.getData(), (int) mb.getSize());
    const auto devices = other.getDevices();
    CHECK (devices.size() == 1);
    auto* m2 = devices.empty() ? nullptr : dynamic_cast<MelodySequencer*> (devices[0]);
    CHECK (m2 != nullptr);
    if (m2 == nullptr) return;

    CHECK (m2->key.load() == 9 && m2->mode.load() == 7 && m2->octave.load() == 1);
    CHECK_NEAR (m2->gate.load(), 0.6, 1e-4);
    CHECK_NEAR (m2->swing.load(), 0.3, 1e-4);
    CHECK (m2->bendRange.load() == 2);
    CHECK_NEAR (m2->glide.load(), 1.5, 1e-4);
    const auto a = m.snapshot (5), b = m2->snapshot (5);
    CHECK (b.bars == 8 && b.ring == 32 && b.hits == 11 && b.rotate == 3 && b.ties == 4 && b.tieRotate == 1);
    CHECK (b.arpNotes == 4 && b.arpMode == 2 && b.harmony == 1 && b.resolution == 2);
    for (int i = 0; i < melody::kMaxBars; ++i) CHECK (a.chords[i] == b.chords[i]);
    CHECK (b.contour[17] < 0.0f);
    for (int i = 0; i < melody::kMaxLoop; ++i)
        CHECK_NEAR (a.contour[i] < 0 ? -1.0f : a.contour[i], b.contour[i] < 0 ? -1.0f : b.contour[i], 0.003);
}

void testMelodyMidiExport()
{
    MelodySequencer m;
    auto& p = m.patterns[0];
    p.bars = 2; p.hits = 4; p.ties = 0;
    flatMelody (m, 0, 0.5f);
    const auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("sp_melody_test.mid");
    m.writeMidiFile (0, 120.0, f);

    juce::MidiFile mf;
    juce::FileInputStream in (f);
    CHECK (in.openedOk() && mf.readFrom (in));
    int ons = 0;
    if (mf.getNumTracks() > 0)
        for (auto* e : *mf.getTrack (0))
            ons += e->message.isNoteOn() ? 1 : 0;
    CHECK (ons == 8);                                     // 4 hits x 2 bars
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
    testSandboxBookmarks();
    testMidiExport();
    testMelodyRhythm();
    testMelodyTonalityAndRange();
    testMelodyTies();
    testMelodyArpeggio();
    testMelodyChordNames();
    testMelodyState();
    testMelodyMidiExport();

    if (failures == 0)
        std::cout << "All SuperPattern engine tests passed.\n";
    else
        std::cerr << failures << " check(s) failed.\n";
    return failures == 0 ? 0 : 1;
}
