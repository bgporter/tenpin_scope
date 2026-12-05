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

#include "model/appContext.h"
#include "model/persistentContext.h"
#include "palette.h"

class _10PinLookAndFeel : public juce::LookAndFeel_V4
{
public:
    _10PinLookAndFeel (const AppContext& appContext);

    /**
     * @brief Update the look and feel from the palette.
     */
    void updateFromPalette ();

    void updateFonts ();

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override;

    juce::Font getLabelFont () const;
    juce::Font getValueFont () const;

    const Palette& getPalette () const { return palette; }

    static _10PinLookAndFeel* getFrom (juce::Component& component)
    {
        return dynamic_cast<_10PinLookAndFeel*> (&component.getLookAndFeel ());
    }



private:
    PersistentContext persistentContext;
    Palette palette;

    juce::Typeface::Ptr labelTypeface;
    juce::Typeface::Ptr valueTypeface;
};
