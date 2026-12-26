#include "Autosave.h"

#include "Log.h"

namespace
{

constexpr int kCheckEveryMs = 5000;

} // namespace

Autosave::Autosave (PlaybackSession& s, Preferences& p, const juce::File& folder)
    : session (s),
      preferences (p),
      file (folder.getChildFile ("Autosave.tracktionedit"))
{
    startTimer (kCheckEveryMs);
}

void Autosave::timerCallback()
{
    const auto minutes = preferences.getAutosaveMinutes();

    if (minutes > 0 && juce::Time::getCurrentTime() - lastSave >= juce::RelativeTime::minutes (minutes))
        saveNow();
}

void Autosave::saveNow()
{
    auto& edit = session.getEdit();

    // What is being recorded is not part of the Edit yet, so there is no hurry.
    if (edit.getTransport().isRecording() || ! session.isModified() || edit.getTimeOfLastChange() < lastSave)
        return;

    const auto startTime = juce::Time::getMillisecondCounter();
    lastSave = juce::Time::getCurrentTime();

    if (session.writeBackup (file).wasOk())
        logMessage ("Autosaved in " + juce::String (juce::Time::getMillisecondCounter() - startTime) + " ms");
}

void Autosave::discard()
{
    lastSave = juce::Time::getCurrentTime();
    file.deleteFile();
}

void Autosave::setAside()
{
    file.moveFileTo (file.getSiblingFile ("Previous autosave.tracktionedit"));
}
