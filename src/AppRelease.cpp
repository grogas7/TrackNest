#include "AppRelease.h"

namespace
{

constexpr auto kDigits = "0123456789";

int compareParts (const juce::String& a, const juce::String& b)
{
    const auto isNumberA = a.containsOnly (kDigits), isNumberB = b.containsOnly (kDigits);

    if (isNumberA != isNumberB)
        return isNumberA ? -1 : 1;

    if (! isNumberA)
        return a.compare (b);

    // They can have any number of digits, so they may not fit in an integer.
    const auto numberA = a.trimCharactersAtStart ("0"), numberB = b.trimCharactersAtStart ("0");
    return numberA.length() != numberB.length() ? numberA.length() - numberB.length() : numberA.compare (numberB);
}

} // namespace

std::optional<ReleaseVersion> ReleaseVersion::parse (const juce::String& text)
{
    auto rest = text.trim();

    if (rest.startsWithIgnoreCase ("v"))
        rest = rest.substring (1);

    // Which build it was makes no difference to which version it is.
    rest = rest.upToFirstOccurrenceOf ("+", false, false);

    ReleaseVersion version;
    const auto parts = juce::StringArray::fromTokens (rest.upToFirstOccurrenceOf ("-", false, false), ".", {});

    if (parts.isEmpty() || parts.size() > (int) version.numbers.size())
        return {};

    for (int i = 0; i < parts.size(); ++i)
    {
        if (parts[i].isEmpty() || parts[i].length() > 9 || ! parts[i].containsOnly (kDigits))
            return {};

        version.numbers[(size_t) i] = parts[i].getIntValue();
    }

    if (rest.containsChar ('-'))
    {
        version.prerelease = juce::StringArray::fromTokens (rest.fromFirstOccurrenceOf ("-", false, false), ".", {});

        if (version.prerelease.isEmpty())
            return {};

        for (const auto& part : version.prerelease)
            if (part.isEmpty() || ! part.containsOnly ("0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ-"))
                return {};
    }

    return version;
}

int ReleaseVersion::compareTo (const ReleaseVersion& other) const
{
    if (numbers != other.numbers)
        return numbers < other.numbers ? -1 : 1;

    // A finished version comes after everything that led up to it.
    if (prerelease.isEmpty() || other.prerelease.isEmpty())
        return (int) prerelease.isEmpty() - (int) other.prerelease.isEmpty();

    for (int i = 0; i < juce::jmin (prerelease.size(), other.prerelease.size()); ++i)
        if (const auto difference = compareParts (prerelease[i], other.prerelease[i]); difference != 0)
            return difference;

    return prerelease.size() - other.prerelease.size();
}

juce::String ReleaseVersion::toString() const
{
    const auto text = juce::String (numbers[0]) + "." + juce::String (numbers[1]) + "." + juce::String (numbers[2]);
    return prerelease.isEmpty() ? text : text + "-" + prerelease.joinIntoString (".");
}

//==============================================================================
std::optional<AppRelease> AppRelease::parse (const juce::String& json, const juce::String& repository)
{
    juce::var release;

    if (juce::JSON::parse (json, release).failed())
        return {};

    const auto tag = release["tag_name"];
    const auto version = tag.isString() ? ReleaseVersion::parse (tag.toString()) : std::nullopt;

    if (! version.has_value())
        return {};

    return AppRelease { version->toString(), getSafePage (release["html_url"].toString(), repository) };
}

juce::String AppRelease::getSafePage (const juce::String& address, const juce::String& repository)
{
    return address.startsWithIgnoreCase (repository + "/releases/") && ! address.contains ("..") ? address
                                                                                                 : repository + "/releases/latest";
}

bool AppRelease::isNewerThan (const juce::String& otherVersion) const
{
    const auto mine = ReleaseVersion::parse (version), other = ReleaseVersion::parse (otherVersion);
    return mine.has_value() && other.has_value() && mine->compareTo (*other) > 0;
}
