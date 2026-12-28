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

project(TrackNest VERSION 0.1.4 LANGUAGES C CXX)

# The About page, the details of the .exe and the installer take these from here. The GPL
# family of licences wants every copy to say whose it is and where its source code is.
set(TRACKNEST_COPYRIGHT "Copyright (C) 2026 TrackNest contributors")
set(TRACKNEST_SOURCE_URL "https://github.com/grogas7/TrackNest")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Visual C++'s runtime goes into the .exe. Windows does not come with it, and a program under
# the GPL cannot have Microsoft's DLLs beside it, as there is no source code for them.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set_property(GLOBAL PROPERTY USE_FOLDERS YES)

enable_testing()

include(cmake/Dependencies.cmake)

# The bundle ID can still change, but must be final before any signed macOS build ships.
juce_add_gui_app(TrackNest
    PRODUCT_NAME "TrackNest"
    COMPANY_NAME "TrackNest"
    COMPANY_COPYRIGHT "${TRACKNEST_COPYRIGHT}"
    COMPANY_WEBSITE "${TRACKNEST_SOURCE_URL}"
    BUNDLE_ID "com.tracknest.app"
    # JUCE draws every size of the .ico and .icns from this, so no PNG has to be kept.
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/logo.svg"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/assets/logo.svg"
    # macOS terminates an app that opens an input device without this.
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Audio input is used for recording and for measuring latency.")

# JUCE makes the icon while configuring, and does not tell the build that the Windows
# resource contains it. Without these, a new logo would not reach the app until a clean build.
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS assets/logo.svg)
if(WIN32)
    set(TRACKNEST_GENERATED "${CMAKE_CURRENT_BINARY_DIR}/TrackNest_artefacts/JuceLibraryCode")
    set_source_files_properties("${TRACKNEST_GENERATED}/TrackNest_resources.rc" PROPERTIES
        OBJECT_DEPENDS "${TRACKNEST_GENERATED}/icon.ico")

    # The same goes for the version and the copyright in the details of the .exe, which is
    # where the installer gets them from.
    add_custom_command(OUTPUT "${TRACKNEST_GENERATED}/TrackNest_resources.rc" APPEND
        DEPENDS "${TRACKNEST_GENERATED}/Info.txt")
endif()

# The logo again, for the app to draw while it runs.
juce_add_binary_data(TrackNestAssets
    HEADER_NAME "TrackNestAssets.h"
    NAMESPACE TrackNestAssets
    SOURCES assets/logo.svg)

set(TRACKNEST_SOURCES
    src/main.cpp
    src/AboutPanel.cpp
    src/ActionsPanel.cpp
    src/AppLogo.cpp
    src/AppRelease.cpp
    src/AudioDeviceSettings.cpp
    src/AudioInputControl.cpp
    src/AudioInputs.cpp
    src/Autosave.cpp
    src/Automation.cpp
    src/AutomationLane.cpp
    src/AutomationMenu.cpp
    src/BusyNotice.cpp
    src/ChangeTracker.cpp
    src/ChannelStrip.cpp
    src/ClipComponent.cpp
    src/ClipOverlap.cpp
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
    src/MicrophoneAccess.cpp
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
    src/PluginInput.cpp
    src/PluginPanel.cpp
    src/PluginScanner.cpp
    src/PluginWindow.cpp
    src/Preferences.cpp
    src/ProjectCommands.cpp
    src/ProjectFile.cpp
    src/Recorder.cpp
    src/ReleaseRequest.cpp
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
    src/UnusedRecordings.cpp
    src/UpdateChecker.cpp
    src/UpdateNotice.cpp
    src/Widgets.cpp)

# The tests are part of the debug app, so that JUCE and Tracktion, which take minutes
# to compile, do not have to be built a second time for a test program.
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    list(APPEND TRACKNEST_SOURCES
        tests/AppearanceTests.cpp
        tests/AudioDeviceTests.cpp
        tests/AudioRecordingTests.cpp
        tests/AutomationTests.cpp
        tests/EditCommandsTests.cpp
        tests/EditingTests.cpp
        tests/MidiTests.cpp
        tests/MixerTests.cpp
        tests/MixingTests.cpp
        tests/PluginProjectTests.cpp
        tests/ProjectTests.cpp
        tests/RoutingTests.cpp
        tests/StressProject.cpp
        tests/StressTests.cpp
        tests/TestRunner.cpp
        tests/TimelineMouseTests.cpp
        tests/TimelineScrollTests.cpp
        tests/UpdateTests.cpp)
    target_compile_definitions(TrackNest PRIVATE TRACKNEST_INCLUDE_TESTS=1)
    add_test(NAME UnitTests COMMAND TrackNest --run-tests)
endif()

target_sources(TrackNest PRIVATE ${TRACKNEST_SOURCES})

target_compile_definitions(TrackNest PRIVATE
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:TrackNest,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:TrackNest,JUCE_VERSION>"
    JUCE_PLUGINHOST_VST3=1
    # Nothing else is needed for it: JUCE comes with the few headers of Steinberg's ASIO SDK that it
    # uses. They can be used under the GPL, version 3, which TrackNest's licence allows.
    $<$<PLATFORM_ID:Windows>:JUCE_ASIO=1>
    # Neither is used, and each would add a system dependency.
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0)

set_source_files_properties(src/AboutPanel.cpp src/UpdateChecker.cpp PROPERTIES COMPILE_DEFINITIONS
    "TRACKNEST_COPYRIGHT=\"${TRACKNEST_COPYRIGHT}\";TRACKNEST_SOURCE_URL=\"${TRACKNEST_SOURCE_URL}\"")

target_link_libraries(TrackNest PRIVATE
    TrackNestAssets
    tracktion::tracktion_engine
    juce::juce_recommended_config_flags
    $<$<PLATFORM_ID:Windows>:dwmapi>)

# Strict warnings go on our files only. JUCE modules compile inside this target,
# so target-wide flags would bury our warnings under Tracktion's.
if(MSVC)
    set(TRACKNEST_WARNING_FLAGS /W4)
else()
    set(TRACKNEST_WARNING_FLAGS -Wall -Wextra)
endif()
set_source_files_properties(${TRACKNEST_SOURCES} PROPERTIES
    COMPILE_OPTIONS "${TRACKNEST_WARNING_FLAGS}")

# What a release contains. The licences ask for their texts to go along with the app.
# docs/RELEASING.md explains how to make one.
if(APPLE)
    install(DIRECTORY $<TARGET_BUNDLE_DIR:TrackNest> DESTINATION . USE_SOURCE_PERMISSIONS COMPONENT TrackNest)
else()
    install(PROGRAMS $<TARGET_FILE:TrackNest> DESTINATION . COMPONENT TrackNest)
endif()
install(FILES LICENSE DESTINATION . RENAME LICENSE.txt COMPONENT TrackNest)
install(FILES THIRD-PARTY-NOTICES.txt DESTINATION . COMPONENT TrackNest)

# The ZIP that needs no installation. Only the component above goes in, as JUCE has things
# of its own to install.
set(CPACK_GENERATOR ZIP)
set(CPACK_INSTALL_CMAKE_PROJECTS "${CMAKE_BINARY_DIR};TrackNest;TrackNest;/")
set(CPACK_PACKAGE_DIRECTORY "${CMAKE_BINARY_DIR}")
set(CPACK_OUTPUT_FILE_PREFIX "${CMAKE_SOURCE_DIR}/dist")
if(WIN32)
    set(CPACK_PACKAGE_FILE_NAME "TrackNest-${PROJECT_VERSION}-Windows-portable")
else()
    set(CPACK_PACKAGE_FILE_NAME "TrackNest-${PROJECT_VERSION}-macOS")
endif()
include(CPack)
