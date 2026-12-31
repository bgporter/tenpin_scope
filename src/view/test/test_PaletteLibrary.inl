// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_PaletteLibrary : public TestSuite
{
public:
    Test_PaletteLibrary ()
    : TestSuite ("PaletteLibrary", "View")
    {
    }

    void runTest () override
    {
        setup (
            [this] ()
            {
                folder = juce::File::getSpecialLocation (juce::File::tempDirectory)
                             .getNonexistentChildFile ("palettes", "", false);
            });
        tearDown ([this] () { folder.deleteRecursively (); });

        test ("a missing folder has no palettes",
              [this] ()
              {
                  PaletteLibrary library { folder };
                  expect (library.scan ().empty ());
                  expect (library.find ("Ocean") == std::nullopt);
              });

        test ("palettes are named by their name attribute, in file name order",
              [this] ()
              {
                  write ("b.palette", R"(<Palette name="Alpha"><Dark midi2Value="#f00"/></Palette>)");
                  write ("a.palette", R"(<Palette name="Zulu"><Dark midi2Value="#0f0"/></Palette>)");
                  write ("notes.txt", R"(<Palette name="Text"/>)");
                  const auto found = PaletteLibrary { folder }.scan ();
                  expectEquals (names (found), juce::String ("Zulu,Alpha"));
              });

        test ("an unreadable file, one named Default, and a second of a name are left out",
              [this] ()
              {
                  write ("a.palette", R"(<Palette name="Ocean"><Dark midi2Value="#111"/></Palette>)");
                  write ("b.palette", R"(<Palette name="Ocean"><Dark midi2Value="#222"/></Palette>)");
                  write ("c.palette", R"(<Palette name="Default"><Dark midi2Value="#333"/></Palette>)");
                  write ("d.palette", R"(<Palette><Dark midi2Value="#444"/></Palette>)");
                  write ("e.palette", R"(this is not <xml)");
                  write ("f.palette", R"(<Palette name="Forest"/>)");
                  PaletteLibrary library { folder };
                  expectEquals (names (library.scan ()), juce::String ("Ocean,Forest"));

                  // the first by file name wins
                  const auto ocean = library.find ("Ocean");
                  expect (ocean.has_value () && ocean->dark->getWithDefault ("midi2Value", {}) == "#111");
              });

        test ("Default is the built-in one, whatever the folder holds",
              [this] ()
              {
                  write ("a.palette", R"(<Palette name="Default"><Dark midi2Value="#333"/></Palette>)");
                  const auto found = PaletteLibrary { folder }.find ("Default");
                  expect (found.has_value () && found->dark == PaletteSpec::builtInDefault ().dark);
              });

        test ("High Contrast is built in too, and no file can take its name",
              [this] ()
              {
                  write ("a.palette", R"(<Palette name="High Contrast"><Dark midi2Value="#333"/></Palette>)");
                  PaletteLibrary library { folder };
                  expect (library.scan ().empty ());
                  const auto found = library.find ("High Contrast");
                  expect (found.has_value () && found->dark == PaletteSpec::builtInHighContrast ().dark
                          && found->light == PaletteSpec::builtInHighContrast ().light);
              });

        test ("a file is read again each time it is found",
              [this] ()
              {
                  PaletteLibrary library { folder };
                  write ("ocean.palette", R"(<Palette name="Ocean"><Dark midi2Value="#111"/></Palette>)");
                  expect (library.find ("Ocean")->dark->getWithDefault ("midi2Value", {}) == "#111");
                  write ("ocean.palette", R"(<Palette name="Ocean"><Dark midi2Value="#999"/></Palette>)");
                  expect (library.find ("Ocean")->dark->getWithDefault ("midi2Value", {}) == "#999");
              });

        test ("the saved Default copy is found by its own name with Default's colours",
              [this] ()
              {
                  PaletteLibrary library { folder };
                  expectEquals (saveCopy (library), juce::String ("Default copy.palette"));
                  expect (folder.getChildFile ("Default copy.palette").existsAsFile ());
                  expectEquals (names (library.scan ()), juce::String ("Default copy"));
                  const auto copy = library.find ("Default copy");
                  expect (copy.has_value ());
                  if (!copy)
                      return;
                  const auto& original = PaletteSpec::builtInDefault ();
                  expect (copy->dark == original.dark);
                  expect (copy->light == original.light);
              });

        test ("the saved Default copy has each colour on a line of its own, lined up under the first",
              [this] ()
              {
                  PaletteLibrary library { folder };
                  expectEquals (saveCopy (library), juce::String ("Default copy.palette"));
                  juce::StringArray lines;
                  folder.getChildFile ("Default copy.palette").readLines (lines);
                  int first = 0;
                  while (first < lines.size () && !lines[first].startsWith ("  <Dark "))
                      ++first;
                  const auto count = PaletteSpec::builtInDefault ().dark->size ();
                  expect (count > 1 && first + count <= lines.size ());
                  for (int i = 0; i < count; ++i)
                  {
                      const auto& line = lines[first + i];
                      expect (line.startsWith (i == 0 ? "  <Dark " : "        "), line);
                      expect (line.substring (8, 9) != " ", line);
                      expectEquals (line.retainCharacters ("=").length (), 1, line);
                  }
              });

        test ("a second Default copy is numbered from 2, and leaves the first as it was",
              [this] ()
              {
                  PaletteLibrary library { folder };
                  const juce::String edited { R"(<Palette name="Default copy"><Dark midi2Value="#123"/></Palette>)" };
                  write ("Default copy.palette", edited);
                  expectEquals (saveCopy (library), juce::String ("Default copy (2).palette"));
                  expectEquals (saveCopy (library), juce::String ("Default copy (3).palette"));
                  expectEquals (folder.getChildFile ("Default copy.palette").loadFileAsString (), edited);
                  expectEquals (names (library.scan ()),
                                juce::String ("Default copy,Default copy (2),Default copy (3)"));
              });

        test ("a Default copy is numbered one above the highest there, not in a gap",
              [this] ()
              {
                  PaletteLibrary library { folder };
                  write ("default copy.palette", R"(<Palette name="Mine"/>)");
                  write ("Default copy (9).palette", "not a palette");
                  write ("Default copy (10).palette", R"(<Palette name="Ten"/>)");
                  write ("Default copy (old).palette", R"(<Palette name="Old"/>)");
                  write ("Other (50).palette", R"(<Palette name="Other"/>)");
                  expectEquals (saveCopy (library), juce::String ("Default copy (11).palette"));
              });

        test ("a Default copy avoids the name of a palette whose file was renamed",
              [this] ()
              {
                  PaletteLibrary library { folder };
                  write ("Mine.palette", R"(<Palette name="Default copy"/>)");
                  write ("Yours.palette", R"x(<Palette name="Default copy (4)"/>)x");
                  expectEquals (saveCopy (library), juce::String ("Default copy (5).palette"));
                  expect (library.find ("Default copy (5)").has_value ());
              });
    }

private:
    /// The name of the file it saved, or nothing if it failed.
    static juce::String saveCopy (const PaletteLibrary& library)
    {
        juce::File saved;
        return library.saveDefaultCopy (saved).wasOk () ? saved.getFileName () : juce::String {};
    }

    void write (const juce::String& fileName, const juce::String& text)
    {
        folder.createDirectory ();
        folder.getChildFile (fileName).replaceWithText (text);
    }

    static juce::String names (const std::vector<PaletteLibrary::Entry>& entries)
    {
        juce::StringArray result;
        for (const auto& entry : entries)
            result.add (entry.name);
        return result.joinIntoString (",");
    }

    juce::File folder;
};

static Test_PaletteLibrary testPaletteLibrary;
