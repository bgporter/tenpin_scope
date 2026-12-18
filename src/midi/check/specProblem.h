/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.
 */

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
