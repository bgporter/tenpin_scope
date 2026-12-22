// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <vector>

#include <JuceHeader.h>

namespace scope
{

/**
 * @brief One way something a device sent breaks a rule about a field of a message. A rule about the bits of a packet is
 * a UmpSpecProblem.
 */
struct SpecProblem
{
    /// What is wrong, in a few words: "reserved device ID".
    juce::String what;
    /// Where the rule is: a section number, such as "5.2.1", or a part such as "Appendix E".
    juce::String section;
    /// The document it is in, such as "M2-101".
    juce::String document;

    /// All three, for the detail panel: "reserved device ID (M2-101 §5.2.1)".
    juce::String cited () const
    {
        const auto mark = juce::CharacterFunctions::isDigit (section[0]) ? juce::String::fromUTF8 ("\xc2\xa7")
                                                                         : juce::String ();
        return what + " (" + document + " " + mark + section + ")";
    }

    bool operator== (const SpecProblem&) const = default;
};

using SpecProblems = std::vector<SpecProblem>;

/// Each problem as cited (), in order.
inline juce::StringArray citations (const SpecProblems& problems)
{
    juce::StringArray cited;
    for (const auto& problem : problems)
        cited.add (problem.cited ());
    return cited;
}

} // namespace scope
