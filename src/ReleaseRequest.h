#pragma once

#include <juce_core/juce_core.h>

/** Asks a web address for something small, once.

    Everything that can go wrong with it gives an answer too, so there is nothing to catch.
*/
class ReleaseRequest final
{
public:
    struct Answer
    {
        /** The server's status, such as 200, or 0 if there was no answer. */
        int status = 0;

        /** The server has had enough requests from this address for now. */
        bool isRateLimited = false;

        juce::String body;
    };

    /** The address may be a file, which is how the app is tried without a server. */
    explicit ReleaseRequest (const juce::URL&);

    /** Waits for the answer, which can take many seconds. Never call it on the message thread. */
    Answer get();

    /** Makes get() return at once, from any thread. */
    void cancel()               { stream.cancel(); }

private:
    const juce::URL address;
    juce::WebInputStream stream;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ReleaseRequest)
};
