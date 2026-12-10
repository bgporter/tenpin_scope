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
#include <ImageData.h>

#include "lookAndFeel.h"
#include "palette.h"
#include "model/appContext.h"
#include "model/detailChoice.h"

/**
 * @brief The close icon at the right-hand end of the detail panel's header: hides the panel, whatever it shows.
 */
class PanelCloseButton : public juce::ImageButton
{
public:
    explicit PanelCloseButton (AppContext& theAppContext)
    : appContext { theAppContext }
    {
        setTitle ("Hide the detail panel");
        setTooltip ("Hide the detail panel");
        onClick = [this] { DetailChoice { appContext }.hide (); };
        lookAndFeelChanged ();
    }

    void lookAndFeelChanged () override
    {
        auto* laf = _10PinLookAndFeel::getFrom (*this);
        if (laf == nullptr)
            return;
        // drawn at twice its size, so it stays sharp on a high-density display
        const auto image = renderSvgWithColor (ImageData::close_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svg,
                                               ImageData::close_24dp_F3F3F3_FILL0_wght400_GRAD0_opsz24_svgSize,
                                               juce::Colour (0xFFF3F3F3), laf->getPalette ().defaultText.get (), 48);
        setImages (false, true, true,
                   image, 0.7f, juce::Colours::transparentBlack,
                   image, 1.0f, juce::Colours::transparentBlack,
                   image, 1.0f, juce::Colours::transparentBlack);
    }

    /// How wide the header keeps it: a square as tall as the header's contents.
    static constexpr int kSize { 20 };

private:
    AppContext appContext;
};
