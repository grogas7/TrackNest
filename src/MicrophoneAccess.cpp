#include "MicrophoneAccess.h"

juce::String microphoneAccess::describe (const juce::String& forTheComputer, const juce::String& forTheUser, const juce::String& forDesktopApps)
{
    const auto isDenied = [] (const juce::String& value) { return value.equalsIgnoreCase ("Deny"); };

    const auto setting = isDenied (forTheComputer) ? "Microphone access"
                       : isDenied (forTheUser)     ? "Let apps access your microphone"
                       : isDenied (forDesktopApps) ? "Let desktop apps access your microphone"
                                                   : nullptr;

    if (setting == nullptr)
        return {};

    return "Windows is not letting " JUCE_APPLICATION_NAME_STRING " hear any audio input, so a recording would be silent.\n\n"
           "Switch on \"" + juce::String (setting) + "\" in Windows' Settings > Privacy & security > Microphone. "
           "This goes for every input, not only for microphones.";
}

juce::String microphoneAccess::findProblem()
{
   #if JUCE_WINDOWS
    const juce::String path ("\\Software\\Microsoft\\Windows\\CurrentVersion\\CapabilityAccessManager\\ConsentStore\\microphone\\");

    return describe (juce::WindowsRegistry::getValue ("HKEY_LOCAL_MACHINE" + path + "Value"),
                     juce::WindowsRegistry::getValue ("HKEY_CURRENT_USER" + path + "Value"),
                     juce::WindowsRegistry::getValue ("HKEY_CURRENT_USER" + path + "NonPackaged\\Value"));
   #else
    return {};
   #endif
}

void microphoneAccess::openSettings()
{
   #if JUCE_WINDOWS
    juce::Process::openDocument ("ms-settings:privacy-microphone", {});
   #endif
}
