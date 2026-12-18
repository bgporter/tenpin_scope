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
