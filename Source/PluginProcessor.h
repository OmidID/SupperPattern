#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include "Device.h"

class SuperPatternProcessor : public juce::AudioProcessor,
                              public juce::MidiInputCallback,
                              private juce::Timer
{
public:
    static constexpr int kMaxDevices = 32;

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
    // Project files (*.superpattern). The host also stores everything with its own project.
    static constexpr const char* projectExtension = ".superpattern";
    bool saveProject (const juce::File&);
    bool loadProject (const juce::File&);
    void newProject();
    juce::File getProjectFile() const;
    juce::StringArray getRecentProjects() const;          // newest first, max 20
    void forgetRecentProject (const juce::File&);
    // Mac App Store sandbox: re-opens access to the recent projects from their saved bookmarks.
    // Call before listing or opening them. Does nothing outside the sandbox.
    void restoreRecentProjectAccess();

    //==========================================================================
    // Rack (message thread)
    sp::Device* addDevice (const juce::String& typeId);   // nullptr when the rack is full
    void removeDevice (sp::Device*);
    void moveDevice (sp::Device*, int direction);         // -1 up, +1 down
    std::vector<sp::Device*> getDevices() const;          // top -> bottom
    juce::String nextDefaultName (const sp::DeviceType&) const;
    std::atomic<int> rackVersion { 0 };                   // bumps when devices are added/removed/moved

    // Global transport
    std::atomic<bool>   playAll     { false };   // Play all / Stop all (internal transport)
    std::atomic<bool>   syncEnabled { true };    // follow MIDI clock / host
    std::atomic<float>  internalBpm { 120.0f };
    std::atomic<double> currentBpm  { 120.0 };
    std::atomic<bool>   transportPlaying { false };
    std::atomic<bool>   clockDriven { false };
    std::atomic<bool>   hostDriven  { false };
    void stopAll();

    // Note preview (audition a note right away, also while stopped)
    std::atomic<bool> previewOnSelect     { true };
    std::atomic<bool> previewOnNoteChange { true };
    void previewNote (int channel, int note, int velocity = 100);

    // Outputs / clock
    std::atomic<bool> virtualOutEnabled { false };
    std::atomic<bool> hostOutEnabled    { false };
    juce::String getVirtualPortName() const { return virtualPortName; }
    bool hasVirtualPort() const { return virtualOut != nullptr; }
    void setOutputDevice (const juce::String& name);     // "" = none
    juce::String getOutputDeviceName() const;
    void setClockInput (const juce::String& name);       // "" = none
    juce::String getClockInputName() const;

    void handleIncomingMidiMessage (juce::MidiInput*, const juce::MidiMessage&) override;

private:
    std::unique_ptr<juce::XmlElement> createStateXml (bool forProjectFile) const;
    void loadStateXml (const juce::XmlElement&, bool fromProjectFile);
    void addRecentProject (const juce::File&);

    mutable juce::CriticalSection projectLock;
    juce::File projectFile;

    void timerCallback() override;   // frees removed devices
    void sendNowToOutputs (const juce::MidiMessage&);

    // Preview notes for the host's MIDI out (filled on the message thread, read in processBlock)
    std::shared_ptr<int> aliveToken = std::make_shared<int> (0);   // guards delayed note-offs
    juce::AbstractFifo previewFifo { 64 };
    std::array<juce::MidiMessage, 64> previewBuffer;

    // Devices: the audio thread only reads `slots`.
    std::array<std::atomic<sp::Device*>, kMaxDevices> slots {};
    mutable juce::CriticalSection rackLock;
    std::vector<std::unique_ptr<sp::Device>> owned;
    std::vector<sp::Device*> order;
    struct Dead { std::unique_ptr<sp::Device> device; juce::uint64 block; double timeMs; };
    std::vector<Dead> graveyard;
    std::atomic<juce::uint64> blockCounter { 0 };

    double sampleRate = 44100.0;
    juce::int64 sampleCounter = 0;
    double transportPpq = 0.0;     // internal transport position
    double freeRunPpq = 0.0;       // always running, for devices started on their own
    bool wasTransportPlaying = false, wasPlayAll = false, wasHostPlaying = false, wasClockRunning = false;
    double lastHostPpq = 0.0, moveStartPpq = 0.0;
    bool lastHostPpqValid = false;
    int movingBlocks = 0;

    std::unique_ptr<juce::MidiOutput> virtualOut;
    juce::String virtualPortName;
    std::unique_ptr<juce::MidiOutput> deviceOut;
    juce::String deviceOutName;
    juce::SpinLock outLock;
    juce::MidiBuffer seqOut;

    std::unique_ptr<juce::MidiInput> clockIn;
    juce::String clockInName;
    mutable juce::CriticalSection clockLock;
    std::atomic<bool>   clkRunning { false };
    std::atomic<bool>   clkStarted { false };
    std::atomic<double> clkPpq { 0.0 };
    std::atomic<double> clkBpm { 120.0 };
    std::atomic<double> clkLastTickMs { 0.0 };
    double clkTickAvgMs = 0.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SuperPatternProcessor)
};
