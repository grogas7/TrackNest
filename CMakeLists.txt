cmake_minimum_required(VERSION 3.22)

# These must be set before project(), which is what locks in the toolchain.

# With Ninja, CMake takes the first compiler on PATH, which on Windows is often
# a MinGW gcc that JUCE does not support. Asking for cl makes a missing
# Visual Studio environment fail immediately instead of deep inside the build.
if(CMAKE_HOST_WIN32
        AND NOT DEFINED CMAKE_CXX_COMPILER AND NOT DEFINED ENV{CXX}
        AND NOT DEFINED CMAKE_C_COMPILER AND NOT DEFINED ENV{CC})
    set(CMAKE_C_COMPILER cl)
    set(CMAKE_CXX_COMPILER cl)
endif()

set(CMAKE_OSX_DEPLOYMENT_TARGET "13.0" CACHE STRING "Minimum macOS version")

project(DAW VERSION 0.0.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set_property(GLOBAL PROPERTY USE_FOLDERS YES)

enable_testing()

include(cmake/Dependencies.cmake)

# Placeholders until the product has a name; BUNDLE_ID must be final before any
# signed macOS build ships.
juce_add_gui_app(DAW
    PRODUCT_NAME "DAW"
    COMPANY_NAME "DAW"
    BUNDLE_ID "com.example.daw"
    # macOS terminates an app that opens an input device without this.
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Audio input is used for recording and for measuring latency.")

set(DAW_SOURCES
    src/main.cpp
    src/ActionsPanel.cpp
    src/AudioDeviceSettings.cpp
    src/AudioInputControl.cpp
    src/AudioInputs.cpp
    src/Autosave.cpp
    src/Automation.cpp
    src/AutomationLane.cpp
    src/ChangeTracker.cpp
    src/ChannelStrip.cpp
    src/ClipComponent.cpp
    src/ColourEditor.cpp
    src/DarkLookAndFeel.cpp
    src/DevicePanel.cpp
    src/EditCommands.cpp
    src/EditWatcher.cpp
    src/GlobalRows.cpp
    src/HostBehaviour.cpp
    src/Icons.cpp
    src/KeyboardPanel.cpp
    src/LevelMeter.cpp
    src/MainComponent.cpp
    src/MidiInputs.cpp
    src/MissingAudio.cpp
    src/MixerPanel.cpp
    src/NativeTitleBar.cpp
    src/NoteGrid.cpp
    src/ParameterPanel.cpp
    src/PianoRoll.cpp
    src/ParameterSlider.cpp
    src/PlaybackSession.cpp
    src/PluginAdding.cpp
    src/PluginBrowser.cpp
    src/PluginCatalogue.cpp
    src/PluginChain.cpp
    src/PluginPanel.cpp
    src/PluginScanner.cpp
    src/PluginWindow.cpp
    src/Preferences.cpp
    src/ProjectCommands.cpp
    src/ProjectFile.cpp
    src/Recorder.cpp
    src/Routing.cpp
    src/SendList.cpp
    src/SettingsPage.cpp
    src/SettingsPages.cpp
    src/SettingsPanel.cpp
    src/TestTone.cpp
    src/Theme.cpp
    src/ThemeManager.cpp
    src/TimeGrid.cpp
    src/TimeRuler.cpp
    src/TimelineView.cpp
    src/TopBar.cpp
    src/TrackArea.cpp
    src/TrackColourMenu.cpp
    src/TrackColours.cpp
    src/TrackHeader.cpp
    src/TrackInputs.cpp
    src/TrackStrip.cpp
    src/TransportBar.cpp
    src/Widgets.cpp)

# The tests are part of the debug app, so that JUCE and Tracktion, which take minutes
# to compile, do not have to be built a second time for a test program.
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    list(APPEND DAW_SOURCES
        tests/AppearanceTests.cpp
        tests/AudioRecordingTests.cpp
        tests/AutomationTests.cpp
        tests/EditCommandsTests.cpp
        tests/MidiTests.cpp
        tests/MixerTests.cpp
        tests/ProjectTests.cpp
        tests/RoutingTests.cpp
        tests/TestRunner.cpp
        tests/TimelineMouseTests.cpp)
    target_compile_definitions(DAW PRIVATE DAW_INCLUDE_TESTS=1)
    add_test(NAME UnitTests COMMAND DAW --run-tests)
endif()

target_sources(DAW PRIVATE ${DAW_SOURCES})

target_compile_definitions(DAW PRIVATE
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:DAW,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:DAW,JUCE_VERSION>"
    JUCE_PLUGINHOST_VST3=1
    # Neither is used, and each would add a system dependency.
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

target_link_libraries(DAW PRIVATE
    tracktion::tracktion_engine
    juce::juce_recommended_config_flags
    $<$<PLATFORM_ID:Windows>:dwmapi>)

# Strict warnings go on our files only. JUCE modules compile inside this target,
# so target-wide flags would bury our warnings under Tracktion's.
if(MSVC)
    set(DAW_WARNING_FLAGS /W4)
else()
    set(DAW_WARNING_FLAGS -Wall -Wextra)
endif()
set_source_files_properties(${DAW_SOURCES} PROPERTIES
    COMPILE_OPTIONS "${DAW_WARNING_FLAGS}")
