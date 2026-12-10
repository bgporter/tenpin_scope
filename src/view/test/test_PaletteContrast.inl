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

        test ("warnings name the palette, the set and the pair, for each set the palette defines",
              [this] ()
              {
                  const PaletteSpec murky { "Murky", set ({ { "defaultText", "#404040" } }), std::nullopt };
                  const auto warnings = paletteContrast::warningsFor (murky).joinIntoString ("\n");
                  expect (warnings.contains ("Murky"));
                  expect (warnings.contains ("dark set"));
                  expect (warnings.contains ("defaultText on windowBackground"));
                  expect (!warnings.contains ("light set"));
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
    }

private:
    static juce::StringArray describe (const std::vector<paletteContrast::Shortfall>& shortfalls)
    {
        juce::StringArray result;
        for (const auto& shortfall : shortfalls)
            result.add (shortfall.pair.text + " on " + shortfall.pair.background);
        return result;
    }

    static juce::NamedValueSet set (std::initializer_list<std::pair<const char*, const char*>> colours)
    {
        juce::NamedValueSet result;
        for (const auto& [name, value] : colours)
            result.set (name, value);
        return result;
    }
};

static Test_PaletteContrast testPaletteContrast;
