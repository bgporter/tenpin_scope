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

#include <JuceHeader.h>

#include "lookAndFeel.h"
#include "palette.h"

/**
 * @brief One segment of a segmented control: a toggle button that draws its slice of the control's frame, rounded
 * only at the ends its connected edges leave open, and is filled while it is the one chosen.
 */
class SegmentButton : public juce::TextButton
{
public:
    using juce::TextButton::TextButton;

    void paintButton (juce::Graphics& g, bool highlighted, bool) override
    {
        const auto& palette = _10PinLookAndFeel::paletteFor (*this);
        const bool first    = !isConnectedOnLeft ();
        const bool last     = !isConnectedOnRight ();
        // the frame runs past a joined edge, out of sight, so no line is drawn across the join
        auto frame = getLocalBounds ().toFloat ().reduced (0.5f);
        if (!first)
            frame.setLeft (frame.getX () - kCorner * 2.0f);
        if (!last)
            frame.setRight (frame.getRight () + kCorner * 2.0f);
        g.setColour (palette.widgetBackground.get ());
        g.fillRoundedRectangle (frame, kCorner);
        g.setColour (palette.divider.get ());
        g.drawRoundedRectangle (frame, kCorner, 1.0f);

        const bool chosen = getToggleState ();
        if (chosen || highlighted)
        {
            const juce::Colour fill = chosen ? palette.highlightedFill.get () : palette.defaultText.get ();
            g.setColour (chosen ? fill : fill.withAlpha (0.1f));
            g.fillRoundedRectangle (getLocalBounds ().toFloat ().reduced (2.0f), kCorner - 2.0f);
        }
        g.setColour (chosen ? palette.highlightedText.get () : palette.secondaryText.get ());
        g.setFont (getLookAndFeel ().getTextButtonFont (*this, getHeight ()));
        g.drawText (getButtonText (), getLocalBounds (), juce::Justification::centred, false);
    }

private:
    static constexpr float kCorner { 6.0f };
};
