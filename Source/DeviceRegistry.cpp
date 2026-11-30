#include "Device.h"
#include "DrumSequencer.h"

namespace sp
{
// Register new device types here (and their panel in UI/DeviceUIRegistry.cpp).
const std::vector<DeviceType>& getDeviceTypes()
{
    static const std::vector<DeviceType> types {
        { DrumSequencer::typeID, "Drum Pattern Sequencer", "Pattern",
          [] { return std::make_unique<DrumSequencer>(); } },
    };
    return types;
}

const DeviceType* findDeviceType (const juce::String& id)
{
    for (auto& t : getDeviceTypes())
        if (t.id == id)
            return &t;
    return nullptr;
}
} // namespace sp
