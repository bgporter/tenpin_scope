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

#include "paletteSpec.h"

#include <PaletteData.h>

namespace
{
const juce::Identifier paletteTag { "Palette" };
const juce::Identifier darkTag { "Dark" };
const juce::Identifier lightTag { "Light" };
const juce::Identifier nameAttribute { "name" };

/// The colours of a `<Dark>` or `<Light>` element, in the order written; none if the element is missing.
std::optional<juce::NamedValueSet> readSet (const juce::XmlElement& palette, const juce::Identifier& tag)
{
    const auto* element = palette.getChildByName (tag);
    if (element == nullptr)
        return std::nullopt;
    juce::NamedValueSet colours;
    for (int i = 0; i < element->getNumAttributes (); ++i)
        colours.set (element->getAttributeName (i), element->getAttributeValue (i));
    return colours;
}
} // namespace

Appearance PaletteSpec::setShownIn (Appearance shown) const
{
    if (shown == Appearance::light)
        return light || !dark ? Appearance::light : Appearance::dark;
    return dark || !light ? Appearance::dark : Appearance::light;
}

const juce::NamedValueSet* PaletteSpec::setFor (Appearance shown) const
{
    const auto& set = setShownIn (shown) == Appearance::light ? light : dark;
    return set ? &*set : nullptr;
}

std::optional<PaletteSpec> PaletteSpec::fromXml (const juce::XmlElement& xml)
{
    if (!xml.hasTagName (paletteTag))
        return std::nullopt;
    PaletteSpec spec { xml.getStringAttribute (nameAttribute).trim (), readSet (xml, darkTag),
                       readSet (xml, lightTag) };
    if (spec.name.isEmpty ())
        return std::nullopt;
    return spec;
}

std::optional<PaletteSpec> PaletteSpec::fromFile (const juce::File& file)
{
    const auto xml = juce::parseXML (file);
    return xml != nullptr ? fromXml (*xml) : std::nullopt;
}

std::unique_ptr<juce::XmlElement> PaletteSpec::toXml () const
{
    auto xml = std::make_unique<juce::XmlElement> (paletteTag);
    xml->setAttribute (nameAttribute, name);
    for (const auto& [tag, colours] : { std::pair { darkTag, &dark }, std::pair { lightTag, &light } })
    {
        if (!colours->has_value ())
            continue;
        auto* element = xml->createNewChildElement (tag);
        for (const auto& colour : **colours)
            element->setAttribute (colour.name, colour.value.toString ());
    }
    return xml;
}

namespace
{
/// A built-in palette from the app's binary data, which always reads: it is part of the app.
PaletteSpec readBuiltIn (const char* data, int size, const juce::String& name)
{
    const auto xml = juce::parseXML (juce::String::fromUTF8 (data, size));
    auto read      = xml != nullptr ? PaletteSpec::fromXml (*xml) : std::nullopt;
    jassert (read.has_value () && read->name == name && read->dark && read->light);
    return read.value_or (PaletteSpec { name, juce::NamedValueSet {}, juce::NamedValueSet {} });
}
} // namespace

const PaletteSpec& PaletteSpec::builtInDefault ()
{
    static const PaletteSpec spec =
        readBuiltIn (PaletteData::Default_palette, PaletteData::Default_paletteSize, defaultName);
    return spec;
}

const PaletteSpec& PaletteSpec::builtInHighContrast ()
{
    static const PaletteSpec spec =
        readBuiltIn (PaletteData::HighContrast_palette, PaletteData::HighContrast_paletteSize, highContrastName);
    return spec;
}

const std::vector<const PaletteSpec*>& PaletteSpec::builtIns ()
{
    static const std::vector<const PaletteSpec*> all { &builtInDefault (), &builtInHighContrast () };
    return all;
}

const PaletteSpec* PaletteSpec::builtIn (const juce::String& name)
{
    for (const auto* spec : builtIns ())
        if (spec->name == name)
            return spec;
    return nullptr;
}

#if RUN_UNIT_TESTS
#include "test/test_PaletteSpec.inl"
#endif
