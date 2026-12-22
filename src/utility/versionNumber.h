// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include "JuceHeader.h"
#include <compare>

struct VersionNumber
{
    int major { 0 };
    int minor { 0 };
    int patch { 0 };

    /**
     * @brief Parse a string in the format we're using (x.y.z) and return
     * the resulting VersionNumber object.
     *
     * @param numberStr
     * @return VersionNumber
     */
    static VersionNumber getVersionNumberFromString (const juce::String& numberStr);
    juce::String toString () const;
    operator juce::String () const { return toString (); }

    auto operator<=> (const VersionNumber&) const = default;
};

namespace juce
{
/** @warning Not actually made by JUCE! */
template <> struct VariantConverter<VersionNumber> final
{
    static VersionNumber fromVar (const juce::var& v)
    {
        return VersionNumber::getVersionNumberFromString (v.toString ());
    }

    static juce::var toVar (const VersionNumber& ver) { return ver.toString (); }
};
} // namespace juce
