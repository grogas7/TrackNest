**What is new** is at the top of the [README](https://github.com/grogas7/TrackNest/blob/v@VERSION@/README.md). To update on Windows, close the app and run the installer: it replaces the version you have, and leaves your projects and settings alone.

## Windows 10 and 11, 64-bit

- **`TrackNest-Setup-@VERSION@.exe`** installs the app, with a Start menu entry and an uninstaller.
- **`TrackNest-@VERSION@-Windows-portable.zip`** needs no installation: unpack it and start `TrackNest.exe`. It keeps its settings in `%APPDATA%\TrackNest`, as the installed app does.

The files are not signed yet, so Windows may say that it protected your PC. Choose **More info**, then **Run anyway**.

## macOS 13 and later

**`TrackNest-@VERSION@-macOS.zip`** has the app for Macs with Apple and Intel processors. It is added here once it is built, which can take a while. If it is missing, GitHub had no Mac free, or the build for macOS failed. It is built and tested automatically, but nobody has used it on a Mac yet.

The app is not signed with a developer certificate and not notarized, so macOS (Gatekeeper) blocks it at first. Try to open it once, then choose **Open Anyway** under System Settings > Privacy & Security.

## Source code

TrackNest is free software under the [GNU Affero General Public License, version 3](https://github.com/grogas7/TrackNest/blob/v@VERSION@/LICENSE). The source code of this version is attached below. It was built with [JUCE @JUCE@](https://github.com/juce-framework/JUCE/tree/@JUCE@) and [Tracktion Engine @TRACKTION@](https://github.com/Tracktion/tracktion_engine/tree/@TRACKTION@), which the build downloads. Other software in it is listed in [THIRD-PARTY-NOTICES.txt](https://github.com/grogas7/TrackNest/blob/v@VERSION@/THIRD-PARTY-NOTICES.txt).
