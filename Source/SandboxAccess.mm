#import <Foundation/Foundation.h>
#include "SandboxAccess.h"

namespace sp::sandbox
{
juce::String createBookmark (const juce::File& file)
{
    @autoreleasepool
    {
        NSURL* url = [NSURL fileURLWithPath: [NSString stringWithUTF8String: file.getFullPathName().toRawUTF8()]];
        NSError* error = nil;
        NSData* data = [url bookmarkDataWithOptions: NSURLBookmarkCreationWithSecurityScope
                     includingResourceValuesForKeys: nil
                                      relativeToURL: nil
                                              error: &error];
        if (data == nil)
            return {};

        return juce::MemoryBlock ([data bytes], (size_t) [data length]).toBase64Encoding();
    }
}

juce::File resolveBookmark (const juce::String& bookmark)
{
    juce::MemoryBlock block;
    if (bookmark.isEmpty() || ! block.fromBase64Encoding (bookmark))
        return {};

    @autoreleasepool
    {
        NSData* data = [NSData dataWithBytes: block.getData() length: block.getSize()];
        BOOL stale = NO;
        NSError* error = nil;
        NSURL* url = [NSURL URLByResolvingBookmarkData: data
                                               options: NSURLBookmarkResolutionWithSecurityScope
                                                      | NSURLBookmarkResolutionWithoutUI
                                         relativeToURL: nil
                                   bookmarkDataIsStale: &stale
                                                 error: &error];
        if (url == nil)
            return {};

        // Access stays open for the session (a handful of recent files at most).
        [url startAccessingSecurityScopedResource];
        return juce::File (juce::String::fromUTF8 ([[url path] UTF8String]));
    }
}
} // namespace sp::sandbox
