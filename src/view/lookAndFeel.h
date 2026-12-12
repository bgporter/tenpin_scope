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
#include "paletteChoice.h"
#include "utility/systemContrast.h"
#include "palette.h"
#include "paletteLibrary.h"

/**
 * @brief The app's look-and-feel: its fonts, and the colours of the chosen palette in the chosen appearance. Choosing
 * either, or the operating system switching between light and dark while the appearance is Match System, redraws
 * every window at once.
 */
class _10PinLookAndFeel : public juce::LookAndFeel_V4,
                          private juce::DarkModeSettingListener
{
public:
    /**
     * @param appContext where the chosen palette's name and the appearance are kept
     * @param palettesFolder where `.palette` files are found
     */
    _10PinLookAndFeel (const AppContext& appContext, juce::File palettesFolder);
    ~_10PinLookAndFeel () override;

    /**
     * @brief Update the look and feel from the palette.
     */
    void updateFromPalette ();

    void updateFonts ();

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font& f) override;

    juce::Font getLabelFont () const;
    juce::Font getValueFont () const;
    /// The font for JSON and other text shown as written, before it is sized.
    juce::Font getMonospaceFont () const;

    const Palette& getPalette () const { return palette; }

    static _10PinLookAndFeel* getFrom (juce::Component& component)
    {
        return dynamic_cast<_10PinLookAndFeel*> (&component.getLookAndFeel ());
    }

    static const _10PinLookAndFeel* getFrom (const juce::Component& component)
    {
        return dynamic_cast<const _10PinLookAndFeel*> (&component.getLookAndFeel ());
    }

    /// The palette this component is drawn in: its look-and-feel's, or Default's dark set where that isn't this
    /// class (as in unit tests).
    static const Palette& paletteFor (juce::Component& component);

    /// @name Choosing colours
    ///@{
    const PaletteLibrary& getPaletteLibrary () const { return library; }
    /// The palette shown: the chosen one's name, High Contrast's while the contrast override puts it in Default's
    /// place, or Default's when the chosen one can't be found.
    const juce::String& getShownPaletteName () const { return shown.name; }
    /// True while High Contrast shows in place of the chosen Default because the system asks for more contrast.
    bool isContrastOverridden () const { return shown.overridden; }
    Appearance getAppearance () const { return persistentContext.appearance.get (); }

    /// Show the palette with this name, reading its file again even if it is already shown. Choosing any palette
    /// while the contrast override is on turns the override off, for good.
    void choosePalette (const juce::String& name);
    void chooseAppearance (Appearance appearance);
    ///@}

private:
    /// Show the chosen palette in the appearance shown now, and redraw every window.
    void showChosenPalette ();
    void darkModeSettingChanged () override;

    PersistentContext persistentContext;
    PaletteLibrary library;
    Palette palette;
    /// The palette shown, and whether the contrast override put it there.
    paletteChoice::Shown shown;
    /// The system's increased-contrast setting when the palette was last shown.
    bool systemWantsMoreContrast { false };
    /// Shows the palette again when the system's increased-contrast setting changes. The notice also comes for other
    /// display settings, which change nothing here.
    systemContrast::Watcher contrastWatcher { [this]
                                              {
                                                  if (systemContrast::wantsMore () != systemWantsMoreContrast)
                                                      showChosenPalette ();
                                              } };

    juce::Typeface::Ptr labelTypeface;
    juce::Typeface::Ptr valueTypeface;
};
