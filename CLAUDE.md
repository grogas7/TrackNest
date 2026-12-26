# CLAUDE.md — DAW Project



## Project

A low-latency desktop DAW built on **JUCE + Tracktion Engine** (C++20, CMake).

Target platforms: Windows 10/11 and macOS 13+ (Linux optional, later).

Primary goals: VST3 plugin hosting, minimal round-trip audio latency

(target < 10 ms, ideally < 5 ms with ASIO/CoreAudio), stable real-time audio.



## Tech Stack

- **Language:** C++20

- **Framework:** JUCE 8, pinned to 8.0.18 (tag `8.0.18-security`)

- **Audio engine:** Tracktion Engine (as a JUCE module), pinned to commit `9d622faa` (untagged, 2026-10-20)

- **Why these pins:** JUCE 8.0.18 has the security fixes for malformed audio and bad plugin data, and Tracktion v3.2.0 does not compile with it. Change both together, in `cmake/Dependencies.cmake`.

- **Build:** CMake + CPM (or FetchContent) for dependencies

- **Plugin format:** VST3 (hosting), plus AU on macOS if trivial via Tracktion

- **Platforms:** Windows, macOS



## Licensing (IMPORTANT — check before adding code)

- Tracktion Engine is **dual-licensed**: GPLv3 or commercial.

- JUCE 8 is separately **dual-licensed**: AGPLv3 (not GPLv3) or commercial.

- Combining AGPLv3 + GPLv3 code is FSF-compatible, but the combined work inherits AGPLv3's network clause (section 13).

- **The project license is not decided yet.** It is the owner's decision; do not pick one or replace the `LICENSE` placeholder unasked.

- If this repo is public → it must satisfy both open-source licenses (GPLv3 for

  Tracktion, AGPLv3 for JUCE); keep all source compatible with both.

- If this repo is private → commercial licenses for both are required; do not publish

  source publicly.

- VST3 SDK is MIT — safe to use and publish.

- Ask the user before introducing any new dependency with a non-permissive license.



## Architecture Rules (non-negotiable)

1. **Never block the audio thread.** No allocations, no locks, no file I/O,

   no logging, no `new`/`delete` inside any audio callback.

2. **GUI and audio thread must be fully separated.** Communicate via

   `juce::ValueTree` / Tracktion's `Edit` model, `juce::ChangeBroadcaster`,

   or lock-free queues (`juce::AbstractFifo`, `moodycamel::ConcurrentQueue`).

3. **All state lives in the `Edit` (Tracktion's model).** The GUI reads and

   mutates `Edit`; Tracktion propagates changes to the audio thread safely.

   Do NOT keep parallel shadow state in the GUI that can drift.

4. **Plugin crashes must not kill the app.** Prefer Tracktion's

   out-of-process plugin hosting where feasible; at minimum, wrap plugin

   loading in try/catch and validate before inserting into the graph.

5. **Undo/redo via `Edit::UndoManager`** — every user-visible mutation of

   the Edit must go through a `UndoManager` transaction.



## Audio / Latency Guidance

- Use Tracktion's `DeviceManager` for device selection and buffer size.

- Default buffer: 256 samples @ 48 kHz; expose 64/128/256/512 in settings.

- On Windows, prefer ASIO; fall back to WASAPI exclusive.

- On macOS, use CoreAudio; expose sample rate + buffer size in settings.

- Measure and display round-trip latency in the settings panel.

- Never hardcode sample rate; read it from `DeviceManager`.



## Code Style

- C++20, 4-space indent, `camelCase` for functions/variables,

  `PascalCase` for types, `kConstantCase` for constants.

- Prefer `juce::` and `tracktion::` types over raw pointers where possible.

- RAII everywhere; no owning raw pointers; `std::unique_ptr` / `juce::ReferenceCountedObjectPtr`.

- Small, focused files. One class per header where practical.

- Comments explain *why*, not *what*.



## Build & Test

- `cmake --preset debug && cmake --build --preset debug` to build.

- `ctest --preset debug` for tests (add tests as modules appear).

- Keep builds warning-clean at `-Wall -Wextra` (MSVC: `/W4`).

- CI: GitHub Actions matrix for Windows + macOS once Milestone 1 lands.



## Working With This Repo (instructions for Claude Code)

- Work milestone by milestone. Do not jump ahead.

- For each milestone, produce: (a) a short plan, (b) the code,

  (c) a manual test checklist the user can run.

- Prefer minimal, working vertical slices over large speculative code.

- If a design decision has trade-offs, state them in 2–3 bullets and pick

  a default; don't stall.

- Never add a dependency without saying why and noting its license.

- When unsure about a Tracktion Engine API, say so explicitly and suggest

  checking the official docs / examples before writing code.

