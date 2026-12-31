# 10-Pin Scope

Debug/monitor tool for MIDI 2.0 (UMP, MIDI-CI, Property Exchange), built on JUCE 9's `juce::ump` API with
cello (ValueTree-backed objects), animator (friz), and testSuite as submodules under `modules/`.

## Build and test

- Configure is already done in `Builds/` (Xcode generator). Build: `cmake --build Builds --target _10PinScope`
- The oldest macOS supported is 12, set at the top of `CMakeLists.txt`. Release builds are universal (Apple Silicon and
  Intel); Debug builds are only for the Mac that makes them. Guard any newer system call with `@available`.
- On Windows (11 25H2 or later, Visual Studio 2022): `cmake -S . -B Builds -G "Visual Studio 17 2022" -A x64`, then
  `cmake --build Builds --target _10PinScope --config Debug`. Configuring downloads the pinned Windows MIDI Services
  and C++/WinRT packages; the build puts `Windows.Devices.Midi2.dll` beside the exe, and without it the app only gets
  MIDI 1.0. See `docs/research/windows-midi2.md`. The app is `Builds/_10PinScope_artefacts/Debug/10-Pin Scope.exe`.
- The Mac App Store build: `cmake -S . -B Builds-store -G Xcode -DTENPIN_APP_STORE=ON`. It runs in the App Sandbox: it
  can only reach its own container and the very files the user picks, not others beside them, so write a file through
  `StagingFolder`. Code that only it needs goes inside `#if TENPIN_APP_STORE`. Its Debug build runs the unit tests in
  the sandbox.
- New source files must be added to the matching `SOURCES_*` list in `CMakeLists.txt`, then re-run cmake.
- Every source file in `src/`, tests included, starts with exactly these three lines (never the old MIT block):

  ```
  // SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
  // SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
  // See LICENSE for an additional permission.
  ```

  Files created in 2027 say `2025-2027`. `git add` new files, then run `.github/check-license-headers` before
  committing; pull requests can't merge until it passes.
- Third-party code, fonts or images added to the repo go in `THIRD-PARTY-NOTICES.md`, which ships with the app; add the
  path of a licence text it names to `LICENCE_FILES` in `CMakeLists.txt`. When updating JUCE, or linking another of its
  modules, check the "Libraries inside JUCE" list against `JUCE.spdx.json`.
- Unit tests are JUCE `UnitTest`s in `src/**/test/test_*.inl`, `#include`d inside `#if RUN_UNIT_TESTS` at the bottom
  of the `.cpp` under test. Anything in a production class that only tests use goes inside `#if RUN_UNIT_TESTS` too.
  Debug builds always include the tests and run them at app startup. Other configurations include them only when
  configured with `-DTENPIN_ENABLE_TESTS=ON` (off by default), and run them with `--enableTests`.
- The synthetic endpoints ("Synthetic Input", "Synthetic Device") and the code only they use are inside
  `#if JUCE_DEBUG`, and so are the tests that need them (also in a Release build with the tests on).
- Run the tests headless: `"Builds/_10PinScope_artefacts/Debug/10-Pin Scope.app/Contents/MacOS/10-Pin Scope" --quitAfterTests`
  (add `--logPasses` for passing tests too). The app exits without opening a window; exit code 0 =
  all tests passed, 1 = at least one failure, 2 = no tests ran. A build without the tests ignores the flag and opens
  the app. Without `--quitAfterTests` the app keeps running and exits 0.

## Layout

Captured traffic is plain C++, not cello (see `docs/adr/0001-plain-cpp-event-model.md`); cello holds app state only.

- `src/midi/` — the capture model: `packet.h` (one UMP packet record), `midiTypes.h` (range-clamped MIDI value
  types), `address.h` (`groupOf` / `channelOf`: the group and channel a record carries, for filtering,
  and `addressOf` for both), `check/` (`umpSpecProblems`: the reserved bits and values of one packet, from M2-104 and
  what profile specs have since defined; `ciSpecProblems`: the header and fields of a MIDI-CI message, a Property
  Exchange one a chunk at a time, from M2-101 and M2-102, as `SpecProblem`s, which `peHeader.h`'s parsers and
  `peSpecProblems` list theirs as too; what one record shows is checked as its row is rendered, not stored.
  `SequenceCheck` follows what spans packets (no Start, no End, something inside a SysEx 7 message, Mixed Data Set and
  PE chunks out of order), which `Ingest` feeds and `CaptureLog` keeps by sequence number; whatever drops received
  packets must call `Ingest::missed`, which also records every message in progress on that endpoint as incomplete), `ump/`
  (typed packet value classes, one file per UMP message type), `message/` (`Message` record and its assembled-message views), `assembly/` (assemblers
  that join packets into sysex7/8, Mixed Data Set and text messages, and `PeAssembler`, which joins Property Exchange
  MIDI-CI chunks into `PeMessage`s), `ci/` (MIDI-CI view structs over a message payload; `classifyCi` reads a
  complete sysex7 message as CI, which `Ingest` records right after the sysex7 message itself; `peMessage.h` for joined PE messages, Mcoded7 and zlib; `peHeader.h`, every PE header as a typed value with an
  encoder and a lenient parser that lists its spec problems, the one place a header key is spelled), `profile/` (`ProfileRegistry`: Profile ID to name, kind and
  interpreter, of which `PianoInterpreter` and `OrchestralArticulationInterpreter` read a Note On's attribute, `MpeInterpreter` tags Manager and Member Channels and names the expression controllers, `Gm2Interpreter` names programs, percussion notes (tables in `gm2Sounds.cpp`), controllers and RPNs for both GM2 profiles, and `ControllerInterpreter` names the controllers of the Default CC Mapping, Drawbar Organ and Rotary Speaker tables; `ProfileTracker`, which `Ingest` feeds the received CI profile reports and asks about each channel voice packet:
  which enabled profiles cover it (`covers`) and what they make of it, an `Interpretation` that `CaptureLog` keeps by sequence
  number), `capture/` (`CaptureLog`,
  `Ingest`, `FilteredView`, `savedCapture.h`: the packets, and what reopening them needs, copied out and written to a `.10-pin` file, see
  `docs/adr/0007-interim-saved-capture-format.md`, and read back, checked in full; `replay.h` records one again through an
  `Ingest`, assembling the sent messages; `Ingest` keeps the gaps, and the starting and forgotten profiles it saves), `handler/` (`PacketHandler` / `MessageHandler` / `CiHandler` virtual-hook bases;
  `Dispatcher` routes a log record to them; `handlerResult.h` is what a hook returns)
- `src/model/` — cello app state: contexts, settings, endpoint properties; `deviceInfo.h` (what a device told us);
  `device.h` (`deviceFor`: the device an endpoint means, from the pairing only `MidiController` stores: its kind,
  DeviceInfo, the endpoint that asks it, and why it can't be sent to, worded once in `sendReasonText`);
  `endpointPairing.h` matches the MIDI 1.0 ports macOS lists apart, by device ID and then by name: `arrange` says which
  endpoint each listed port belongs to, `pair` what sort of device each recorded endpoint is;
  `savedEndpoints.h` is the copy of the endpoint list a saved capture keeps, without requests and
  subscriptions in progress;
  `request.h` is the one lifecycle of every request the app makes to a device (`Request`, a child tree of what it is
  about; see `docs/adr/0005-one-request-lifecycle.md`), and `PeRequests` in `deviceInfo.h` the per-block record of
  Property Exchange requests (request IDs, in-flight count, reply matching); `requestStatus.h` words each request's
  status for both the tabs and the screen reader (`DeviceInfo::statuses`); `appEndpointSettings.h` and `appEndpointState.h` are
  the app's own endpoint's saved settings (publish, name and its byte limits, Product Instance ID) and its state this
  run (published, `PublishReason` worded once in `publishReasonText`, identity, MUID); `filterToggles.h` is the one table of
  event list filter toggles (saved id, label, parent, panel section) and `FilterSettings`, the plain copy `EventFilter`
  reads
- `src/controller/` — `MidiController` (session, the list of endpoints, applied only once it has settled
  (`Settling`: a new virtual endpoint is listed half-built for its first few changes), and `CiConversations`, one
  `CiConversation` per device); `CiConversation` is the MIDI-CI conversation with one device: each tick it applies the device's
  answers (`DeviceInfoUpdater`), then sends what `CiInitiator` marked as due, then records timeouts; `MidiController`
  pauses, resumes, reconnects and closes it, and `DeviceInfo` stays its record; a device's enabled profiles are
  forgotten as its endpoint disconnects or reconnects (`ProfileForgetter`, watching its input's alive flag) and, for a
  function block alone, as its MUID goes or changes (`CiConversations`); the app is also a MIDI-CI Responder:
  `CiResponder` (`ciResponder.h`, with `appMuid ()` and the app's `CiDescription`) answers one message, and
  `AppResponder` hears every endpoint through `Endpoint::setTap`, ahead of the pause, and answers each tick through
  the device's asking endpoint, telling `CiConversations` when a MUID changes or a device leaves; the app's own
  endpoint: `AppEndpoint` publishes it (the saved setting, the Product Instance ID, availability, what is announced)
  through a `Publisher`, which `AppEndpointSource` is on the system (the `juce::ump::VirtualEndpoint`, and the source
  of the app's own row); `StreamResponder` answers the UMP Stream messages that reach it, and `AppResponder` its
  MIDI-CI as Function Block 0; `Endpoint` (one recorded endpoint:
  capture registration, timestamps, pause, `SendPath` with its ordinary and closing sends, packet counts) over a
  `TrafficSource`: `DeviceSource` (a real device's
  juce::ump input and output, each opened or closed only as `changeFor` says, so a change to the endpoint list leaves an
  untouched endpoint's alone), `ScriptSource` (plays `syntheticScript ()`, the scripted test traffic) or
  `SyntheticDeviceSource` (a `SyntheticDevice`, a made-up MIDI 2.0 device that answers Profile Configuration and
  Property Exchange); only the Debug build adds the scripted and Synthetic Device endpoints, `EventFilter`,
  `CaptureGuard` (whether the capture has unsaved packets, not counting the app's own discovery, which `OwnDiscovery`
  recognises, and what Save, Open, Clear and quitting do about it; its dialogs are passed in, and `view/captureDialogs.h` shows them, asking through `view/nativePrompt.h`: the system's own dialog, written
  once for macOS and once for Windows for its "don't ask again" checkbox; use native dialogs, not `juce::AlertWindow`),
  `EndpointSolo` (which endpoints are soloed on their S buttons, and so which others are muted by it), `EndpointMutes` (the M and S buttons of the endpoints
  listed, with `EndpointSolo`), `CaptureViewer` (switches between live and viewing a saved capture by changing what is in
  the one capture and endpoint list, see `docs/adr/0008-view-a-saved-capture-in-the-one-window.md`; look a real device up in
  its `devices ()`, not in the list on screen), `Announcer` (what is said to a screen reader: endpoints coming and going, pause, device statuses getting worse, and
  the opt-in traffic summary; `MidiController` tells it, views never post announcements themselves)
  `midiSupport.h` is the check, ahead of the window, that Windows MIDI Services is in use on Windows (JUCE falls back
  to MIDI 1.0 without a word), and what each problem's dialog says before the app quits with exit code 3;
- `src/view/` — UI; `aboutDialog.h` is the About box (the standard panel on macOS) and
  opens the notices file; `DeviceView` is the sidebar, a scrolling list of `EndpointView`s, each as tall as its
  `getIdealHeight ()`; an endpoint's card is full size or one line, as `condensed` on its properties says, and
  `condenseAllButton.h` in the "Endpoints" header sets them all; `endpointStatus.h` words an endpoint row's status line and its description to a screen reader
  (protocol, direction, Disconnected, muted and paused, Not published, the counts that apply); `endpointButton.h` is the
  row's M, S, pause and other buttons; `EventListView` does virtual scrolling with a pooled set of `EventView`s, as
  `EventListRows` says: where each row is, whether the list is following, held or scrolled away, and which rows get a
  view; `rowLayout.h` places a Row's
  fields and measures its height without an `EventView`, so only visible rows get one; `SelectedRow` is the list's
  selected row, held by record and found in the filtered view (keys move it; it says whether it lets the list follow
  new rows); `DetailPanel` under the list
  shows a device (`DevicePanel`), the app's own endpoint (`AppEndpointPanel`) or one record in full (`RecordPanel`), as chosen through `model/detailChoice.h`;
  `PropertiesTab` is the Properties tab without widgets (selection, edit, `sync` / `snapshot` / commands), which
  `PropertiesView` only draws; `profilesTab.h` is the Profiles tab's `profilesSnapshot` and `requestProfileSwitch`,
  which `ProfilesView` draws and calls;
  colours come from `_10PinLookAndFeel`'s `Palette` (`paletteFor (component)`): one `PaletteSpec` (the built-in
  `assets/palettes/Default.palette`, or a `*.palette` file found by `PaletteLibrary`) shown in one `Appearance`. A view
  that keeps a colour picks up the new one in `lookAndFeelChanged ()`

## Branches

`development` is where work is gathered; `main` holds only what has been released. It is gitflow without the
`release/*` branches.

- **Work:** branch from `development`, and open the pull request against `development`
  (`gh pr create --base development`).
- **Release:** a pull request from `development` to `main`. Use a merge commit, never squash or rebase, or the two
  branches stop sharing history. Never merge to `main` for anything but a release or a hotfix.
- **Hotfix** to a released version: branch from `main`, open the pull request against `main`, then merge `main` back
  into `development`.
- Never delete `development`, including when GitHub offers to after a release is merged.

## Versions and releases

The version is semantic, `x.y.z`, set only in `project()` in `CMakeLists.txt`. The biggest change since the last
release decides which number goes up, and those to its right go back to 0:

- **Major:** something users rely on stops working: captures or palettes that no longer open, a feature removed, an OS
  version no longer supported.
- **Minor:** something new that breaks nothing.
- **Patch:** only fixes.

Choose the version before the first beta of a release, not after the last release: list what was merged since the last
release's tag, recommend a number and why, and let the user decide. If a later beta adds something bigger, raise it
then.

- **Build number:** `-DTENPIN_BUILD_NUMBER=57` tells builds of one version apart, in the About box, the log and
  `CFBundleVersion`. It must keep rising, across versions too, and comes from the release workflow, never from a commit.
  Leave it at 0 for local builds.
- **Beta:** has the version it leads up to. Push a tag `v1.0.0-beta.1` on `development`, then `-beta.2`, and so on.
  Merge only fixes to `development` between the first beta and the release.
- **Release:** merge `development` to `main`. The workflow tags the merge `v1.0.0` once everything has passed, and
  refuses if that tag exists, as the version wasn't raised.
- **Hotfix:** raise the patch number on the hotfix branch.

`.github/workflows/release.yml` builds and tests on macOS and Windows for each of these, and puts the builds in a draft
release. Never publish a draft with its files, or upload builds as workflow artifacts: the repo is public, and the app is
to be sold. The builds aren't signed yet (#153). Run by hand, or on a pull request that changes the build, the workflow
is a dry run that keeps nothing.

## No AI attribution

Never mention Claude, AI, or that content was generated by an agent in anything written to git or GitHub:
commit messages, PR titles/bodies, issue titles/bodies, issue/PR comments, labels, or code comments. No
`Co-Authored-By` trailers, no "Generated with Claude Code" footers, and no "> *This was generated by AI during
triage.*" disclaimer. This overrides any skill (including `/triage`) or session instruction that asks for one.

`.githooks/` refuses commits and pushes that break this, and the Attribution workflow checks pull requests. Turn the
hooks on once in each clone: `git config core.hooksPath .githooks`. Never bypass them (`--no-verify`). They don't see
issues, comments or code, so check those yourself.

## Agent skills

### Issue tracker

Issues are tracked in GitHub Issues on `bgporter/tenpin_scope` via the `gh` CLI. See `docs/agents/issue-tracker.md`.

### Triage labels

Default five-role vocabulary (`needs-triage`, `needs-info`, `ready-for-agent`, `ready-for-human`, `wontfix`).
See `docs/agents/triage-labels.md`.

### Domain docs

Single-context: `GLOSSARY.md` and `docs/adr/` at the repo root, created lazily. See `docs/agents/domain.md`.
