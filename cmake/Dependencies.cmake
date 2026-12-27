# FetchContent rather than CPM: it ships with CMake, so there is no extra script
# to download, and two dependencies do not need CPM's version resolution.
#
# Licences (both are satisfied by this project's AGPLv3):
#   JUCE 8            used under the AGPLv3
#   Tracktion Engine  used under the GPLv3
#
# The two versions are a tested pair, so change them together:
#   - JUCE must stay at 8.0.18 or later. That release completes the fixes for
#     malformed audio files and adds the ones for bad VST3 plug-in data.
#   - Tracktion's newest tag, v3.2.0, does not compile with JUCE 8.0.18, so we
#     pin an untagged commit: the last one before Tracktion moved to JUCE 9.
#     Its VERSION.md says 3.5.0. Upstream developed it against JUCE 8.0.13.
#
# THIRD-PARTY-NOTICES.txt lists what these two versions contain. Update it with them.
include(FetchContent)

# Stamp extracted files with the extraction time, so moving a pin triggers a
# rebuild. CMake 3.24+ warns if this is left unset.
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

# Tag 8.0.18-security is commit e929d107f59a7d14d826236bbe66fcc4ee46fdc8.
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG        8.0.18-security
    GIT_SHALLOW    TRUE
    GIT_PROGRESS   TRUE)

# An archive rather than GIT_REPOSITORY: CMake cannot shallow-clone a commit hash,
# and the full history is 1.6 GB per build directory against 28 MB for this.
# It also leaves out the repo's own JUCE submodule, which we do not want.
#
# To move the pin, change the commit and replace URL_HASH with the new SHA-256.
#
# SOURCE_SUBDIR modules: skips the top-level CMakeLists, which would add the
# examples. modules/ only registers the JUCE modules
# tracktion::tracktion_{core,graph,engine}.
set(TRACKTION_COMMIT 9d622faa8b015da31cc2bd3c5dee057fcbf74957) # 2026-10-20
FetchContent_Declare(tracktion_engine
    URL           https://github.com/Tracktion/tracktion_engine/archive/${TRACKTION_COMMIT}.tar.gz
    URL_HASH      SHA256=bd43509b7dcb00af28915e001138bf524502e991a155c4ac931d4e940d84c8d2
    SOURCE_SUBDIR modules)

# Order matters: Tracktion's modules/ calls juce_add_modules(), defined by JUCE.
FetchContent_MakeAvailable(JUCE tracktion_engine)
