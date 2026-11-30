#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include "Pattern.h"

class SuperPatternProcessor : public juce::AudioProcessor,
                              public juce::MidiInputCallback
{
public:
    SuperPatternProcessor();
    ~SuperPatternProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override { return true; }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "SuperPattern"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    //==========================================================================
    // Shared state (read by audio thread, written by UI)
    std::array<pg::Pattern, pg::kPatterns> patterns;
    std::array<pg::Lane, pg::kLanes> lanes;

    std::atomic<int>   selectedPattern { 0 };
    std::atomic<int>   pendingPattern  { -1 };
    std::atomic<bool>  enabled  { true };
    std::atomic<bool>  muted    { false };   // "Pattern" on/off
    std::atomic<bool>  running  { false };   // Run button (free-running clock)
    std::atomic<float> shuffleAmount { 0.5f };  // 0..1 (global)
    std::atomic<float> flamMs        { 20.0f }; // global
    std::atomic<float> gate          { 0.5f };  // note length as fraction of a step
    std::atomic<int>   velSoft { 45 }, velMed { 90 }, velHard { 127 };
    std::atomic<bool>  virtualOutEnabled { false };
    std::atomic<bool>  hostOutEnabled    { false };  // plugin MIDI out to the host

    // For the UI
    std::atomic<int>   currentStep { -1 };
    std::atomic<bool>  isPlaying   { false };
    std::atomic<bool>  hostIsPlaying { false };
    std::atomic<bool>  hostTransportReported { false };
    std::atomic<bool>  hostPpqReported { false };
    std::atomic<bool>  clockDriven { false };     // currently following MIDI clock

    //==========================================================================
    void requestPattern (int index);
    void clearPattern (int p);
    void copyPattern (int p);
    void pastePattern (int p);
    bool hasClipboard() const { return clipboardValid; }
    void shiftPattern (int p, int direction, int lane = -1);   // lane -1 = all lanes
    void randomize (int p, int lane = -1);
    void alter (int p, int lane = -1);
    juce::File writePatternMidiFile (int p, const juce::File& file);
    juce::String getVirtualPortName() const { return virtualPortName; }
    bool hasVirtualPort() const { return virtualOut != nullptr; }

    // Send the pattern to an existing MIDI port (e.g. "IAC Driver Bus 1"). "" = none.
    void setOutputDevice (const juce::String& name);

    // Follow MIDI clock (Start / Stop / Continue / Song Position / Clock) from this port. "" = none.
    void setClockInput (const juce::String& name);
    juce::String getClockInputName() const;
    juce::String getOutputDeviceName() const;

    pg::PatternData snapshot (int p) const;
    void restore (int p, const pg::PatternData& d);

private:
    struct Scheduled { juce::int64 at; juce::MidiMessage msg; };

    void generate (int patternIndex, double fromPpq, double toPpq, double blockStartPpq,
                   double samplesPerQuarter, int numSamples, juce::MidiBuffer& out);
    void schedule (juce::int64 at, const juce::MidiMessage& m);
    void flushAllNotes (juce::MidiBuffer& out);
    int  velocityFor (uint8_t level) const;
    static double stepTime (long long k, double stepLen, bool shuffle, float amount);

    double sampleRate = 44100.0;
    juce::int64 sampleCounter = 0;
    double internalPpq = 0.0;
    bool wasHostPlaying = false, wasPlaying = false;
    double lastHostPpq = 0.0;
    bool lastHostPpqValid = false;
    int movingBlocks = 0;
    double moveStartPpq = 0.0;
    double lastBpm = 120.0;
    std::vector<Scheduled> pending;

    std::unique_ptr<juce::MidiOutput> virtualOut;
    juce::String virtualPortName;
    std::unique_ptr<juce::MidiOutput> deviceOut;
    juce::String deviceOutName;
    juce::SpinLock outLock;

    // MIDI clock input
    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;
    std::unique_ptr<juce::MidiInput> clockIn;
    juce::String clockInName;
    mutable juce::CriticalSection clockLock;
    std::atomic<bool>   clkRunning { false };
    std::atomic<bool>   clkStarted { false };   // set by Start, consumed by audio thread
    std::atomic<double> clkPpq { 0.0 };
    std::atomic<double> clkBpm { 120.0 };
    std::atomic<double> clkLastTickMs { 0.0 };
    double clkTickAvgMs = 0.0;
    bool   wasClockRunning = false;
    juce::MidiBuffer seqOut;

    pg::PatternData clipboard;
    bool clipboardValid = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SuperPatternProcessor)
};
