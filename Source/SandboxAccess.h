#pragma once
#include <juce_core/juce_core.h>

namespace sp::sandbox
{
    // In the Mac App Store build the app is sandboxed: it may only open files the user picked
    // in this session. A security-scoped bookmark, saved with the recent-project list, lets it
    // open them again after a restart. Outside macOS these do nothing.

    // Bookmark (base64) for a file the user just opened or saved. Empty if not available.
    juce::String createBookmark (const juce::File& file);

    // Resolves a bookmark and keeps access to the file for the rest of the session.
    // Returns the file, or an empty File if the bookmark can't be resolved.
    juce::File resolveBookmark (const juce::String& bookmark);
}
