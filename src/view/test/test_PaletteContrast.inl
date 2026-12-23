// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_PaletteContrast : public TestSuite
{
public:
    Test_PaletteContrast ()
    : TestSuite ("PaletteContrast", "View")
    {
    }

    void runTest () override
    {
        test ("the contrast ratio of known pairs",
              [this] ()
              {
                  using paletteContrast::ratio;
                  expectWithinAbsoluteError (ratio (juce::Colours::black, juce::Colours::white), 21.0, 0.001);
                  expectWithinAbsoluteError (ratio (juce::Colours::white, juce::Colours::black), 21.0, 0.001);
                  expectWithinAbsoluteError (ratio (juce::Colour (0xFF3B82F6), juce::Colour (0xFF3B82F6)), 1.0,
                                             0.001);
                  // the WebAIM contrast checker gives #777777 on white 4.48:1 and #767676 on white 4.54:1
                  expectWithinAbsoluteError (ratio (juce::Colour (0xFF777777), juce::Colours::white), 4.48, 0.005);
                  expectWithinAbsoluteError (ratio (juce::Colour (0xFF767676), juce::Colours::white), 4.54, 0.005);
              });

        test ("a text colour too close to a background it is drawn on is named with that background",
              [this] ()
              {
                  Palette palette;
                  palette.show (PaletteSpec::builtInDefault (), Appearance::dark);
                  palette.midi2Value = PaletteColor ("#101010");
                  const auto found = describe (paletteContrast::shortfalls (palette, paletteContrast::minimumRatio));
                  expect (found.contains ("midi2Value on deepBackground"));
                  expect (found.contains ("midi2Value on raised deepBackground"));
                  // a pair that reads well is not listed
                  expect (!found.contains ("defaultText on windowBackground"));
              });

        test ("each shortfall says how far below the minimum it is",
              [this] ()
              {
                  Palette palette;
                  palette.show (PaletteSpec::builtInDefault (), Appearance::light);
                  palette.defaultText      = PaletteColor ("#777777");
                  palette.windowBackground = PaletteColor ("#ffffff");
                  for (const auto& shortfall : paletteContrast::shortfalls (palette, paletteContrast::minimumRatio))
                      if (shortfall.pair.text == "defaultText" && shortfall.pair.background == "windowBackground")
                      {
                          expectWithinAbsoluteError (shortfall.ratio, 4.48, 0.005);
                          return;
                      }
                  expect (false, "defaultText on windowBackground not listed");
              });

        test ("every drawn pair in both of High Contrast's sets is at least 7:1",
              [this] ()
              {
                  const auto& highContrast = PaletteSpec::builtInHighContrast ();
                  expect (highContrast.light.has_value () && highContrast.dark.has_value ());
                  const std::pair<Appearance, const char*> sets[] { { Appearance::light, "light" },
                                                                    { Appearance::dark, "dark" } };
                  for (const auto& [set, setName] : sets)
                  {
                      Palette palette;
                      palette.show (highContrast, set);
                      for (const auto& shortfall : describe (paletteContrast::shortfalls (palette,
                                                                                         paletteContrast::enhancedRatio)))
                          expect (false, juce::String (setName) + ": " + shortfall);
                  }
              });

        test ("every drawn pair in both of Default's sets is at least 4.5:1",
              [this] ()
              {
                  const auto& defaultSpec = PaletteSpec::builtInDefault ();
                  expect (defaultSpec.light.has_value () && defaultSpec.dark.has_value ());
                  for (const auto shown : { Appearance::light, Appearance::dark })
                  {
                      Palette palette;
                      palette.show (defaultSpec, shown);
                      for (const auto& shortfall : describe (paletteContrast::shortfalls (palette,
                                                                                         paletteContrast::minimumRatio)))
                          expect (false, getAppearanceName (shown) + ": " + shortfall);
                  }
              });

        test ("in Default, each kind's label is quieter than its value, in both sets",
              [this] ()
              {
                  for (const auto shown : { Appearance::light, Appearance::dark })
                  {
                      Palette palette;
                      palette.show (PaletteSpec::builtInDefault (), shown);
                      const juce::Colour background = palette.deepBackground.get ();
                      for (const auto* kind : Palette::rowKinds)
                      {
                          const juce::String name (kind);
                          const juce::Colour label = palette.getattr (name + "Label", PaletteColor {});
                          const juce::Colour value = palette.getattr (name + "Value", PaletteColor {});
                          expect (paletteContrast::ratio (label, background)
                                      < paletteContrast::ratio (value, background),
                                  getAppearanceName (shown) + ": " + name + "Label is not quieter than " + name
                                      + "Value");
                      }
                  }
              });

        test ("no record kind or endpoint shares a warning or error colour, and the two differ",
              [this] ()
              {
                  for (const auto* spec : PaletteSpec::builtIns ())
                      for (const auto shown : { Appearance::light, Appearance::dark })
                      {
                          Palette palette;
                          palette.show (*spec, shown);
                          const auto where = spec->name + " " + getAppearanceName (shown) + ": ";

                          auto taken = kindAndEndpointColours (palette);

                          const juce::Colour warning = palette.warningText.get ();
                          const juce::Colour error   = palette.errorText.get ();
                          expect (warning != error, where + "warningText is errorText");
                          for (const auto& [name, colour] : taken)
                          {
                              expect (colour != PaletteColor::invalidColor, where + name + " is not a colour");
                              expect (colour != warning, where + name + " is warningText's colour");
                              expect (colour != error, where + name + " is errorText's colour");
                          }
                      }
              });

        test ("the recording dot and paused chip have colours of their own, and the dot stands out on the window",
              [this] ()
              {
                  for (const auto* spec : PaletteSpec::builtIns ())
                      for (const auto shown : { Appearance::light, Appearance::dark })
                      {
                          Palette palette;
                          palette.show (*spec, shown);
                          const auto where = spec->name + " " + getAppearanceName (shown) + ": ";
                          const juce::Colour dot    = palette.recordingDot.get ();
                          const juce::Colour paused = palette.pausedBackground.get ();
                          expect (paletteContrast::ratio (dot, palette.windowBackground.get ())
                                      >= paletteContrast::nonTextRatio,
                                  where + "recordingDot on windowBackground");
                          for (const auto& colour : { dot, paused })
                          {
                              expect (colour != PaletteColor::invalidColor, where + "not a colour");
                              for (const auto& [name, taken] : kindAndEndpointColours (palette))
                                  expect (colour != taken, where + name + " is the recording state's colour");
                              expect (colour != juce::Colour (palette.warningText.get ())
                                          && colour != juce::Colour (palette.errorText.get ()),
                                      where + "a warning or error colour");
                          }
                      }
              });

        test ("the dark set of each built-in palette has no light control surfaces",
              [this] ()
              {
                  for (const auto* spec : PaletteSpec::builtIns ())
                  {
                      Palette palette;
                      palette.show (*spec, Appearance::dark);
                      const std::pair<juce::Colour, const char*> surfaces[] {
                          { palette.widgetBackground.get (), "widgetBackground" },
                          { palette.menuBackground.get (), "menuBackground" },
                          { palette.defaultFill.get (), "defaultFill" },
                      };
                      // dark enough that white text reads on it
                      for (const auto& [surface, name] : surfaces)
                          expect (paletteContrast::ratio (surface, juce::Colours::white)
                                      >= paletteContrast::minimumRatio,
                                  spec->name + ": " + name);
                  }
              });

        test ("the focus outline's hairline is black on a light outline and white on a dark one",
              [this] ()
              {
                  expect (paletteContrast::focusHairline (juce::Colours::white) == juce::Colours::black);
                  expect (paletteContrast::focusHairline (juce::Colour (0xFFC4B5FD)) == juce::Colours::black);
                  expect (paletteContrast::focusHairline (juce::Colour (0xFF5B21B6)) == juce::Colours::white);
              });

        test ("the focus outline stands out on every background it is drawn on, in Default and High Contrast",
              [this] ()
              {
                  for (const auto* spec : PaletteSpec::builtIns ())
                      for (auto shown : { Appearance::light, Appearance::dark })
                      {
                          Palette palette;
                          palette.show (*spec, shown);
                          for (const auto& name : paletteContrast::focusShortfalls (palette))
                              expect (false, spec->name + (shown == Appearance::light ? " light: " : " dark: ") + name);
                      }
              });

        test ("scrollbar thumbs stand out on every background that scrolls, in Default and High Contrast",
              [this] ()
              {
                  for (const auto* spec : PaletteSpec::builtIns ())
                      for (auto shown : { Appearance::light, Appearance::dark })
                      {
                          Palette palette;
                          palette.show (*spec, shown);
                          const std::pair<juce::Colour, const char*> backgrounds[] {
                              { palette.windowBackground.get (), "windowBackground" },
                              { palette.deepBackground.get (), "deepBackground" },
                              { palette.surfaceMid.get (), "surfaceMid" },
                              { palette.defaultFill.get (), "defaultFill" },
                          };
                          for (const auto& [background, name] : backgrounds)
                              expect (paletteContrast::ratio (palette.scrollThumb.get (), background)
                                          >= paletteContrast::nonTextRatio,
                                      spec->name + (shown == Appearance::light ? " light: " : " dark: ") + name);
                      }
              });

        test ("an outline that neither it nor its hairline stands out on falls short on that background",
              [this] ()
              {
                  Palette palette;
                  // a mid grey gets a black hairline; on a dark grey, neither reaches 3:1
                  palette.focusOutline = PaletteColor { "#767676" };
                  palette.surfaceMid   = PaletteColor { "#303030" };
                  expect (paletteContrast::focusShortfalls (palette).contains ("surfaceMid"));
              });
    }

private:
    /// Every record kind's and endpoint's colour, by name, as shown.
    static std::vector<std::pair<juce::String, juce::Colour>> kindAndEndpointColours (const Palette& palette)
    {
        // an endpoint's data colour names another, which the members follow
        std::vector<std::pair<juce::String, juce::Colour>> colours {
            { "endpointMidi1Data", palette.endpointMidi1Data.get () },
            { "endpointMidi1Background", palette.endpointMidi1Background.get () },
            { "endpointMidi2Data", palette.endpointMidi2Data.get () },
            { "endpointMidi2Background", palette.endpointMidi2Background.get () },
        };
        for (const auto* kind : Palette::rowKinds)
            for (const auto& name : { juce::String (kind) + "Label", juce::String (kind) + "Value" })
                colours.emplace_back (name, palette.getattr (name, PaletteColor {}));
        return colours;
    }

    static juce::StringArray describe (const std::vector<paletteContrast::Shortfall>& shortfalls)
    {
        juce::StringArray result;
        for (const auto& shortfall : shortfalls)
            result.add (shortfall.pair.text + " on " + shortfall.pair.background);
        return result;
    }
};

static Test_PaletteContrast testPaletteContrast;
