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

#include "labeledText.h"

namespace valueText
{

juce::AttributedString labeledText (const juce::String& label, juce::Colour labelColour, const juce::String& value,
                                    juce::Colour valueColour, const juce::Font& labelFont, const juce::Font& valueFont)
{
    juce::AttributedString text;
    if (label.isNotEmpty ())
    {
        text.append (label, labelFont, labelColour);
        // a label alone gets no colon
        if (value.isNotEmpty ())
            text.append (": ", labelFont, labelColour);
    }
    if (value.isNotEmpty ())
        text.append (value, valueFont, valueColour);
    return text;
}

juce::AttributedString bitsText (const juce::String& label, juce::Colour labelColour, const juce::String& bits,
                                 juce::uint32 badBits, juce::Colour bitColour, juce::Colour badColour,
                                 const juce::Font& labelFont, const juce::Font& valueFont)
{
    auto text = labeledText (label, labelColour, {}, bitColour, labelFont, valueFont);
    if (label.isNotEmpty ())
        text.append (": ", labelFont, labelColour);

    auto underlined = valueFont;
    underlined.setUnderline (true);

    int bit = 0;
    for (auto c : bits)
        if (c == '0' || c == '1')
            ++bit;

    // one run for each stretch of characters drawn alike
    juce::String run;
    bool runIsBad    = false;
    const auto flush = [&] ()
    {
        if (run.isNotEmpty ())
            text.append (run, runIsBad ? underlined : valueFont, runIsBad ? badColour : bitColour);
        run.clear ();
    };
    for (auto c : bits)
    {
        bool bad = false;
        if (c == '0' || c == '1')
            bad = ((badBits >> --bit) & 1u) != 0;
        if (bad != runIsBad)
        {
            flush ();
            runIsBad = bad;
        }
        run << juce::String::charToString (c);
    }
    flush ();
    return text;
}

juce::TextLayout singleLineLayout (const juce::AttributedString& text)
{
    constexpr float veryLargeWidth = 10000.0f;
    juce::TextLayout layout;
    layout.createLayout (text, veryLargeWidth);
    return layout;
}

} // namespace valueText
