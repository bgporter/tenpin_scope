// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "versionNumber.h"

VersionNumber VersionNumber::getVersionNumberFromString (const juce::String& numberStr)
{
    const auto versionStrings { juce::StringArray::fromTokens (numberStr, ".", {}) };

    if (versionStrings.size () >= 3)
    {
        return {
            versionStrings[0].getIntValue (), // Major
            versionStrings[1].getIntValue (), // Minor
            versionStrings[2].getIntValue ()  // Patch
        };
    }

    return { 0, 0, 0 };
}

juce::String VersionNumber::toString () const
{
    auto verStr { juce::String (major) };
    verStr << "." << juce::String (minor) << "." << juce::String (patch);
    return verStr;
}