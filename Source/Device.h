#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>

namespace sp
{
//==============================================================================
/** Timing info handed to a device for one audio block. All positions in quarter notes. */
struct Block
{
    double fromPpq = 0.0;        // range to render: [fromPpq, toPpq)
    double toPpq = 0.0;
    double blockStartPpq = 0.0;  // position of sample 0 of this block
    double samplesPerQuarter = 0.0;
    double bpm = 120.0;
    bool   justStarted = false;  // first block after the device started playing
    int    numSamples = 0;
    int    tsNum = 4, tsDen = 4;
    juce::int64 sampleCounter = 0; // absolute sample position of sample 0

    int offsetFor (double ppq) const
    {
        return juce::jlimit (0, numSamples - 1, (int) ((ppq - blockStartPpq) * samplesPerQuarter));
    }
};

//==============================================================================
/**
    Base class for everything that lives in the rack.

    A new device type:
      1. subclass Device (audio/engine side) and implement render(), save/load,
      2. subclass sp::ui::DeviceBody for its panel (see UI/DeviceComponent.h),
      3. register both in DeviceRegistry.cpp.
*/
class Device
{
public:
    explicit Device (juce::String typeIdentifier) : typeId (std::move (typeIdentifier)) {}
    virtual ~Device() = default;

    const juce::String typeId;

    // ---- shared by every device (thread-safe) --------------------------------
    std::atomic<int>  channel   { 10 };
    std::atomic<bool> bypass    { false };   // completely off
    std::atomic<bool> running   { false };   // run on its own while the transport is stopped
    std::atomic<bool> isPlaying { false };   // for the UI

    // ---- message thread only -------------------------------------------------
    juce::String name;
    bool collapsed = false;

    // ---- audio thread ----------------------------------------------------------
    virtual void prepare (double sr)
    {
        sampleRate = sr;
        pending.clear();
        pending.reserve (1024);
    }

    /** Produce MIDI for block.fromPpq .. block.toPpq. Called only while playing. */
    virtual void render (const Block& block, juce::MidiBuffer& out) = 0;

    /** Called once when the device stops playing. Default: send pending note-offs. */
    virtual void stopped (juce::MidiBuffer& out) { flushNoteOffs (out); }

    /** Emit scheduled events that fall in this block. */
    void processDue (juce::int64 blockStart, int numSamples, juce::MidiBuffer& out)
    {
        const auto blockEnd = blockStart + numSamples;
        for (size_t i = 0; i < pending.size();)
        {
            if (pending[i].at < blockEnd)
            {
                out.addEvent (pending[i].msg, (int) juce::jlimit ((juce::int64) 0, (juce::int64) numSamples - 1, pending[i].at - blockStart));
                pending[i] = pending.back();
                pending.pop_back();
            }
            else ++i;
        }
    }

    // Transport bookkeeping, owned by the processor.
    bool   wasPlaying = false;
    bool   wasSoloRunning = false;
    double runOrigin = 0.0;

    // ---- state ---------------------------------------------------------------
    virtual void saveState (juce::XmlElement& e) const
    {
        e.setAttribute ("type", typeId);
        e.setAttribute ("name", name);
        e.setAttribute ("channel", channel.load());
        e.setAttribute ("bypass", bypass.load());
        e.setAttribute ("collapsed", collapsed);
    }

    virtual void loadState (const juce::XmlElement& e)
    {
        name      = e.getStringAttribute ("name", name);
        channel   = juce::jlimit (1, 16, e.getIntAttribute ("channel", channel.load()));
        bypass    = e.getBoolAttribute ("bypass", false);
        collapsed = e.getBoolAttribute ("collapsed", false);
    }

protected:
    void schedule (juce::int64 at, const juce::MidiMessage& m) { pending.push_back ({ at, m }); }

    void flushNoteOffs (juce::MidiBuffer& out)
    {
        for (auto& e : pending)
            if (e.msg.isNoteOff())
                out.addEvent (e.msg, 0);
        pending.clear();
    }

    double sampleRate = 44100.0;

private:
    struct Scheduled { juce::int64 at; juce::MidiMessage msg; };
    std::vector<Scheduled> pending;
};

//==============================================================================
/** All device types the rack can create. */
struct DeviceType
{
    juce::String id;           // stored in the project, never change it
    juce::String displayName;  // shown in the Add menu
    juce::String defaultName;  // new devices are called "<defaultName> N"
    std::function<std::unique_ptr<Device>()> create;
};

const std::vector<DeviceType>& getDeviceTypes();
const DeviceType* findDeviceType (const juce::String& id);
} // namespace sp
