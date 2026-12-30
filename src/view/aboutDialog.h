// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

/// The About box, and the third-party notices it leads to.
namespace aboutDialog
{

/// Shows the app's name, version and copyright, and a way to open the notices: in the standard About panel on macOS,
/// which adds the app's icon, and elsewhere in the system's message box over \c owner's window.
void show (juce::Component& owner);

/// "Version 1.0.0 (57)", or "Version 1.0.0 (local build)" when \c buildNumber is 0.
juce::String versionText (const juce::String& version = JUCE_APPLICATION_VERSION_STRING,
                          int buildNumber             = TENPIN_BUILD_NUMBER);

/// The notices installed with the app: beside the executable, or on macOS in the bundle's Resources.
juce::File noticesFile ();

/// Opens the notices in the system's text viewer, or says that it couldn't.
void openNotices ();

} // namespace aboutDialog
