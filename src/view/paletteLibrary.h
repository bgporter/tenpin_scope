// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

#include <optional>
#include <vector>

#include "paletteSpec.h"

/**
 * @brief Where palettes come from: the built-in Default and High Contrast, and the `*.palette` files in the Palettes
 * folder of the app's data directory. Nothing is kept between calls: each reads the folder again, so a file added or
 * changed while the app runs shows the next time it is asked for.
 */
class PaletteLibrary
{
public:
    explicit PaletteLibrary (juce::File palettesFolder);

    const juce::File& getFolder () const { return folder; }

    /// One palette found in the folder.
    struct Entry
    {
        juce::String name;
        juce::File file;
    };

    /**
     * @brief The palettes in the folder, in the order of their file names. A file that can't be read, one named as a
     * built-in palette is, and one whose name an earlier file (by file name) already has are each left out with a
     * warning in the log.
     */
    std::vector<Entry> scan () const;

    /// The palette with this name: a built-in one, or one read again from its file; none if it isn't there.
    std::optional<PaletteSpec> find (const juce::String& name) const;

    /**
     * @brief Write the built-in Default, every colour of both sets, to a new file in the folder (making the folder if
     * needed), and set `saved` to that file. The file and the palette in it are both called "Default copy" or, when a
     * file or palette there already is, "Default copy (n)": n is one more than the highest there, from 2. Never
     * replaces a file.
     */
    juce::Result saveDefaultCopy (juce::File& saved) const;

    /// Show the folder in the Finder (or the platform's file browser), making it first if needed.
    void revealFolder () const;

    static const inline juce::String fileExtension { ".palette" };
    static const inline juce::String defaultCopyName { "Default copy" };

private:
    /// The name for the next copy of Default, which no file or palette in the folder has.
    juce::String nextDefaultCopyName () const;

    juce::File folder;
};
