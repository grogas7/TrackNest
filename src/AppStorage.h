#pragma once

#include <tracktion_engine/tracktion_engine.h>

/** Has Tracktion keep its settings and temporary files in the app's own folder. */
class AppStorage final : public tracktion::PropertyStorage
{
public:
    explicit AppStorage (juce::File f)
        : PropertyStorage (JUCE_APPLICATION_NAME_STRING),
          folder (std::move (f))
    {
        folder.createDirectory();
    }

    juce::File getAppCacheFolder() override             { return folder; }
    juce::File getAppPrefsFolder() override             { return folder; }

    /** Goes into every project file. */
    juce::String getApplicationVersion() override       { return JUCE_APPLICATION_VERSION_STRING; }

private:
    const juce::File folder;
};
