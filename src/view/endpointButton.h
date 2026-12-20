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

#include "palette.h"

/**
 * @brief A button on an endpoint's card, showing a letter or an icon: outlined while off, solid with the symbol
 * knocked out while on, and filled faintly while it is on because of something else. Its owner sets the toggle state;
 * a click does not change it.
 */
class EndpointButton : public juce::Button
{
public:
    explicit EndpointButton (const juce::String& theLetter = {})
    : juce::Button { theLetter }
    , letter { theLetter }
    {
    }

    /// The row's colours: what the button is drawn in, and what it is drawn on.
    void setColours (juce::Colour theData, juce::Colour theBackground)
    {
        data       = theData;
        background = theBackground;
        repaint ();
    }

    /// The icon in place of a letter, drawn in the data colour and, for the knocked-out symbol, in the background's.
    /// \p height is the icon's share of the button's height.
    void setIcons (juce::Image inData, juce::Image inBackground, float height = 0.75f)
    {
        iconScale     = height;
        icon          = std::move (inData);
        knockedOut    = std::move (inBackground);
        repaint ();
    }

    /// In effect because of something else: drawn filled faintly, with a dashed border so it is not told by shade
    /// alone.
    void setEngaged (bool isEngaged)
    {
        if (engaged != isEngaged)
        {
            engaged = isEngaged;
            repaint ();
        }
    }
    bool isEngaged () const { return engaged; }

    /// Without its border, a quieter button: just the symbol, filled behind while the mouse is over it.
    void setOutlined (bool isOutlined) { outlined = isOutlined; }

    void paintButton (juce::Graphics& g, bool highlighted, bool) override
    {
        const auto face = getLocalBounds ().toFloat ().reduced (0.75f);
        const bool on   = getToggleState () && !engaged;
        constexpr float corner { 4.0f };

        if (on)
        {
            g.setColour (data);
            g.fillRoundedRectangle (face, corner);
        }
        else if (engaged)
        {
            g.setColour (engagedFill (data, background));
            g.fillRoundedRectangle (face, corner);
        }
        else if (highlighted)
        {
            g.setColour (data.withAlpha (0.12f));
            g.fillRoundedRectangle (face, corner);
        }

        juce::Path border;
        border.addRoundedRectangle (face, corner);
        g.setColour (!engaged && !on ? data.withAlpha (0.7f) : data);
        if (outlined && engaged)
        {
            juce::Path dashed;
            const float dashes[] { 3.0f, 2.0f };
            juce::PathStrokeType (1.5f).createDashedStroke (dashed, border, dashes, 2);
            g.fillPath (dashed);
        }
        else if (outlined)
            g.strokePath (border, juce::PathStrokeType (1.5f));

        const float size = face.getHeight () * iconScale;
        const auto& image = on ? knockedOut : icon;
        if (image.isValid ())
            g.drawImage (image, face.withSizeKeepingCentre (size, size));
        else
        {
            g.setColour (on ? background : data);
            g.setFont (juce::Font (juce::FontOptions (face.getHeight () * 0.6f, juce::Font::bold)));
            g.drawText (letter, face, juce::Justification::centred, false);
        }
    }

private:
    juce::String letter;
    juce::Image icon;
    juce::Image knockedOut;
    float iconScale { 0.75f };
    juce::Colour data;
    juce::Colour background;
    bool engaged { false };
    bool outlined { true };
};
