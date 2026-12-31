// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "paletteLibrary.h"

#include "utility/logger.h"

PaletteLibrary::PaletteLibrary (juce::File palettesFolder)
: folder { std::move (palettesFolder) }
{
}

std::vector<PaletteLibrary::Entry> PaletteLibrary::scan () const
{
    if (!folder.isDirectory ())
        return {};

    auto files = folder.findChildFiles (juce::File::findFiles, false, "*" + fileExtension);
    std::sort (files.begin (), files.end (),
               [] (const juce::File& a, const juce::File& b)
               { return a.getFileName ().compareNatural (b.getFileName ()) < 0; });

    std::vector<Entry> found;
    for (const auto& file : files)
    {
        const auto spec = PaletteSpec::fromFile (file);
        if (!spec)
        {
            WARN_ ("Palette file " + file.getFullPathName () + " left out: it isn't a <Palette> with a name");
            continue;
        }
        if (PaletteSpec::builtIn (spec->name) != nullptr)
        {
            WARN_ ("Palette file " + file.getFullPathName () + " left out: " + spec->name
                   + " is a built-in palette's name");
            continue;
        }
        const auto sameName = std::find_if (found.begin (), found.end (),
                                            [&] (const Entry& entry) { return entry.name == spec->name; });
        if (sameName != found.end ())
        {
            WARN_ ("Palette file " + file.getFullPathName () + " left out: " + sameName->file.getFileName ()
                   + " already names a palette '" + spec->name + "'");
            continue;
        }
        found.push_back ({ spec->name, file });
    }
    return found;
}

std::optional<PaletteSpec> PaletteLibrary::find (const juce::String& name) const
{
    if (const auto* builtIn = PaletteSpec::builtIn (name))
        return *builtIn;
    for (const auto& entry : scan ())
        if (entry.name == name)
            return PaletteSpec::fromFile (entry.file);
    return std::nullopt;
}

juce::Result PaletteLibrary::saveDefaultCopy () const
{
    if (const auto made = folder.createDirectory (); made.failed ())
        return made;

    auto copy = PaletteSpec::builtInDefault ();
    copy.name = defaultCopyName;
    const auto file = defaultCopyFile ();
    if (!copy.toXml ()->writeTo (file))
        return juce::Result::fail ("Couldn't write " + file.getFullPathName ());
    return juce::Result::ok ();
}

void PaletteLibrary::revealDefaultCopy () const
{
    defaultCopyFile ().revealToUser ();
}

juce::File PaletteLibrary::defaultCopyFile () const
{
    return folder.getChildFile (defaultCopyName + fileExtension);
}

void PaletteLibrary::revealFolder () const
{
    if (const auto made = folder.createDirectory (); made.failed ())
    {
        WARN_ ("Couldn't make the palettes folder " + folder.getFullPathName () + ": " + made.getErrorMessage ());
        return;
    }
    folder.startAsProcess ();
}

#if RUN_UNIT_TESTS
#include "test/test_PaletteLibrary.inl"
#endif
