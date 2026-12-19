
#include <juce_core/juce_core.h>

class Test_Palette : public TestSuite
{
public:
    Test_Palette ()
    : TestSuite ("Palette", "View")
    {
    }

    void runTest () override
    {
        test ("color cascade",
              [this] ()
              {
                  Palette palette;
                  palette.menuText = PaletteColor ("defaultText");
                  expect (static_cast<juce::Colour> (palette.menuText.get ()) ==
                          static_cast<juce::Colour> (palette.defaultText.get ()));

                  // cascades should only go 1 level deep!
                  palette.highlightedText = PaletteColor ("menuText");
                  expect (static_cast<juce::Colour> (palette.highlightedText.get ()) !=
                          static_cast<juce::Colour> (palette.defaultText.get ()));
              });

        test ("Default shows its own set in each appearance",
              [this] ()
              {
                  Palette palette;
                  palette.show (PaletteSpec::builtInDefault (), Appearance::dark);
                  expect (colour (palette.midi2Value) == juce::Colour (0xFF4EDE91));
                  expect (colour (palette.divider) == juce::Colour (0xFF64748B));
                  // a reference to another colour in the set
                  expect (colour (palette.endpointRxData) == colour (palette.midi1Value));

                  palette.show (PaletteSpec::builtInDefault (), Appearance::light);
                  expect (colour (palette.midi2Value) == juce::Colour (0xFF064E3B));
                  expect (colour (palette.divider) == juce::Colour (0xFF94A3B8));
              });

        test ("a colour a palette leaves out is Default's for the same appearance",
              [this] ()
              {
                  const PaletteSpec ocean { "Ocean", set ({ { "midi2Value", "#ff0000" } }),
                                            set ({ { "midi2Value", "#00ff00" } }) };
                  Palette palette;
                  palette.show (ocean, Appearance::dark);
                  expect (colour (palette.midi2Value) == juce::Colour (0xFFFF0000));
                  expect (colour (palette.windowBackground) == juce::Colour (0xFF404040));

                  palette.show (ocean, Appearance::light);
                  expect (colour (palette.midi2Value) == juce::Colour (0xFF00FF00));
                  expect (colour (palette.windowBackground) == juce::Colour (0xFFE2E8F0));
              });

        test ("a palette with only one set uses it in both appearances",
              [this] ()
              {
                  const PaletteSpec red { "Red", set ({ { "midi2Value", "#ff0000" } }), std::nullopt };
                  Palette palette;
                  for (auto shown : { Appearance::dark, Appearance::light })
                  {
                      palette.show (red, shown);
                      expect (colour (palette.midi2Value) == juce::Colour (0xFFFF0000));
                      // everything else is Default's dark colour, in both
                      expect (colour (palette.windowBackground) == juce::Colour (0xFF404040));
                  }
              });

        test ("a reference names a colour as the chosen palette sets it",
              [this] ()
              {
                  const PaletteSpec spec { "Refs", set ({ { "midi2Value", "#00ff00" }, { "accent", "#ff8800" },
                                                          { "midi1Value", "accent" } }),
                                           std::nullopt };
                  Palette palette;
                  palette.show (spec, Appearance::dark);
                  // Default's endpointBidirData is "midi2Value", which this palette sets
                  expect (colour (palette.endpointBidirData) == juce::Colour (0xFF00FF00));
                  expect (colour (palette.midi1Value) == juce::Colour (0xFFFF8800));
              });

        test ("a spec problem's label is quieter than its words, and a palette that leaves it out shows one colour",
              [this] ()
              {
                  Palette palette;
                  for (const auto appearance : { Appearance::dark, Appearance::light })
                  {
                      palette.show (PaletteSpec::builtInDefault (), appearance);
                      expect (colour (palette.warningLabel) != colour (palette.warningText));
                  }
                  palette.show ({ "Plain", set ({ { "warningText", "#ff8800" } }), std::nullopt }, Appearance::dark);
                  expect (colour (palette.warningLabel) == juce::Colour (0xFFFF8800));
              });

        test ("showing another palette forgets the last one's extra colours",
              [this] ()
              {
                  Palette palette;
                  palette.show ({ "Refs", set ({ { "accent", "#ff8800" } }), std::nullopt }, Appearance::dark);
                  palette.show (PaletteSpec::builtInDefault (), Appearance::dark);
                  expect (!palette.hasattr ("accent"));
              });

        test ("warnings and errors have their own colours, Default's for each appearance",
              [this] ()
              {
                  Palette palette;
                  palette.show (PaletteSpec::builtInDefault (), Appearance::dark);
                  expect (colour (palette.warningText) == juce::Colour (0xFFA3E635));
                  expect (colour (palette.errorText) == juce::Colour (0xFFFF6B5E));

                  palette.show (PaletteSpec::builtInDefault (), Appearance::light);
                  expect (colour (palette.warningText) == juce::Colour (0xFF1A2E05));
                  expect (colour (palette.errorText) == juce::Colour (0xFF86198F));

                  // a row colour a palette changes does not take the warning colour with it
                  palette.show ({ "Red", set ({ { "midi1Value", "#ff0000" } }), std::nullopt }, Appearance::dark);
                  expect (colour (palette.midi1Value) == juce::Colour (0xFFFF0000));
                  expect (colour (palette.warningText) == juce::Colour (0xFFA3E635));
              });

        test ("a palette that still sets a colour no longer in Palette loads, and a reference to it still works",
              [this] ()
              {
                  const auto xml = juce::parseXML (
                      R"(<Palette name="Old"><Dark resizeHandleActive="#00ff00" umpBackground="#123456" )"
                      R"(warningText="umpBackground"/></Palette>)");
                  expect (xml != nullptr);
                  const auto spec = PaletteSpec::fromXml (*xml);
                  expect (spec.has_value ());
                  Palette palette;
                  palette.show (*spec, Appearance::dark);
                  expect (colour (palette.warningText) == juce::Colour (0xFF123456));
                  // everything else is as Default has it
                  expect (colour (palette.deepBackground) == juce::Colour (0xFF0F0F0F));
              });

        test ("a label a palette leaves out is its value blended toward the background; a written label is used",
              [this] ()
              {
                  Palette palette;
                  palette.show ({ "Red", set ({ { "midi2Value", "#ff0000" } }), std::nullopt }, Appearance::dark);
                  const auto derived = colour (palette.midi2Label);
                  const auto expected =
                      juce::Colour (0xFFFF0000).interpolatedWith (juce::Colour (0xFF0F0F0F), Palette::labelBlend);
                  expect (derived == expected);
                  expect (derived.getRed () > derived.getGreen () && derived.getRed () < 0x80, "a dark red");
                  // a kind the palette leaves alone keeps Default's pair
                  expect (colour (palette.midi1Label) == juce::Colour (0xFFD97706));

                  palette.show ({ "Red", set ({ { "midi2Value", "#ff0000" }, { "midi2Label", "#00ff00" } }),
                                  std::nullopt },
                                Appearance::dark);
                  expect (colour (palette.midi2Label) == juce::Colour (0xFF00FF00));

                  // the value may be a reference, and the background the palette's own
                  palette.show ({ "Refs", set ({ { "accent", "#ffffff" }, { "sysex8Value", "accent" },
                                                 { "deepBackground", "#000000" } }),
                                  std::nullopt },
                                Appearance::dark);
                  expect (colour (palette.sysex8Label) ==
                          juce::Colours::white.interpolatedWith (juce::Colours::black, Palette::labelBlend));
              });

        test ("endpoints take their protocol's hue in Default",
              [this] ()
              {
                  Palette palette;
                  for (auto shown : { Appearance::dark, Appearance::light })
                  {
                      palette.show (PaletteSpec::builtInDefault (), shown);
                      expect (colour (palette.endpointBidirData) == colour (palette.midi2Value));
                      expect (colour (palette.endpointRxData) == colour (palette.midi1Value));
                      expect (colour (palette.endpointTxData) == colour (palette.midi1Value));
                      expect (colour (palette.endpointRxBackground) == colour (palette.endpointTxBackground));
                  }
              });

        test ("Default has its own focus outline in each appearance",
              [this] ()
              {
                  Palette palette;
                  palette.show (PaletteSpec::builtInDefault (), Appearance::dark);
                  expect (colour (palette.focusOutline) == juce::Colour (0xFFC4B5FD));
                  palette.show (PaletteSpec::builtInDefault (), Appearance::light);
                  expect (colour (palette.focusOutline) == juce::Colour (0xFF5B21B6));
              });

        test ("a palette that leaves out the focus outline draws it in its own text colour",
              [this] ()
              {
                  const PaletteSpec plain { "Plain", set ({ { "defaultText", "#123456" } }), std::nullopt };
                  Palette palette;
                  palette.show (plain, Appearance::dark);
                  expect (colour (palette.focusOutline) == juce::Colour (0xFF123456));

                  const PaletteSpec own { "Own", set ({ { "focusOutline", "#ff00aa" } }), std::nullopt };
                  palette.show (own, Appearance::dark);
                  expect (colour (palette.focusOutline) == juce::Colour (0xFFFF00AA));
              });

        test ("a palette that leaves out the placeholder colour draws placeholders in its secondary text colour",
              [this] ()
              {
                  const PaletteSpec plain { "Plain", set ({ { "secondaryText", "#123456" } }), std::nullopt };
                  Palette palette;
                  palette.show (plain, Appearance::dark);
                  expect (colour (palette.placeholderText) == juce::Colour (0xFF123456));

                  const PaletteSpec own { "Own", set ({ { "placeholderText", "#ff00aa" } }), std::nullopt };
                  palette.show (own, Appearance::dark);
                  expect (colour (palette.placeholderText) == juce::Colour (0xFFFF00AA));
              });

        test ("a palette that leaves out the scrollbar thumb colour draws the thumb in its default fill",
              [this] ()
              {
                  const PaletteSpec plain { "Plain", set ({ { "defaultFill", "#123456" } }), std::nullopt };
                  Palette palette;
                  palette.show (plain, Appearance::dark);
                  expect (colour (palette.scrollThumb) == juce::Colour (0xFF123456));

                  const PaletteSpec own { "Own", set ({ { "scrollThumb", "#ff00aa" } }), std::nullopt };
                  palette.show (own, Appearance::dark);
                  expect (colour (palette.scrollThumb) == juce::Colour (0xFFFF00AA));
              });

        test ("a raised background moves a tenth of the way away from the background it sits on",
              [this] ()
              {
                  // dark: a tenth of the way to white, as message rows always were (0x0F + 240 / 11)
                  expect (raised (juce::Colour (0xFF0F0F0F)) == juce::Colour (0xFF242424));
                  // light: a tenth of the way to black (255 * 10 / 11)
                  expect (raised (juce::Colours::white) == juce::Colour (0xFFE7E7E7));
              });
    }

private:
    static juce::Colour colour (const cello::Value<PaletteColor>& value) { return value.get (); }

    static juce::NamedValueSet set (std::initializer_list<std::pair<const char*, const char*>> colours)
    {
        juce::NamedValueSet result;
        for (const auto& [name, text] : colours)
            result.set (name, juce::String (text));
        return result;
    }
};

static Test_Palette testPalette;
