# Making a release

A release is a tag such as `v0.1.5`. Pushing one makes GitHub build, test and publish that
version. The steps before it are for finding problems while they are still easy to fix.

Run everything in **Developer PowerShell for VS**, from the project's folder.

## 1. Set the version

In [CMakeLists.txt](../CMakeLists.txt), in the line with `project(TrackNest VERSION 0.1.5 …)`. The
About page, the details of the .exe, the installer and the names of the files all follow from it.
The copyright is just below.

So is `TRACKNEST_SOURCE_URL`, where the About page's links to the source code and the notices lead.
It is a placeholder for whoever publishes the app: it names this repository now, and has to name the
one with the source code of what you release. `AppUrl` in
[installer/tracknest.iss](../installer/tracknest.iss) and the links in the README and in
[.github/release-notes.md](../.github/release-notes.md) name it as well.

The README names the version too, at the top, in what it says about updating, and in "What is new".

## 2. Build and test

```
cmake --preset debug
cmake --build --preset debug
ctest --preset debug
cmake --preset release
cmake --build --preset release
```

## 3. Make the packages

The ZIP that needs no installation:

```
cmake --build --preset release --target package
```

The installer, with [Inno Setup](https://jrsoftware.org/isdl.php) 6.6 or later
(`winget install JRSoftware.InnoSetup`):

```
& "$env:LOCALAPPDATA\Programs\Inno Setup 6\ISCC.exe" installer\tracknest.iss
```

That is where winget puts it. If you installed it for everyone, it is in
`${env:ProgramFiles(x86)}\Inno Setup 6` instead.

Both go to `dist`:

| File | Has |
| --- | --- |
| `TrackNest-Setup-0.1.5.exe` | The installer, from [installer/tracknest.iss](../installer/tracknest.iss) |
| `TrackNest-0.1.5-Windows-portable.zip` | `TrackNest.exe`, `LICENSE.txt` and `THIRD-PARTY-NOTICES.txt` |

There are no DLLs to go with the app: Visual C++'s runtime is inside the .exe.

Files of earlier versions stay in `dist` until you delete them, and
[installer/check-installer.ps1](../installer/check-installer.ps1) refuses to choose between two
installers.

## 4. Try them

This installs the app for you only, checks its files, shortcuts and registry entries, starts it,
and removes it again, also when a check fails. If TrackNest is installed for everyone, that
installation stays as it is. Close the app first: the script refuses to start while it runs, or if
TrackNest is installed for you only already.

```
powershell -ExecutionPolicy Bypass -File installer\check-installer.ps1 -CurrentUser
```

Then install it once by hand, as other people will. Do that over the version before it: the installer
replaces that one, as both have the same `AppId`. Close the app first. Settings, recordings and
projects stay.

To see how a build copes with a large project, have the debug app write one, and open it in the
release build. It has 11 tracks, 260 clips, automation on all of them, and the first two VST3
effects that TrackNest has found on your computer. It is quiet on purpose. The **Audio device**
tab and the log then show the audio load and the dropouts.

```
.\build\debug\TrackNest_artefacts\Debug\TrackNest.exe "--write-stress-project=$env:TEMP\Stress" | Out-Host
.\build\release\TrackNest_artefacts\Release\TrackNest.exe "$env:TEMP\Stress\Stress.tracktionedit"
```

To see the notice that there is a newer version, let the app read a made-up answer from a file. The first
option keeps your own settings out of it:

```
Set-Content "$env:TEMP\newer.json" '{ "tag_name": "v9.9.9", "html_url": "https://github.com/grogas7/TrackNest/releases/latest" }'
.\build\release\TrackNest_artefacts\Release\TrackNest.exe "--data-folder=$env:TEMP\TrackNest updates" "--update-source=$env:TEMP\newer.json"
```

It asks once a day only, so use **Check now** under File > Settings > General after changing the file, or
delete the folder.

## 5. Push the tag

Push the commit first, and wait for **CI** to pass. It makes the packages too, and keeps them for
two weeks: open the run on GitHub and look under Artifacts. Wait for **CI for macOS** as well: if it fails,
the release will have no ZIP for macOS, and only a new version can bring one. The tag has to match the version in
CMakeLists.txt, or the release stops before it builds anything. Then:

```
git tag v0.1.5
git push origin v0.1.5
```

## What GitHub does

| Workflow | When | Does |
| --- | --- | --- |
| [CI](../.github/workflows/ci.yml) | Every push and pull request | Builds for Windows, runs the tests, makes the packages, and installs and uninstalls the app |
| [CI for macOS](../.github/workflows/ci-macos.yml) | The same | Builds for macOS, runs the tests, and makes a ZIP for both kinds of Mac |
| [Release](../.github/workflows/release.yml) | A tag that starts with `v` | Checks that the tag matches the version, does all that CI does, and publishes the installer and the ZIP |
| [Release for macOS](../.github/workflows/release-macos.yml) | Started by Release | Adds the ZIP for macOS to the release |

macOS is separate because GitHub does not always have a Mac to build on. If none becomes free, it
calls that run failed after a while. The one for Windows is not affected. To try again, open
**Actions > Release for macOS > Run workflow** and choose the tag instead of the branch.

Once the release is there, everyone who has the app is told about it within a day of starting it: it asks
GitHub for the latest release, and compares its tag with its own version. GitHub leaves out drafts, and
releases that are marked as a pre-release.

If the Release workflow stops before it publishes, fix the problem, delete the tag and push it again:

```
git push --delete origin v0.1.5
git tag -d v0.1.5
```

## The licences

- **Source code.** Everyone who gets the app has to be able to get the source code of all of it. The
  release has TrackNest's own, and its notes link to the versions of JUCE and Tracktion Engine that
  it was built with. The About page links to the repository.
- **Notices.** `LICENSE` and [THIRD-PARTY-NOTICES.txt](../THIRD-PARTY-NOTICES.txt) go along with every
  package. When a pin in [cmake/Dependencies.cmake](../cmake/Dependencies.cmake) changes, check whether
  JUCE or Tracktion Engine now contain other software, and update the notices.

## Not done yet: signing

Nothing is signed, so Windows warns about the installer, and macOS has to be told to open the app.

- **Windows** needs a code signing certificate, and `SignTool` in the installer script. The publisher
  in the script is the company name from CMakeLists.txt, and should then be the certificate's.
- **macOS** needs an Apple Developer account, a Developer ID certificate, and notarization. The bundle
  ID in CMakeLists.txt, `com.tracknest.app`, cannot change after that.
