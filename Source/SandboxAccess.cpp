#include "SandboxAccess.h"

#if ! JUCE_MAC
namespace sp::sandbox
{
juce::String createBookmark (const juce::File&)      { return {}; }
juce::File   resolveBookmark (const juce::String&)   { return {}; }
}
#endif
