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

#include "palette.h"

Palette::Palette ()
: cello::Object { type.toString (), nullptr }
{
    show (PaletteSpec::builtInDefault (), Appearance::dark);
}

void Palette::show (const PaletteSpec& spec, Appearance shown)
{
    juce::ValueTree tree { *this };
    // drop colours only the previous palette defined, so no reference finds a stale one
    tree.removeAllProperties (nullptr);
    // Default fills in for the set that shows: a palette with only a dark set is dark in both appearances
    const auto set = spec.setShownIn (shown);
    for (const auto* colours : { PaletteSpec::builtInDefault ().setFor (set), spec.setFor (set) })
        if (colours != nullptr)
            for (const auto& colour : *colours)
                tree.setProperty (colour.name, colour.value, nullptr);
    deriveLabels (spec.setFor (set));
    // Default's outline is chosen for Default's backgrounds; a palette that leaves it out uses its own text colour,
    // which it already makes stand out on them
    const auto* written = spec.setFor (set);
    if (spec.name != PaletteSpec::defaultName && (written == nullptr || !written->contains ("focusOutline")))
        focusOutline = PaletteColor { "defaultText" };
    // likewise Default's placeholder colour is chosen for Default's widgetBackground in each set; a palette
    // that leaves it out uses its own secondaryText, as placeholders always did
    if (spec.name != PaletteSpec::defaultName && (written == nullptr || !written->contains ("placeholderText")))
        placeholderText = PaletteColor { "secondaryText" };
    // and Default's quieter warning label is a step of Default's own warning colour
    if (spec.name != PaletteSpec::defaultName && (written == nullptr || !written->contains ("warningLabel")))
        warningLabel = PaletteColor { "warningText" };
    // and Default's scrollbar thumb is chosen for Default's backgrounds
    if (spec.name != PaletteSpec::defaultName && (written == nullptr || !written->contains ("scrollThumb")))
        scrollThumb = PaletteColor { "defaultFill" };
}

void Palette::deriveLabels (const juce::NamedValueSet* written)
{
    if (written == nullptr)
        return;
    const juce::Colour background = deepBackground.get ();
    for (const auto* kind : rowKinds)
    {
        const juce::Identifier value { juce::String (kind) + "Value" };
        const juce::Identifier label { juce::String (kind) + "Label" };
        if (!written->contains (value) || written->contains (label))
            continue;
        const auto blended = resolve (value).interpolatedWith (background, labelBlend);
        setattr (label, PaletteColor { "#" + blended.toDisplayString (false) });
    }
}

juce::Colour Palette::resolve (const juce::Identifier& name) const
{
    return checkReference (getattr (name, PaletteColor {}));
}

juce::Colour Palette::statusColour (StatusLevel level, juce::Colour otherwise) const
{
    switch (level)
    {
        case StatusLevel::warning: return warningText.get ();
        case StatusLevel::error: return errorText.get ();
        case StatusLevel::none: break;
    }
    return otherwise;
}

#if RUN_UNIT_TESTS
#include "test/test_Palette.inl"
#endif
