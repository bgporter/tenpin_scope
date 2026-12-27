# MIDI 2.0 development on Windows: what to install, and what can be automated

Researched 2026-12-26 against the microsoft/MIDI repo (`main`, and releases up to `inbox-preview-17`, 2026-12-14),
Microsoft's Windows MIDI Services docs (sources in `docs/` of that repo, published at https://microsoft.github.io/MIDI/),
Microsoft Learn's Windows 11 release information, and JUCE 9.0.6 as vendored in `modules/JUCE`.

## Summary

**The model changed in 2026, and JUCE's comments still describe the old one.** There is no longer an "App SDK Runtime"
to install. The service and transports are part of Windows 11 25H2 and later. The `Windows.Devices.Midi2` API DLL comes
in-box only "starting in 2027" ([S3] line 20). Until then an app **ships its own copy of `Windows.Devices.Midi2.dll` and
`.pri` from the NuGet package, next to its exe**. When Windows has its own copy, that copy wins automatically ([S5] "Which copy of the API your app is using").
The old out-of-band `Microsoft.Windows.Devices.Midi2` runtime (RC4, with its installer and initializer) "was never
supported for redistribution … and it is being dropped entirely in 2027" ([S3] line 22). Microsoft now says not to build against the Tools' copy or bundle it ([S1], [S2]).

**Developer machine**
- Needs: Windows 11 25H2+ (build ≥ 26200), which already has `midisrv` and the in-box transports; MSVC with C++20; a
  Windows 10 SDK ≥ 10.0.20348.0 ([S10] lines 96-97); C++/WinRT; the `Windows.Devices.Midi2` NuGet package
  `0.99.107-preview.15` ([S1]). Optional: the "Windows MIDI Services Tools" installer, for `midi.exe`, MIDI Settings and
  loopback setup. Nothing in it is needed to build or run.
- Automatable in CMake: yes, and `CMakeLists.txt` does it. The pinned NuGet download is correct: the SHA-256 matches GitHub's
  asset digest, and the package is not on nuget.org. A post-build step copies
  `runtimes/win-<arch>/native/Windows.Devices.Midi2.{dll,pri}` next to the exe. Without them the app cannot
  activate the API and JUCE silently falls back to MIDI 1.0 (§5). There is no runtime installer left
  to automate. Don't install the optional Tools from a configure step: it is a per-machine WiX bundle that needs UAC, and
  Microsoft asks people to use the official distribution.

**End user machine**
- Needs: Windows 11 25H2 or later, with Windows MIDI Services on (the default; not "Legacy API mode"). The app must
  carry the DLL and PRI itself until the in-box API ships. Nothing else to install.
- Automatable in an installer: there's nothing to chain. A traditional installer (or zip) just includes the two files.
  Microsoft publishes no redistributable installer, winget package, MSIX framework package or Store dependency for the
  API. MSIX/Store: Microsoft's own compatibility table marks "64-bit UWP or Packaged App" as **❓** for Windows MIDI
  Services ([S6] line 62; "We're still checking", [S7] line 41), so packaged distribution (#179) is unconfirmed.
- Shipping the preview DLL comes with Microsoft's "Developer Go-live agreement" obligations ([S5]).

## 1. Status: in-box vs separate, preview vs GA, roadmap

- **Windows versions.** Windows 11 26H2 (build 26300) went GA 2026-09-29. 25H2 is build 26200 and 24H2 is build 26100.
  All three were at revision .10253 on 2026-12-11 ([S11]). The API "needs Windows 11 25H2 or later … 24H2 never gets
  the API" ([S4]). 24H2 Home/Pro shows "End of updates" ([S11]). [S3] line 26 says 24H2 "leaves support in October 2026".
- **In-box now:** the service (`midisrv.exe`) and transports for USB MIDI 1.0/2.0 (KS, KSA), diagnostics, MIDI 1.0
  basic loopback, MIDI 2.0 loopback and the app-to-app virtual device ([S8] "Service Plugins: Transports"). Preview 17
  says: "Windows already includes Windows MIDI Services, support for USB MIDI 1.0 and USB MIDI 2.0, and MIDI 2.0
  loopback endpoints" on 25H2+ ([S1]). Fixes reach users as monthly controlled feature rollouts (CFR) ([S12]). The
  in-box rollout reached retail 24H2, 25H2 and 26H1 in early 2026 ([S12]).
  - Discrepancy: [S8] lists "MIDI 1.0 Basic Loopback (BLOOP)" as in-box. [S1] lists "Basic MIDI 1.0 Loopback" among the
    separately installed preview transports. This machine has no BLOOP plugin registered (§5).
- **In-box later:** the `Windows.Devices.Midi2` API DLL itself. It is "in box in Windows 11 25H2 and later starting
  in 2027" ([S3] line 20). The scheduler update goes out "in the first half of 2027" ([S7] line 190). The rebuilt GM
  synth "ships in 2027" ([S6] line 67).
- **Separate downloads (all GitHub pre-releases, none GA):**
  - *Windows MIDI Services Tools* `0.99.111-preview.17` (MIDI Settings, `midi` console, Sequencer, Patchbay…) and
    *Transports* `1.0.59-preview.17` (GM Synth, Basic MIDI 1.0 Loopback, RTP-MIDI, Network MIDI 2.0, BLE MIDI).
    These "optional installers let you try newer tools and preview transports". "You don't need it to use MIDI on Windows" ([S1]).
  - *`Windows.Devices.Midi2` NuGet* `0.99.107-preview.15`, attached to the Preview 15 release only. It is not on
    nuget.org (404 from the nuget.org flat container, checked 2026-12-26). Preview 16 and 17 ship no new package and say to keep
    using preview 15 ([S1], [S2]).
- **Preview status / API lock.** Preview 11 locked the metadata: "breaking changes are no longer permitted" ([S5]).
  Preview 15 "locks the API and the transports for shipping in Windows … its ABI is locked". Additions since Preview 11
  are on contract version 2, which you can check with `ApiInformation.IsApiContractPresent` ([S2]). Everything is still
  labelled "preview".
- **Roadmap.** The NuGet's own description is "Temporary package to use until the metadata is in an official Windows
  SDK" (nuspec in the package; README: "Temporary NuGet package"). The SDK overview says the package is needed "until the types are in the
  official Windows SDK" ([S9] line 12). No date is given for the Windows SDK metadata.
- **Old model (superseded).** RC4 (2026-04-12) shipped an "App SDK Runtime" installer and
  `Microsoft.Windows.Devices.Midi2.1.0.17-rc.4.25.nupkg`, under the `Microsoft.Windows.Devices.Midi2` namespace ([S13]).
  Now: uninstall RC4 before installing current previews ([S1]). The namespace is dropped in 2027 ([S3] line 22).
  JUCE 9.0.6 uses the new namespace `winrt::Windows::Devices::Midi2` (`juce_Midi_windows.cpp:46`).

## 2. How an app finds and activates the API at runtime

- **Lookup order.** "When Windows has its own copy, that's the one your app gets, even if your app ships one too. Your
  copy is only used on PCs where Windows doesn't have it." `MidiApi.IsSystemProvided()` says which copy you got ([S5]).
- **App-local copy is the supported route until 2027.** RoGetActivationFactory finds only registered classes. Before the
  system copy exists, "the only copy is the one deployed next to your application, which is not registered" ([S14],
  `main_detect_midi_services.cpp` comment before `GetStaticsFromModule`). The Go-live agreement licenses
  redistribution of `Windows.Devices.Midi2.dll`, `.winmd` and `.pri`. "The `.pri` file contains resources and must be
  installed with the dll" ([S5]).
- **Registration-free manifest is not needed for C++/WinRT.** "Apps built with C++/WinRT, C#/WinRT or the Rust `windows`
  crate already find the DLL in the app's folder, so they don't need it" ([S5]; same in `samples/app-manifest/app.manifest`
  header [S15]). Confirmed in the C++/WinRT 2.0.250303.1 code this project generates. If `RoGetActivationFactory` fails,
  it tries `LoadLibraryExW(<namespace prefix>.dll, LOAD_LIBRARY_SEARCH_DEFAULT_DIRS)` for successively shorter namespace
  prefixes and calls `DllGetActivationFactory` (`Builds/cppwinrt_projection/winrt/base.h:4578-4581, 6089-6130`).
  `LOAD_LIBRARY_SEARCH_DEFAULT_DIRS` includes the exe's folder. The manifest sample, with 117 `activatableClass`
  entries, is for other languages ([S15]).
- **The NuGet copies the DLL only under MSBuild.** `build/native/Windows.Devices.Midi2.targets` adds the
  `runtimes/win-$(MidiPlatform)/native` dll, pri and pdb as `CopyToOutputDirectory` items, mapping ARM64EC to arm64. CMake
  never imports that file. JUCE's `FindWindowsMIDIServices.cmake` uses only `ref/native/*.winmd` and
  `build/native/include` (lines 69-86). So **a CMake build gets no copy unless the project adds one.**
- **No bootstrap/initializer in the current package.** The preview-15 package contains the winmd, runtimes and COM
  extension headers only. There is no `MidiDesktopAppSdkInitializer`. Microsoft's startup check has three steps ([S3]
  lines 28-40; [S14]):
  1. Is the build ≥ 26200 (`RtlGetVersion`)? Don't use the API on 24H2 "even if a copy of the API would load there".
  2. Does `Windows.Devices.Midi2.MidiApi` resolve (try/catch, or `try_get_activation_factory`)?
  3. Does `MidiApi::EnsureServiceAvailable()` return true? This "also demand-starts the service" and is false in Legacy API mode or with the service off.

  JUCE does steps 2 and 3 together (`EnsureServiceAvailable` inside try/catch, `juce_Midi_windows.cpp:1061-1083`).
  It **does not do step 1**. On failure it hits `jassertfalse` with the outdated hint "Did you forget to install the
  Windows MIDI Services SDK?" (`:847-857`), then falls back to WinRT MIDI 1.0 or Win32 (`:3529-3545`). JUCE also calls
  `init_apartment(single_threaded)`. Microsoft advises library code to use "a thread you own, initialized MTA" ([S3] lines 237-239).
- **Version mismatch.** The Tools' `Windows.Devices.Midi2.dll` (installed next to the tools) is private to them:
  "Don't build against that copy or bundle it with your app" ([S1]). So Tools 0.99.111 and NuGet 0.99.107 don't interact.
  What does matter is app-local preview DLL vs in-box service and future in-box API: "Microsoft makes no guarantee that
  the in-box API binaries or service transports will be compatible with this Preview release" ([S5]). Apps built on Preview 11 or
  15 "keep working with … the in-box version" ([S2]).
  - Discrepancy: the `detect-midi-services` sample's `packages.config` names `Windows.Devices.Midi2 0.99.111-preview.17`
    at tag `inbox-preview-17`, and `0.99.111-preview.18` on `main` (commit c3bf72ce, 2026-12-19). Neither nupkg is
    published. At tag `inbox-preview-15` it names `0.99.107-preview.15`. The release notes are the authority here
    ("keep using the Preview 15 NuGet package", [S1]).

## 3. Developer machine

- **OS:** Windows 11 25H2+ for running ([S4]). This machine is 26H2.
- **Windows SDK:** JUCE: "target and minimum Windows SDK versions must be set to at least 10.0.20348.0" ([S10] lines
  96-97). Microsoft's sample uses `WindowsTargetPlatformMinVersion 10.0.20348.0` ([S14] vcxproj line 15). The docs only
  say there is "a minimum Windows SDK requirement" ([S4]). This machine builds with 10.0.26100.0 (in `Builds/_10PinScope.vcxproj`).
- **Compiler:** MSVC is "most likely to work; some versions of Clang may work" ([S10] lines 109-111). Microsoft's
  samples on `main` use toolset v145 (VS 2026), falling back to v142/v141 ([S14] vcxproj lines 48-50). `Builds/` uses
  v143 (VS 2022) and C++20 (`CMakeLists.txt:21`).
- **C++/WinRT:** Microsoft says "the `C++/WinRT` 3.x package" ([S9] line 12). Its samples use 3.0.260520.1 ([S14]). The
  latest is 3.1.261204.4 (2026-12-04) [S16]. 3.0's breaking changes: pre-standard `/await` coroutines removed, and C++20
  modules added. Standard coroutines need C++20 or `/await:strict` ([S16], 3.0.260520.1 notes). JUCE's MIDI code has no
  coroutines, and the project is C++20, so 3.x should work with JUCE's generation step
  (`cppwinrt.exe -input sdk` / `-reference sdk -input <winmd>`, `FindCppwinrt.cmake:81`, `FindWindowsMIDIServices.cmake:69`).
  **Not tested here.** One check after moving to 3.x: keep the app-local fallback in `base.h` (§2), which this approach relies on.
- **NuGet fetch in `CMakeLists.txt` (`tenpin_fetch_nuget_package`).** This is a sound approach:
  - JUCE's own find modules otherwise look only in `%USERPROFILE%/AppData/Local/PackageManagement/NuGet/Packages`
    (line 38 of each) and still carry "TODO(reuk) … isn't in the public nuget repo" (`FindWindowsMIDIServices.cmake:57`).
  - The pinned hash `267a321f…ff5c3f` equals GitHub's `sha256` digest for the preview-15 asset (`gh api …/releases/tags/inbox-preview-15`).
  - Microsoft's guidance makes pinning correct: the API is locked, and the release notes name preview 15.
  - A `POST_BUILD` step copies the DLL and `.pri` beside the exe, as `.targets` does for MSBuild. Whatever packages the
    app must include both. Their MIT licence is in `THIRD-PARTY-NOTICES.md` (nuspec: `<license type="expression">MIT</license>`).
- **Run/debug:** `midisrv` is in-box and demand-started ([S14]). Testing without hardware works with in-box MIDI 2.0
  loopbacks and app-created virtual devices ([S8]). Persistent loopbacks are created through MIDI Settings, which is in the
  Tools package: "you must use the MIDI Settings app" ([S17]). They can also be created through the API
  (`Transports.Loopback`). `midi.exe` comes only with Tools ([S1]).
- **Automating the Tools install from CMake: not recommended.** It is a WiX Burn bundle
  (`WixStandardBootstrapperApplication`, so standard Burn `/quiet` switches apply) with per-machine MSIs installing to
  `Program Files\Windows MIDI Services` ([S18]), so it needs elevation. It is optional for building and running ([S1]).
  The release notes ask users to uninstall RC4-era components by hand first ([S1]). Microsoft's FAQ asks redistributors to
  "point customers to the official distribution" ([S19]). Document it as an optional prerequisite instead.

## 4. End user machine

- **Must be present:** Windows 11 25H2+ (build ≥ 26200), the Windows MIDI Services stack active (the default), and the
  app-local DLL and PRI. The MIDI 2.0 loopback and virtual-device transports this app uses for its own endpoint are in-box ([S8]).
  "Legacy API mode" is a machine-wide registry switch (`UseLegacyMidi`) and turns the service off ([S20]). Domain-joined
  PCs may not have received the CFR yet: "Domain policy blocks controlled feature rollouts by default" ([S20] line 16).
- **How Microsoft says to redistribute:** ship the NuGet's binaries with the app under the Go-live agreement ([S5]):
  - remove the binaries once the API is in-box, and have a way to update the app;
  - keep up with previews;
  - tell customers you use a preview API;
  - don't ship to Windows below 25H2;
  - file bugs;
  - notify customers when there is a 1.0 build.

  Microsoft wants "these app-local binaries … not normally present on customer systems which have the binaries in `System32`" ([S5]).
- **No redistributable installer, silent switches, winget id, framework package or Store dependency for the API was
  found.** The Tools/Transports installers are optional end-user previews. There is no Windows MIDI Services package in
  `microsoft/winget-pkgs` (`manifests/m/Microsoft`, checked 2026-12-26). A traditional installer could chain the Tools
  bundle technically (Burn), but the app doesn't need it ([S1]), and the FAQ prefers pointing to the official download ([S19]).
- **MSIX / Store (#179):** Microsoft marks Windows MIDI Services in "64-bit UWP or Packaged App" as ❓ ([S6] line 62) and
  says "We're still checking Windows MIDI Services in those application types" ([S7] line 41). The C++/WinRT app-folder
  fallback should find a DLL inside the package directory, but no primary source confirms that a packaged (full-trust MSIX)
  app can use the app-local DLL or reach `midisrv`. Treat it as open and test it.
- **Detecting a missing API and telling the user (#181):** Microsoft's guidance is the three checks in §2, with the
  wording "This version of Windows doesn't include the Windows MIDI Services API yet. It comes in a Windows update"
  ([S14]). For Legacy mode or an older Windows, tell the customer "to update to Windows 11 25H2 or later, or to switch to
  Legacy API mode if they can't update" ([S3] line 26). With the DLL shipped app-local, the realistic failures are
  build < 26200, Legacy mode or service disabled, and a missing CFR. "Install the SDK Runtime" no longer applies.
- **Licensing:** the NuGet package is MIT (nuspec). The repo is MIT ([S21]). The FAQ: "Can I sell an application which
  uses Windows MIDI Services? Yes" ([S19]). The Go-live terms in [S5] add conditions on top of the licence.

## 5. The first Windows development machine (read-only checks, 2026-12-26)

These were made before `CMakeLists.txt` copied the DLL. With the DLL beside the exe, the app loads it, connects to
`midisrv` and lists a USB device through it.

| Check | Result | Meaning |
| --- | --- | --- |
| `HKLM\…\Windows NT\CurrentVersion` | DisplayVersion 26H2, build 26300, UBR 10251; `WindowsSelfHost\Applicability` empty | GA 26H2, one revision behind the latest .10253 ([S11]); no Insider enrollment recorded |
| `midisrv` | Running, Manual start, `C:\WINDOWS\system32\midisrv.exe` (10.0.26100.9818) | In-box service; demand-started by clients ([S14]) |
| `System32\Midi2.*.dll` | KS, KSAggregate, Loopback, Virtual, Diagnostics, MidiSrv transports; BS2UMP / UMP2BS / Downscaler / Scheduler transforms (1.0.15–1.0.18) | In-box transports as described in [S8] |
| `HKLM\SOFTWARE\Microsoft\Windows MIDI Services\Transport Plugins` | KSAggregate, KS, Loopback, Virtual only | No BLOOP, BLE, network or GM synth: the Transports preview is not installed |
| `System32\Windows.Devices.Midi2.dll`, `ActivatableClassId\Windows.Devices.Midi2.*` | Absent | Expected: the in-box API arrives in 2027 ([S3]); its absence is not a broken install |
| `C:\Program Files\Windows MIDI Services`, `midi.exe` | Absent | Optional Tools not installed |
| `Builds/_10PinScope_artefacts/Debug/` | `10-Pin Scope.exe`, no `Windows.Devices.Midi2.dll` | **That build could not activate the API**: `EnsureServiceAvailable` throws class-not-registered, JUCE asserts in Debug and falls back to MIDI 1.0 (§2) |
| Windows SDKs | 10.0.19041.0, 10.0.26100.0; project targets 10.0.26100.0, toolset v143 | Meets the ≥ 10.0.20348.0 requirement |

## Open questions / not confirmed

- Whether a full-trust MSIX / Store-packaged app can use the app-local DLL and talk to `midisrv`. Microsoft lists it as ❓ ([S6]).
- The date the in-box API reaches 25H2/26H2 (only "starting in 2027"), and when the metadata joins an official Windows SDK.
- Whether "MIDI 1.0 Basic Loopback" is in-box ([S8]) or a separate preview transport ([S1]). This machine suggests separate.
- C++/WinRT 3.x with JUCE 9.0.6's generation step: expected to work, not built here.
- JUCE's documentation is out of date relative to Microsoft's: "only works on the Canary insiders build", "ensure that
  the installer … installs this SDK package" ([S10] lines 91-117). Its runtime has no 25H2 version check (§2).
- Microsoft's unpublished `0.99.111-preview.17/.18` package references in the samples (§2).

## Sources

- [S1] Release "In-box Preview 17", tag `inbox-preview-17`, 2026-12-14: https://github.com/microsoft/MIDI/releases/tag/inbox-preview-17
- [S2] Release notes "In-box Preview 15" (2026-12-04) and "Preview 16" (2026-12-07): https://github.com/microsoft/MIDI/releases/tag/inbox-preview-15, …/inbox-preview-16
- [S3] Porting a MIDI Library or Framework: https://microsoft.github.io/MIDI/kb/porting-midi-libraries/ (`docs/kb/porting-midi-libraries.md`, `main`)
- [S4] Minimum System Requirements: https://microsoft.github.io/MIDI/kb/minimum-requirements/
- [S5] Release notes "In-box Preview 11" (Go-live agreement, `IsSystemProvided`, app-manifest sample), 2026-10-12: https://github.com/microsoft/MIDI/releases/tag/inbox-preview-11
- [S6] Application Backwards Compatibility: https://microsoft.github.io/MIDI/kb/api-back-compat/
- [S7] Moving from WinRT MIDI 1.0: https://microsoft.github.io/MIDI/kb/moving-from-winrt-midi1-to-wms/
- [S8] Windows MIDI Services Overview: https://microsoft.github.io/MIDI/overview/ (`docs/overview/index.md`)
- [S9] WinRT API Overview: https://microsoft.github.io/MIDI/sdk-overview/ (`docs/sdk-overview/index.md`)
- [S10] JUCE 9.0.6 `modules/JUCE/modules/juce_audio_devices/juce_audio_devices.h:90-122`. Also `extras/Build/CMake/JUCEUtils.cmake:317-329`, `FindWindowsMIDIServices.cmake`, `FindCppwinrt.cmake`, `modules/juce_audio_devices/native/juce_Midi_windows.cpp`
- [S11] Windows 11 release information (updated 2026-12-12): https://learn.microsoft.com/en-us/windows/release-health/windows11-release-information
- [S12] Windows MIDI Services 2026 release – known issues (2026-02-04, updated 2026-04-30): https://devblogs.microsoft.com/windows-music-dev/windows-midi-services-rollout-known-issues-and-workarounds/
- [S13] Release "App SDK Runtime and Tools Release Candidate 4", tag `rc-4`, 2026-04-12: https://github.com/microsoft/MIDI/releases/tag/rc-4
- [S14] `samples/cpp-winrt/detect-midi-services/` (`main_detect_midi_services.cpp`, `.vcxproj`, `packages.config`): https://github.com/microsoft/MIDI/tree/main/samples/cpp-winrt/detect-midi-services
- [S15] `samples/app-manifest/app.manifest`: https://github.com/microsoft/MIDI/blob/main/samples/app-manifest/app.manifest
- [S16] C++/WinRT releases (3.0.260520.1 notes; latest 3.1.261204.4): https://github.com/microsoft/cppwinrt/releases
- [S17] About the MIDI 2.0 Loopback Transport: https://microsoft.github.io/MIDI/kb/virtual-loopback/
- [S18] Tools installer sources: `src/installers/api-and-tools-installer/main-bundle/Bundle.wxs`, `sdk-package/WindowsMidiServicesSdkRedist.wxs` in https://github.com/microsoft/MIDI
- [S19] FAQ for license and forking: https://github.com/microsoft/MIDI/blob/main/FAQ-License-and-Intent.md
- [S20] How to change the API mode: https://microsoft.github.io/MIDI/kb/how-to-change-api-mode/
- [S21] microsoft/MIDI `LICENSE` (MIT): https://github.com/microsoft/MIDI/blob/main/LICENSE
- NuGet package contents: `Builds/nuget/midi2/Windows.Devices.Midi2.0.99.107-preview.15/` (nuspec, README, `build/native/Windows.Devices.Midi2.targets`)
