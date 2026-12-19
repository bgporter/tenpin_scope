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

#include "lookAndFeel.h"

_10PinLookAndFeel::_10PinLookAndFeel (const AppContext& appContext, juce::File palettesFolder)
: persistentContext { appContext }
, library { std::move (palettesFolder) }
{
    showChosenPalette ();
    juce::Desktop::getInstance ().addDarkModeSettingListener (this);

    // for now, fonts are hardcoded.
    updateFonts ();

    // text that doesn't fit is cut short with an ellipsis, never squeezed narrower: this is the default for every
    // label and button that doesn't set its own
    juce::Font::setDefaultMinimumHorizontalScaleFactor (1.0f);
}

_10PinLookAndFeel::~_10PinLookAndFeel ()
{
    juce::Desktop::getInstance ().removeDarkModeSettingListener (this);
}

const Palette& _10PinLookAndFeel::paletteFor (juce::Component& component)
{
    if (const auto* laf = getFrom (component))
        return laf->getPalette ();
    static const Palette defaultPalette;
    return defaultPalette;
}

void _10PinLookAndFeel::choosePalette (const juce::String& name)
{
    if (shown.overridden)
        persistentContext.contrastOverrideOff = true;
    persistentContext.paletteName = name;
    showChosenPalette ();
}

void _10PinLookAndFeel::chooseAppearance (Appearance appearance)
{
    persistentContext.appearance = appearance;
    showChosenPalette ();
}

void _10PinLookAndFeel::darkModeSettingChanged ()
{
    if (getAppearance () == Appearance::matchSystem)
        showChosenPalette ();
}

void _10PinLookAndFeel::showChosenPalette ()
{
    systemWantsMoreContrast = systemContrast::wantsMore ();
    shown = paletteChoice::shownPalette (systemWantsMoreContrast, persistentContext.paletteName.get (),
                                         persistentContext.contrastOverrideOff.get ());
    auto spec = library.find (shown.name);
    if (!spec)
    {
        WARN_ ("Palette '" + shown.name + "' not found; showing Default");
        spec  = PaletteSpec::builtInDefault ();
        shown = { spec->name, false };
    }
    palette.show (*spec, shownAppearance (getAppearance (), juce::Desktop::getInstance ().isDarkModeActive ()));
    updateFromPalette ();

    // every window redraws, and each component picks up the colours it keeps
    auto& desktop = juce::Desktop::getInstance ();
    for (int i = 0; i < desktop.getNumComponents (); ++i)
        if (auto* window = desktop.getComponent (i))
            window->sendLookAndFeelChange ();
}

void _10PinLookAndFeel::updateFromPalette ()
{
    setColourScheme ({ palette.windowBackground.get (), palette.widgetBackground.get (), palette.menuBackground.get (),
                       palette.outline.get (), palette.defaultText.get (), palette.defaultFill.get (),
                       palette.highlightedText.get (), palette.highlightedFill.get (), palette.menuText.get () });

    setColour (juce::ComboBox::backgroundColourId, palette.widgetBackground.get ());
    setColour (juce::ComboBox::textColourId, palette.menuText.get ());
    setColour (juce::ToggleButton::textColourId, palette.menuText.get ());
    setColour (juce::ToggleButton::tickColourId, palette.menuText.get ());
    // text buttons sit on widgetBackground when off and highlightedFill when on; each has its own text colour.
    setColour (juce::TextButton::textColourOffId, palette.menuText.get ());
    setColour (juce::TextButton::textColourOnId, palette.highlightedText.get ());
    // JUCE draws the thumb in defaultFill, which in a dark set is too close to the backgrounds to be seen on them
    setColour (juce::ScrollBar::thumbColourId, palette.scrollThumb.get ());
    // and JUCE's caret is defaultFill, which is too close to widgetBackground to be seen on it
    setColour (juce::CaretComponent::caretColourId, palette.menuText.get ());
}

void _10PinLookAndFeel::updateFonts ()
{
    // Labels use IBM Plex Sans at its Condensed/Bold corner (wdth range is [75, 100], with
    // 75 == Condensed; wght range is [100, 700], with 700 == Bold), matching the static
    // IBMPlexSans_Condensed-Bold.ttf this replaced.
    auto labelBase = juce::Typeface::createSystemTypefaceFor (FontData::IBMPlexSansVariableFont_wdthwght_ttf,
                                                              FontData::IBMPlexSansVariableFont_wdthwght_ttfSize);
    labelTypeface = labelBase->cloneWithVariableSettings (
        std::array { juce::FontVariableSetting ("wdth", 75.f), juce::FontVariableSetting ("wght", 700.f) });

    // Values use Fira Code at Bold (wght == 700), matching the static FiraCode-Bold.ttf this replaced.
    auto valueBase =
        juce::Typeface::createSystemTypefaceFor (FontData::FiraCodeVariableFont_wght_ttf, FontData::FiraCodeVariableFont_wght_ttfSize);
    valueTypeface = valueBase->cloneWithVariableSettings (std::array { juce::FontVariableSetting ("wght", 700.f) });
}

juce::Typeface::Ptr _10PinLookAndFeel::getTypefaceForFont (const juce::Font& f)
{
    if (f.getTypefaceName ().containsIgnoreCase ("Monospace"))
        return valueTypeface;
    return labelTypeface;
}

juce::Font _10PinLookAndFeel::getLabelFont () const
{
    juce::FontOptions options (labelTypeface);
    return juce::Font (options.withHeight (persistentContext.eventViewContext.textHeight));
}

juce::Font _10PinLookAndFeel::getMonospaceFont () const
{
    return juce::Font (juce::FontOptions { "Fira Code", 15.f, juce::Font::FontStyleFlags::plain });
}

juce::Font _10PinLookAndFeel::getValueFont () const
{
    juce::FontOptions options (valueTypeface);
    return juce::Font (options.withHeight (persistentContext.eventViewContext.textHeight));
}
