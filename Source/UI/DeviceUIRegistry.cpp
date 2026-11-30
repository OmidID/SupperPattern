#include "DeviceComponent.h"
#include "DrumSequencerUI.h"

namespace sp::ui
{
// Register the panel of each device type here (engine side: DeviceRegistry.cpp).
std::unique_ptr<DeviceBody> createBodyFor (SuperPatternProcessor& proc, Device& device)
{
    if (auto* drum = dynamic_cast<DrumSequencer*> (&device))
        return std::make_unique<DrumSequencerBody> (proc, *drum);

    return nullptr;
}
} // namespace sp::ui
