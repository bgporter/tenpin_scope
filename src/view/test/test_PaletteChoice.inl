// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_PaletteChoice : public TestSuite
{
public:
    Test_PaletteChoice ()
    : TestSuite ("PaletteChoice", "View")
    {
    }

    void runTest () override
    {
        using paletteChoice::shownPalette;

        test ("Default shows as High Contrast while the system asks for more contrast",
              [this] ()
              {
                  const auto shown = shownPalette (true, PaletteSpec::defaultName, false);
                  expectEquals (shown.name, PaletteSpec::highContrastName);
                  expect (shown.overridden);
              });

        test ("once the user turns the override off, the chosen palette shows whatever the system asks",
              [this] ()
              {
                  for (const bool systemWants : { true, false })
                  {
                      const auto shown = shownPalette (systemWants, PaletteSpec::defaultName, true);
                      expectEquals (shown.name, PaletteSpec::defaultName);
                      expect (!shown.overridden);
                  }
              });

        test ("the chosen palette shows while the system doesn't ask for more contrast",
              [this] ()
              {
                  const auto shown = shownPalette (false, PaletteSpec::defaultName, false);
                  expectEquals (shown.name, PaletteSpec::defaultName);
                  expect (!shown.overridden);
              });

        test ("any other chosen palette shows, whatever the system asks and whether or not the override is off",
              [this] ()
              {
                  for (const juce::String saved : { juce::String ("Ocean"), PaletteSpec::highContrastName })
                      for (const bool systemWants : { true, false })
                          for (const bool turnedOff : { true, false })
                          {
                              const auto shown = shownPalette (systemWants, saved, turnedOff);
                              expectEquals (shown.name, saved);
                              expect (!shown.overridden);
                          }
              });
    }
};

static Test_PaletteChoice testPaletteChoice;
