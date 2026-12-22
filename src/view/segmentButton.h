// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
