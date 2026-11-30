#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace pg;

static std::atomic<int> instanceCounter { 0 };

SuperPatternProcessor::SuperPatternProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
    // Sensible defaults (General MIDI drum map) - change them per lane in the UI.
    const int defaultNotes[kLanes] = { 36, 38, 42, 46, 39, 41, 45, 49, 51, 37 };
    for (int l = 0; l < kLanes; ++l)
    {
        lanes[(size_t) l].note    = defaultNotes[l];
        lanes[(size_t) l].channel = 10;
    }

    pending.reserve (1024);

    // Virtual MIDI port (macOS / Linux). Other apps - e.g. MPC Beats - can
    // pick it as a MIDI input and play ANY instrument with this pattern.
    const int n = ++instanceCounter;
    virtualPortName = n == 1 ? "SuperPattern Out" : "SuperPattern Out " + juce::String (n);
    virtualOut = juce::MidiOutput::createNewDevice (virtualPortName);
    if (virtualOut != nullptr)
        virtualOut->startBackgroundThread();

    // Default output: the macOS IAC bus if it is enabled, otherwise our own virtual port.
    for (auto& d : juce::MidiOutput::getAvailableDevices())
        if (d.name.containsIgnoreCase ("IAC"))
        {
            setOutputDevice (d.name);
            break;
        }
    if (getOutputDeviceName().isEmpty())
        virtualOutEnabled = virtualOut != nullptr;

    for (auto& d : juce::MidiInput::getAvailableDevices())
        if (d.name.containsIgnoreCase ("IAC"))
        {
            setClockInput (d.name);
            break;
        }
}

void SuperPatternProcessor::setOutputDevice (const juce::String& name)
{
    std::unique_ptr<juce::MidiOutput> newOut;
    if (name.isNotEmpty())
        for (auto& d : juce::MidiOutput::getAvailableDevices())
            if (d.name == name)
            {
                newOut = juce::MidiOutput::openDevice (d.identifier);
                break;
            }

    if (newOut != nullptr)
        newOut->startBackgroundThread();

    std::unique_ptr<juce::MidiOutput> old;
    {
        const juce::SpinLock::ScopedLockType sl (outLock);
        old = std::move (deviceOut);
        deviceOut = std::move (newOut);
        deviceOutName = name;   // remembered even if the port is offline right now
    }

    if (old != nullptr)
    {
        for (int ch = 1; ch <= 16; ++ch)
            old->sendMessageNow (juce::MidiMessage::allNotesOff (ch));
        old->stopBackgroundThread();
    }
}

void SuperPatternProcessor::setClockInput (const juce::String& name)
{
    std::unique_ptr<juce::MidiInput> newIn;
    if (name.isNotEmpty())
        for (auto& d : juce::MidiInput::getAvailableDevices())
            if (d.name == name)
            {
                newIn = juce::MidiInput::openDevice (d.identifier, this);
                break;
            }

    const juce::ScopedLock sl (clockLock);
    if (clockIn != nullptr)
        clockIn->stop();
    clockIn = std::move (newIn);
    clockInName = name;
    clkRunning = false;
    if (clockIn != nullptr)
        clockIn->start();
}

juce::String SuperPatternProcessor::getClockInputName() const
{
    const juce::ScopedLock sl (clockLock);
    return clockInName;
}

void SuperPatternProcessor::handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage& m)
{
    // Only transport / clock messages are used; notes on this port are ignored.
    if (m.isMidiStart())
    {
        clkPpq = -1.0 / 24.0;   // the first clock after Start is beat 0
        clkStarted = true;
        clkRunning = true;
    }
    else if (m.isMidiContinue())
    {
        clkRunning = true;
    }
    else if (m.isMidiStop())
    {
        clkRunning = false;
    }
    else if (m.isSongPositionPointer())
    {
        clkPpq = m.getSongPositionPointerMidiBeat() / 4.0;   // 16th notes -> quarters
    }
    else if (m.isMidiClock())
    {
        const double now = juce::Time::getMillisecondCounterHiRes();
        const double last = clkLastTickMs.exchange (now);
        const double dt = now - last;
        if (last > 0.0 && dt > 0.5 && dt < 200.0)
        {
            clkTickAvgMs = clkTickAvgMs <= 0.0 ? dt : clkTickAvgMs * 0.9 + dt * 0.1;
            clkBpm = juce::jlimit (20.0, 999.0, 60000.0 / (clkTickAvgMs * 24.0));
        }
        if (clkRunning.load())
            clkPpq = clkPpq.load() + 1.0 / 24.0;
    }
}

juce::String SuperPatternProcessor::getOutputDeviceName() const
{
    const juce::SpinLock::ScopedLockType sl (outLock);
    return deviceOutName;
}

SuperPatternProcessor::~SuperPatternProcessor()
{
    if (virtualOut != nullptr)
    {
        for (int ch = 1; ch <= 16; ++ch)
            virtualOut->sendMessageNow (juce::MidiMessage::allNotesOff (ch));
        virtualOut->stopBackgroundThread();
    }
    setOutputDevice ({});
    setClockInput ({});
}

void SuperPatternProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    pending.clear();
}

//==============================================================================
double SuperPatternProcessor::stepTime (long long k, double stepLen, bool shuffle, float amount)
{
    double t = (double) k * stepLen;
    if (shuffle && (k & 1) != 0)
        t += stepLen * 0.5 * (double) amount;   // swing: delay every 2nd step
    return t;
}

int SuperPatternProcessor::velocityFor (uint8_t level) const
{
    switch (level)
    {
        case Soft:   return velSoft.load();
        case Medium: return velMed.load();
        case Hard:   return velHard.load();
        default:     return 0;
    }
}

void SuperPatternProcessor::schedule (juce::int64 at, const juce::MidiMessage& m)
{
    pending.push_back ({ at, m });
}

void SuperPatternProcessor::generate (int patternIndex, double fromPpq, double toPpq, double blockStartPpq,
                                   double spq, int numSamples, juce::MidiBuffer& out)
{
    auto& p = patterns[(size_t) patternIndex];
    const int length     = juce::jlimit (1, kMaxSteps, p.length.load());
    const double stepLen = kResolutionBeats[juce::jlimit (0, kNumResolutions - 1, p.resolution.load())];
    const bool shuffle   = p.shuffle.load();
    const float amount   = shuffleAmount.load();
    const auto flamSamples = (juce::int64) (flamMs.load() * 0.001 * sampleRate);
    const auto gateSamples = juce::jmax ((juce::int64) 1, (juce::int64) (stepLen * spq * gate.load()));

    // Start one step early: a swung step can be pushed into this range.
    for (long long k = (long long) std::floor (fromPpq / stepLen) - 1;; ++k)
    {
        const double base = (double) k * stepLen;
        if (base >= toPpq)
            break;

        const double t = stepTime (k, stepLen, shuffle, amount);
        if (t < fromPpq || t >= toPpq)
            continue;

        const int stepIdx = (int) (((k % length) + length) % length);
        currentStep = stepIdx;

        if (muted.load())
            continue;

        const int offset = juce::jlimit (0, numSamples - 1, (int) ((t - blockStartPpq) * spq));
        const juce::int64 abs = sampleCounter + offset;

        for (int l = 0; l < kLanes; ++l)
        {
            auto& s = p.steps[(size_t) l][(size_t) stepIdx];
            const uint8_t lvl = s.level.load();
            if (lvl == Off)
                continue;

            const int note = juce::jlimit (0, 127, lanes[(size_t) l].note.load());
            const int ch   = juce::jlimit (1, 16, lanes[(size_t) l].channel.load());
            const int vel  = juce::jlimit (1, 127, velocityFor (lvl));

            if (s.flam.load() && flamSamples > 0)
            {
                // Flam: a lighter grace hit, then the main hit a few ms later.
                const int grace = juce::jlimit (1, 127, (int) (vel * 0.7f));
                out.addEvent (juce::MidiMessage::noteOn (ch, note, (juce::uint8) grace), offset);
                schedule (abs + juce::jmin (flamSamples - 1, gateSamples), juce::MidiMessage::noteOff (ch, note));
                schedule (abs + flamSamples, juce::MidiMessage::noteOn (ch, note, (juce::uint8) vel));
                schedule (abs + flamSamples + gateSamples, juce::MidiMessage::noteOff (ch, note));
            }
            else
            {
                out.addEvent (juce::MidiMessage::noteOn (ch, note, (juce::uint8) vel), offset);
                schedule (abs + gateSamples, juce::MidiMessage::noteOff (ch, note));
            }
        }
    }
}

void SuperPatternProcessor::flushAllNotes (juce::MidiBuffer& out)
{
    for (auto& e : pending)
        if (e.msg.isNoteOff())
            out.addEvent (e.msg, 0);
    pending.clear();
}

void SuperPatternProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();

    const int numSamples = buffer.getNumSamples();
    seqOut.clear();

    // ---- Transport -----------------------------------------------------------
    double bpm = lastBpm, hostPpq = 0.0;
    bool reportedPlaying = false, hasPpq = false;
    int tsNum = 4, tsDen = 4;

    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm())          bpm = *b;
            if (auto q = pos->getPpqPosition())  { hostPpq = *q; hasPpq = true; }
            if (auto ts = pos->getTimeSignature()) { tsNum = ts->numerator; tsDen = ts->denominator; }
            reportedPlaying = pos->getIsPlaying();
        }
    }
    bpm = juce::jlimit (20.0, 999.0, bpm);
    lastBpm = bpm;
    double spq = sampleRate * 60.0 / bpm;
    double blockLenPpq = numSamples / spq;

    // Some hosts (MPC included) don't always report "is playing" to plugins.
    // So a song position that keeps moving also counts as playing.
    const bool moved = hasPpq && lastHostPpqValid && std::abs (hostPpq - lastHostPpq) > 1.0e-7;
    if (moved && movingBlocks == 0)
        moveStartPpq = lastHostPpq;          // where the host started moving
    movingBlocks = moved ? movingBlocks + 1 : 0;
    lastHostPpq = hostPpq;
    lastHostPpqValid = hasPpq;
    const bool hostPlaying = reportedPlaying || movingBlocks >= 2;
    hostTransportReported = reportedPlaying;
    hostPpqReported = hasPpq;
    hostIsPlaying = hostPlaying;

    // MIDI clock (e.g. MPC "Sync Output: MIDI Clock") overrides everything when running.
    const bool clockRunning = clkRunning.load()
                              && juce::Time::getMillisecondCounterHiRes() - clkLastTickMs.load() < 500.0;
    clockDriven = clockRunning;

    bool play = false;
    double startPpq = 0.0;      // start of the range to generate
    double catchUpPpq = -1.0;   // >= 0: also generate from here (late transport detection)

    if (clockRunning)
    {
        const double cbpm = clkBpm.load();
        const double cspq = sampleRate * 60.0 / cbpm;
        // Clock position now = last tick + time since that tick (max one tick).
        const double sinceTick = juce::Time::getMillisecondCounterHiRes() - clkLastTickMs.load();
        const double tickMs = 60000.0 / (cbpm * 24.0);
        const double clockNow = clkPpq.load() + juce::jlimit (0.0, 1.0, sinceTick / tickMs) / 24.0;

        if (clkStarted.exchange (false))
            internalPpq = 0.0;                         // Start = top of the song
        else if (! wasClockRunning)
            internalPpq = juce::jmax (0.0, clockNow);  // Continue
        else
        {
            // follow the clock: small corrections, snap on big jumps
            const double err = clockNow - internalPpq;
            if (std::abs (err) > 0.5) internalPpq += err;
            else                      internalPpq += err * 0.05;
        }
        play = true;
        spq = cspq;
        blockLenPpq = numSamples / cspq;
        startPpq = juce::jmax (0.0, internalPpq);
        internalPpq += blockLenPpq;
        lastBpm = cbpm;
    }
    else if (hostPlaying && hasPpq)
    {
        play = true;
        startPpq = hostPpq;
        // Detected late (host didn't say it was playing): catch up the steps we missed.
        if (! reportedPlaying && ! wasHostPlaying && moveStartPpq < hostPpq && hostPpq - moveStartPpq < 1.0)
            catchUpPpq = moveStartPpq;
        internalPpq = hostPpq + blockLenPpq;
    }
    else if (hostPlaying)
    {
        // Playing, but the host gives no song position: use our own clock.
        if (! wasHostPlaying)
            internalPpq = 0.0;
        play = true;
        startPpq = internalPpq;
        internalPpq += blockLenPpq;
    }
    else if (running.load())
    {
        if (wasHostPlaying || ! wasPlaying)
            internalPpq = 0.0;               // restart in sync
        play = true;
        startPpq = internalPpq;
        internalPpq += blockLenPpq;
    }

    wasHostPlaying = hostPlaying;
    wasClockRunning = clockRunning;
    play = play && enabled.load();

    if (! play)
    {
        if (wasPlaying)
            flushAllNotes (seqOut);
        currentStep = -1;
        // Pattern changes apply immediately when stopped.
        const int pp = pendingPattern.exchange (-1);
        if (pp >= 0) selectedPattern = pp;
    }
    else
    {
        const double endPpq = startPpq + blockLenPpq;
        if (catchUpPpq >= 0.0)
            generate (selectedPattern, catchUpPpq, startPpq, startPpq, spq, numSamples, seqOut);   // late notes land at offset 0
        const int pp = pendingPattern.load();

        if (! wasPlaying && pp >= 0)
        {
            selectedPattern = pp;
            pendingPattern = -1;
            generate (selectedPattern, startPpq, endPpq, startPpq, spq, numSamples, seqOut);
        }
        else if (pp >= 0)
        {
            // Switch pattern on the next downbeat (bar line).
            const double barLen = tsNum * 4.0 / juce::jmax (1, tsDen);
            const double nextBar = std::ceil (startPpq / barLen - 1.0e-9) * barLen;
            if (nextBar < endPpq)
            {
                generate (selectedPattern, startPpq, nextBar, startPpq, spq, numSamples, seqOut);
                selectedPattern = pp;
                pendingPattern = -1;
                generate (pp, nextBar, endPpq, startPpq, spq, numSamples, seqOut);
            }
            else
            {
                generate (selectedPattern, startPpq, endPpq, startPpq, spq, numSamples, seqOut);
            }
        }
        else
        {
            generate (selectedPattern, startPpq, endPpq, startPpq, spq, numSamples, seqOut);
        }
    }

    wasPlaying = play;
    isPlaying = play;

    // ---- Due scheduled events (note-offs, flam hits) ------------------------
    const juce::int64 blockEnd = sampleCounter + numSamples;
    for (size_t i = 0; i < pending.size();)
    {
        if (pending[i].at < blockEnd)
        {
            const int off = (int) juce::jlimit ((juce::int64) 0, (juce::int64) numSamples - 1, pending[i].at - sampleCounter);
            seqOut.addEvent (pending[i].msg, off);
            pending[i] = pending.back();
            pending.pop_back();
        }
        else
        {
            ++i;
        }
    }
    sampleCounter = blockEnd;

    // ---- Outputs ------------------------------------------------------------
    if (! seqOut.isEmpty())
    {
        const double now = juce::Time::getMillisecondCounterHiRes();

        if (virtualOut != nullptr && virtualOutEnabled.load())
            virtualOut->sendBlockOfMessages (seqOut, now, sampleRate);

        const juce::SpinLock::ScopedTryLockType tl (outLock);
        if (tl.isLocked() && deviceOut != nullptr)
            deviceOut->sendBlockOfMessages (seqOut, now, sampleRate);
    }

    if (hostOutEnabled.load())
        midi.addEvents (seqOut, 0, numSamples, 0);   // plugin MIDI out to the host
}

//==============================================================================
void SuperPatternProcessor::requestPattern (int index)
{
    index = juce::jlimit (0, kPatterns - 1, index);
    if (isPlaying.load())
        pendingPattern = index;
    else
        selectedPattern = index;
}

PatternData SuperPatternProcessor::snapshot (int p) const
{
    PatternData d;
    auto& src = patterns[(size_t) p];
    for (int l = 0; l < kLanes; ++l)
        for (int s = 0; s < kMaxSteps; ++s)
        {
            d.level[l][s] = src.steps[(size_t) l][(size_t) s].level.load();
            d.flam [l][s] = src.steps[(size_t) l][(size_t) s].flam.load();
        }
    d.length = src.length.load();
    d.resolution = src.resolution.load();
    d.shuffle = src.shuffle.load();
    return d;
}

void SuperPatternProcessor::restore (int p, const PatternData& d)
{
    auto& dst = patterns[(size_t) p];
    for (int l = 0; l < kLanes; ++l)
        for (int s = 0; s < kMaxSteps; ++s)
        {
            dst.steps[(size_t) l][(size_t) s].level = d.level[l][s];
            dst.steps[(size_t) l][(size_t) s].flam  = d.flam[l][s];
        }
    dst.length = d.length;
    dst.resolution = d.resolution;
    dst.shuffle = d.shuffle;
}

void SuperPatternProcessor::clearPattern (int p)
{
    PatternData d;
    d.length = patterns[(size_t) p].length.load();
    d.resolution = patterns[(size_t) p].resolution.load();
    restore (p, d);
}

void SuperPatternProcessor::copyPattern (int p)  { clipboard = snapshot (p); clipboardValid = true; }
void SuperPatternProcessor::pastePattern (int p) { if (clipboardValid) restore (p, clipboard); }

void SuperPatternProcessor::shiftPattern (int p, int direction, int lane)
{
    auto d = snapshot (p);
    auto out = d;
    const int len = juce::jlimit (1, kMaxSteps, d.length);
    for (int l = 0; l < kLanes; ++l)
    {
        if (lane >= 0 && l != lane) continue;
        for (int s = 0; s < len; ++s)
        {
            const int to = ((s + direction) % len + len) % len;
            out.level[l][to] = d.level[l][s];
            out.flam [l][to] = d.flam [l][s];
        }
    }
    restore (p, out);
}

void SuperPatternProcessor::randomize (int p, int lane)
{
    auto d = snapshot (p);
    auto& rng = juce::Random::getSystemRandom();
    const int len = juce::jlimit (1, kMaxSteps, d.length);
    for (int l = 0; l < kLanes; ++l)
    {
        if (lane >= 0 && l != lane) continue;
        const float density = 0.15f + rng.nextFloat() * 0.3f;
        for (int s = 0; s < len; ++s)
        {
            d.level[l][s] = rng.nextFloat() < density ? (uint8_t) (1 + rng.nextInt (3)) : (uint8_t) Off;
            d.flam [l][s] = d.level[l][s] != Off && rng.nextFloat() < 0.05f;
        }
    }
    restore (p, d);
}

void SuperPatternProcessor::alter (int p, int lane)
{
    // Keeps the same notes but moves them around (like a reshuffle of the hits).
    auto d = snapshot (p);
    auto& rng = juce::Random::getSystemRandom();
    const int len = juce::jlimit (1, kMaxSteps, d.length);
    for (int l = 0; l < kLanes; ++l)
    {
        if (lane >= 0 && l != lane) continue;
        for (int s = len - 1; s > 0; --s)
        {
            const int j = rng.nextInt (s + 1);
            std::swap (d.level[l][s], d.level[l][j]);
            std::swap (d.flam [l][s], d.flam [l][j]);
        }
    }
    restore (p, d);
}

juce::File SuperPatternProcessor::writePatternMidiFile (int p, const juce::File& file)
{
    constexpr int ppq = 960;
    const auto d = snapshot (p);
    const double stepLen = kResolutionBeats[juce::jlimit (0, kNumResolutions - 1, d.resolution)];
    const double flamQ = flamMs.load() * 0.001 * lastBpm / 60.0;

    juce::MidiMessageSequence seq;
    seq.addEvent (juce::MidiMessage::tempoMetaEvent ((int) (60000000.0 / lastBpm)), 0);

    for (int s = 0; s < d.length; ++s)
    {
        const double t = stepTime (s, stepLen, d.shuffle, shuffleAmount.load());
        for (int l = 0; l < kLanes; ++l)
        {
            if (d.level[l][s] == Off) continue;
            const int note = lanes[(size_t) l].note.load();
            const int ch   = lanes[(size_t) l].channel.load();
            const int vel  = juce::jlimit (1, 127, velocityFor (d.level[l][s]));
            const double len = stepLen * gate.load();
            double start = t;
            if (d.flam[l][s])
            {
                seq.addEvent (juce::MidiMessage::noteOn (ch, note, (juce::uint8) juce::jlimit (1, 127, (int) (vel * 0.7f))), start * ppq);
                seq.addEvent (juce::MidiMessage::noteOff (ch, note), (start + juce::jmin (flamQ * 0.9, len)) * ppq);
                start += flamQ;
            }
            seq.addEvent (juce::MidiMessage::noteOn (ch, note, (juce::uint8) vel), start * ppq);
            seq.addEvent (juce::MidiMessage::noteOff (ch, note), (start + len) * ppq);
        }
    }
    seq.addEvent (juce::MidiMessage::endOfTrack(), d.length * stepLen * ppq);
    seq.sort();
    seq.updateMatchedPairs();

    juce::MidiFile mf;
    mf.setTicksPerQuarterNote (ppq);
    mf.addTrack (seq);

    file.deleteFile();
    juce::FileOutputStream os (file);
    if (os.openedOk())
        mf.writeTo (os);
    return file;
}

//==============================================================================
void SuperPatternProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    juce::XmlElement root ("SuperPattern");
    root.setAttribute ("version", 1);
    root.setAttribute ("selected", selectedPattern.load());
    root.setAttribute ("enabled", enabled.load());
    root.setAttribute ("muted", muted.load());
    root.setAttribute ("shuffleAmount", (double) shuffleAmount.load());
    root.setAttribute ("flamMs", (double) flamMs.load());
    root.setAttribute ("gate", (double) gate.load());
    root.setAttribute ("velSoft", velSoft.load());
    root.setAttribute ("velMed", velMed.load());
    root.setAttribute ("velHard", velHard.load());
    root.setAttribute ("virtualOut", virtualOutEnabled.load());
    root.setAttribute ("hostOut", hostOutEnabled.load());
    root.setAttribute ("outDevice", getOutputDeviceName());

    for (int l = 0; l < kLanes; ++l)
    {
        auto* e = root.createNewChildElement ("Lane");
        e->setAttribute ("note", lanes[(size_t) l].note.load());
        e->setAttribute ("channel", lanes[(size_t) l].channel.load());
    }

    for (int p = 0; p < kPatterns; ++p)
    {
        const auto d = snapshot (p);
        auto* e = root.createNewChildElement ("Pattern");
        e->setAttribute ("length", d.length);
        e->setAttribute ("resolution", d.resolution);
        e->setAttribute ("shuffle", d.shuffle);
        for (int l = 0; l < kLanes; ++l)
        {
            juce::String lv, fl;
            for (int s = 0; s < kMaxSteps; ++s)
            {
                lv << juce::String::charToString ((juce::juce_wchar) ('0' + d.level[l][s]));
                fl << (d.flam[l][s] ? "1" : "0");
            }
            e->setAttribute ("l" + juce::String (l), lv);
            e->setAttribute ("f" + juce::String (l), fl);
        }
    }
    copyXmlToBinary (root, dest);
}

void SuperPatternProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("SuperPattern"))
        return;

    selectedPattern   = juce::jlimit (0, kPatterns - 1, xml->getIntAttribute ("selected", 0));
    enabled           = xml->getBoolAttribute ("enabled", true);
    muted             = xml->getBoolAttribute ("muted", false);
    shuffleAmount     = (float) xml->getDoubleAttribute ("shuffleAmount", 0.5);
    flamMs            = (float) xml->getDoubleAttribute ("flamMs", 20.0);
    gate              = (float) xml->getDoubleAttribute ("gate", 0.5);
    velSoft           = xml->getIntAttribute ("velSoft", 45);
    velMed            = xml->getIntAttribute ("velMed", 90);
    velHard           = xml->getIntAttribute ("velHard", 127);
    virtualOutEnabled = xml->getBoolAttribute ("virtualOut", false);
    hostOutEnabled    = xml->getBoolAttribute ("hostOut", false);
    setOutputDevice (xml->getStringAttribute ("outDevice"));

    int l = 0;
    for (auto* e : xml->getChildWithTagNameIterator ("Lane"))
    {
        if (l >= kLanes) break;
        lanes[(size_t) l].note    = juce::jlimit (0, 127, e->getIntAttribute ("note", 36));
        lanes[(size_t) l].channel = juce::jlimit (1, 16, e->getIntAttribute ("channel", 10));
        ++l;
    }

    int p = 0;
    for (auto* e : xml->getChildWithTagNameIterator ("Pattern"))
    {
        if (p >= kPatterns) break;
        PatternData d;
        d.length     = juce::jlimit (1, kMaxSteps, e->getIntAttribute ("length", 16));
        d.resolution = juce::jlimit (0, kNumResolutions - 1, e->getIntAttribute ("resolution", kDefaultResolution));
        d.shuffle    = e->getBoolAttribute ("shuffle", false);
        for (int ln = 0; ln < kLanes; ++ln)
        {
            const auto lv = e->getStringAttribute ("l" + juce::String (ln));
            const auto fl = e->getStringAttribute ("f" + juce::String (ln));
            for (int s = 0; s < kMaxSteps; ++s)
            {
                if (s < lv.length()) d.level[ln][s] = (uint8_t) juce::jlimit (0, 3, (int) (lv[s] - '0'));
                if (s < fl.length()) d.flam [ln][s] = fl[s] == '1';
            }
        }
        restore (p, d);
        ++p;
    }
}

juce::AudioProcessorEditor* SuperPatternProcessor::createEditor()
{
    return new SuperPatternEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new SuperPatternProcessor();
}
