// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "paletteLibrary.h"

#include "utility/logger.h"
#include "utility/xmlFormat.h"

PaletteLibrary::PaletteLibrary (juce::File palettesFolder)
: folder { std::move (palettesFolder) }
{
}

std::vector<PaletteLibrary::Entry> PaletteLibrary::scan () const
{
    if (!folder.isDirectory ())
        return {};

    auto files = folder.findChildFiles (juce::File::findFiles, false, "*" + fileExtension);
    // without the extension, so that "Ocean" comes before "Ocean (2)": a space sorts before the extension's dot
    std::sort (files.begin (), files.end (),
               [] (const juce::File& a, const juce::File& b)
               { return a.getFileNameWithoutExtension ().compareNatural (b.getFileNameWithoutExtension ()) < 0; });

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

juce::Result PaletteLibrary::saveDefaultCopy (juce::File& saved) const
{
    if (const auto made = folder.createDirectory (); made.failed ())
        return made;

    auto copy = PaletteSpec::builtInDefault ();
    copy.name = nextDefaultCopyName ();
    const auto file = folder.getChildFile (copy.name + fileExtension);
    if (!copy.toXml ()->writeTo (file, oneAttributePerLine ()))
        return juce::Result::fail ("Couldn't write " + file.getFullPathName ());
    saved = file;
    return juce::Result::ok ();
}

juce::String PaletteLibrary::nextDefaultCopyName () const
{
    // the palettes' own names count too: scan leaves out the second palette of a name, whatever its file is called
    juce::StringArray taken;
    for (const auto& file : folder.findChildFiles (juce::File::findFilesAndDirectories, false, "*" + fileExtension))
        taken.add (file.getFileNameWithoutExtension ());
    for (const auto& entry : scan ())
        taken.add (entry.name);

    // ignoring case, as the file systems of macOS and Windows do
    if (!taken.contains (defaultCopyName, true))
        return defaultCopyName;

    juce::int64 highest = 1;
    for (const auto& name : taken)
    {
        if (!name.startsWithIgnoreCase (defaultCopyName + " (") || !name.endsWithChar (')'))
            continue;
        const auto digits = name.substring (defaultCopyName.length () + 2, name.length () - 1);
        // a longer number might not fit, and wasn't given by this function
        if (digits.isNotEmpty () && digits.length () <= 15 && digits.containsOnly ("0123456789"))
            highest = std::max (highest, digits.getLargeIntValue ());
    }
    return defaultCopyName + " (" + juce::String (highest + 1) + ")";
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
