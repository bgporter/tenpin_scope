// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

/**
 * @brief How one labelled value reads: its styled text, and that text laid out on a line.
 */
namespace valueText
{
/// The text of one labelled value: "label: value", label and value in their own fonts and colours; the colon is
/// part of the label.
juce::AttributedString labeledText (const juce::String& label, juce::Colour labelColour, const juce::String& value,
                                    juce::Colour valueColour, const juce::Font& labelFont,
                                    const juce::Font& valueFont);

/**
 * @brief As labeledText (), for a value that is bits written in binary: the digits \c badBits marks, bit 0 being the
 * last one, are underlined in \c badColour. Spaces in \c bits are not digits. It measures the same as labeledText ().
 */
juce::AttributedString bitsText (const juce::String& label, juce::Colour labelColour, const juce::String& bits,
                                 juce::uint32 badBits, juce::Colour bitColour, juce::Colour badColour,
                                 const juce::Font& labelFont, const juce::Font& valueFont);

/// Lays out labelled text on one unbroken line.
juce::TextLayout singleLineLayout (const juce::AttributedString& text);
} // namespace valueText
