#pragma once

#include <juce_core/juce_core.h>

#include <array>
#include <optional>

/** A version as semver.org defines it, such as 0.1.10 or 1.0.0-beta.2. */
struct ReleaseVersion
{
    std::array<int, 3> numbers {};

    /** What comes after the hyphen, in parts. Empty for a finished version. */
    juce::StringArray prerelease;

    /** Takes tags as well, which start with a "v". Nothing if it is not a version. */
    static std::optional<ReleaseVersion> parse (const juce::String&);

    /** Below zero if the other one is newer, above if it is older, and 0 if they are the same. */
    int compareTo (const ReleaseVersion& other) const;

    juce::String toString() const;
};

/** A version of the app that can be downloaded. */
struct AppRelease
{
    /** Without the "v". */
    juce::String version;

    /** Where people download it. Always one of the repository's own pages of releases. */
    juce::String page;

    /** Reads GitHub's description of a release. Nothing if it is not one.
        @param repository  its address, such as https://github.com/someone/something
    */
    static std::optional<AppRelease> parse (const juce::String& json, const juce::String& repository);

    /** The address if it is one of the repository's releases, or else the page with the latest.
        This is opened in the browser, and what comes from the network has no say in where that goes.
    */
    static juce::String getSafePage (const juce::String& address, const juce::String& repository);

    bool isNewerThan (const juce::String& otherVersion) const;
};
