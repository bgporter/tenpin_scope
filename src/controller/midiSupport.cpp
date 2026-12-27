// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

// ahead of JUCE, whose names would otherwise clash with those in the Windows headers
#ifdef _WIN32
    #ifndef NOMINMAX
        #define NOMINMAX
    #endif
    #include <windows.h>

    #include <winrt/Windows.Devices.Midi2.h>
#endif

#include "midiSupport.h"

namespace midiSupport
{

Problem problemIn (const Facts& facts)
{
    // Windows 11 25H2. Asked first: a copy of the API can load on older versions, where it is not supported
    constexpr int firstSupportedBuild { 26200 };
    if (facts.windowsBuild < firstSupportedBuild)
        return Problem::windowsTooOld;
    if (facts.inUse)
        return Problem::none;
    if (!facts.apiPresent)
        return Problem::apiMissing;
    return facts.legacyMode ? Problem::legacyMode : Problem::serviceUnavailable;
}

juce::String messageFor (Problem problem)
{
    const juce::String needs { "10-Pin Scope needs Windows MIDI Services to work with MIDI 2.0. " };
    switch (problem)
    {
        case Problem::none: break;
        case Problem::windowsTooOld:
            return needs + "It is part of Windows 11, version 25H2 and later, and this PC has an older version.\n\n"
                           "Update Windows, then open 10-Pin Scope again.";
        case Problem::apiMissing:
            return needs + "A file that it uses, Windows.Devices.Midi2.dll, is missing from the app's folder.\n\n"
                           "Install 10-Pin Scope again.";
        case Problem::legacyMode:
            return needs + "This PC is set to use the older Windows MIDI system instead (Legacy API mode).\n\n"
                           "To change that, follow Microsoft's instructions, then open 10-Pin Scope again.";
        case Problem::serviceUnavailable:
            return needs + "It is turned off on this PC, could not start, or has not arrived yet in a Windows "
                           "update.\n\n"
                           "Install the latest Windows updates and restart the PC. If that does not help, check in "
                           "Services that Windows MIDI Service is not disabled.";
    }
    return {};
}

Link linkFor (Problem problem)
{
    if (problem == Problem::legacyMode)
        return { "Microsoft's instructions", "https://microsoft.github.io/MIDI/kb/how-to-change-api-mode/" };
    return {};
}

#if JUCE_WINDOWS
namespace
{
int windowsBuild ()
{
    // the documented version functions answer with an older Windows for an app whose manifest does not name this one
    using GetVersion = LONG (WINAPI*) (OSVERSIONINFOW*);
    const auto getVersion
        = reinterpret_cast<GetVersion> (GetProcAddress (GetModuleHandleW (L"ntdll.dll"), "RtlGetVersion"));
    OSVERSIONINFOW info {};
    info.dwOSVersionInfoSize = sizeof (info);
    return getVersion != nullptr && getVersion (&info) == 0 ? static_cast<int> (info.dwBuildNumber) : 0;
}

/// Finds out why JUCE could not use Windows MIDI Services.
void explain (Facts& facts)
{
    namespace midi2 = winrt::Windows::Devices::Midi2;
    try
    {
        const auto mode  = midi2::MidiApi::GetCurrentlySelectedApiMode ();
        facts.apiPresent = true;
        facts.legacyMode = mode == midi2::MidiApiMode::LegacyMode;
    }
    catch (const winrt::hresult_error& e)
    {
        // only a class that could not be found means that the DLL is not there
        facts.apiPresent = e.code () != winrt::hresult { REGDB_E_CLASSNOTREG };
    }
}
} // namespace

Problem check ()
{
    Facts facts;
    facts.windowsBuild = windowsBuild ();
    facts.inUse        = juce::ump::Endpoints::getInstance ()->getBackend () == juce::ump::Backend::wms;
    if (!facts.inUse)
        explain (facts);
    return problemIn (facts);
}
#else
Problem check ()
{
    return Problem::none;
}
#endif

} // namespace midiSupport

#if RUN_UNIT_TESTS
#include "test/test_MidiSupport.inl"
#endif
