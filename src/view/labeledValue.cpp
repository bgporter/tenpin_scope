// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "labeledValue.h"

#include "lookAndFeel.h"
#include "labeledText.h"

namespace
{
// Hardcoded defaults — will be replaced with AppContext/PersistentContext lookups.
constexpr float kFontSize       = 13.0f;

/// How far below the middle of its box a value's baseline goes. It comes from both fonts, whichever of them a value's
/// text uses, so that every value in a row stands on the same line.
float baselineBelowMiddleFor (const juce::LookAndFeel& lookAndFeel)
{
    const auto& lnf    = dynamic_cast<const _10PinLookAndFeel&> (lookAndFeel);
    const auto label   = lnf.getLabelFont ();
    const auto value   = lnf.getValueFont ();
    const auto ascent  = juce::jmax (label.getAscent (), value.getAscent ());
    const auto descent = juce::jmax (label.getDescent (), value.getDescent ());
    return (ascent - descent) * 0.5f;
}
} // namespace

LabeledValue::LabeledValue (AppContext& /* ctx */, juce::StringRef label, juce::Colour labelColor,
                            juce::StringRef value, juce::Colour valueColor)
: baselineBelowMiddle { baselineBelowMiddleFor (getLookAndFeel ()) }
{
    auto& lnf = dynamic_cast<_10PinLookAndFeel&> (getLookAndFeel ());
    text      = valueText::singleLineLayout (valueText::labeledText (
        juce::String (label), labelColor, juce::String (value), valueColor, lnf.getLabelFont (), lnf.getValueFont ()));
}

LabeledValue::LabeledValue (const juce::AttributedString& styled)
: text { valueText::singleLineLayout (styled) }
, baselineBelowMiddle { baselineBelowMiddleFor (getLookAndFeel ()) }
{
}

void LabeledValue::paint (juce::Graphics& g)
{
    // a line break has no line to draw
    if (text.getNumLines () == 0)
        return;
    const auto bounds = getLocalBounds ().toFloat ();
    const auto top    = bounds.getCentreY () + baselineBelowMiddle - text.getLine (0).lineOrigin.y;
    text.draw (g, bounds.withY (top).withHeight (text.getHeight ()));
}

#if RUN_UNIT_TESTS
#include "test/test_LabeledValue.inl"
#endif
