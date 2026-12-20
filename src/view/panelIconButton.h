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
 * @brief An icon button in a detail panel's header, drawn as the app header's icons are: on the SVG's own 24 unit
 * grid at kIconSize, so that every icon comes out the same size and weight.
 */
class PanelIconButton : public juce::Button
{
public:
    /**
     * @param title what a screen reader calls it
     * @param svg an icon from assets/images
     */
    PanelIconButton (const juce::String& title, const void* svg, int svgSize)
    : juce::Button { {} }
    , svgData { svg }
    , svgDataSize { static_cast<size_t> (svgSize) }
    {
        setTitle (title);
        lookAndFeelChanged ();
    }

    /// Shows another icon from assets/images.
    void setIcon (const void* svg, int svgSize)
    {
        svgData     = svg;
        svgDataSize = static_cast<size_t> (svgSize);
        lookAndFeelChanged ();
    }

    void lookAndFeelChanged () override
    {
        auto* laf = _10PinLookAndFeel::getFrom (*this);
        if (laf == nullptr)
            return;
        colour = laf->getPalette ().defaultText.get ();
        icon   = juce::Drawable::createFromImageData (svgData, svgDataSize);
        // the fill baked into all the SVGs in assets/images
        icon->replaceColour (juce::Colour (0xFFF3F3F3), colour);
        repaint ();
    }

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override
    {
        if (highlighted || down)
        {
            g.setColour (colour.withAlpha (down ? 0.2f : 0.1f));
            g.fillRoundedRectangle (getLocalBounds ().toFloat (), 4.0f);
        }
        if (icon != nullptr)
            icon->draw (g, isEnabled () ? 1.0f : 0.4f,
                        juce::RectanglePlacement (juce::RectanglePlacement::centred)
                            .getTransformToFit ({ 0.0f, 0.0f, kIconGrid, kIconGrid },
                                                getLocalBounds ().withSizeKeepingCentre (kIconSize, kIconSize)
                                                    .toFloat ()));
    }

    /// How wide and tall the header keeps it.
    static constexpr int kSize { 24 };

private:
    static constexpr int kIconSize { 18 };
    static constexpr float kIconGrid { 24.0f };

    const void* svgData;
    size_t svgDataSize;
    std::unique_ptr<juce::Drawable> icon;
    juce::Colour colour;
};
