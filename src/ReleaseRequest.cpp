#include "ReleaseRequest.h"

namespace
{

constexpr int kTimeoutMs = 10000;

// GitHub's answer has about 10 KB, and grows with the notes and the files of the release.
constexpr int kMaxAnswerSize = 1024 * 1024;

} // namespace

ReleaseRequest::ReleaseRequest (const juce::URL& url)
    : address (url),
      stream (url, false)
{
    // GitHub refuses requests that do not say what they come from.
    stream.withExtraHeaders ("User-Agent: " JUCE_APPLICATION_NAME_STRING "/" JUCE_APPLICATION_VERSION_STRING);
    stream.withConnectionTimeout (kTimeoutMs);
}

ReleaseRequest::Answer ReleaseRequest::get()
{
    if (address.isLocalFile())
    {
        const auto file = address.getLocalFile();
        return file.existsAsFile() ? Answer { 200, false, file.loadFileAsString() } : Answer {};
    }

    if (! stream.connect (nullptr))
        return {};

    Answer answer;
    answer.status = stream.getStatusCode();
    answer.isRateLimited = answer.status == 429
                            || (answer.status == 403 && stream.getResponseHeaders()["X-RateLimit-Remaining"] == "0");

    juce::MemoryBlock data;
    stream.readIntoMemoryBlock (data, kMaxAnswerSize);
    answer.body = data.toString();
    return answer;
}
