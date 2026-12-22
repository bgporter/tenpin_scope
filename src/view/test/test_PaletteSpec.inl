// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_PaletteSpec : public TestSuite
{
public:
    Test_PaletteSpec ()
    : TestSuite ("PaletteSpec", "View")
    {
    }

    void runTest () override
    {
        test ("reads a palette file",
              [this] ()
              {
                  const auto file = juce::File::createTempFile (".palette");
                  file.replaceWithText (R"(<Palette name="Ocean">
                                             <Dark windowBackground="#0b1426" midi2Value="#4EDE91" />
                                             <Light windowBackground="#f8fafc" />
                                           </Palette>)");
                  const auto spec = PaletteSpec::fromFile (file);
                  file.deleteFile ();

                  expect (spec.has_value ());
                  if (!spec)
                      return;
                  expectEquals (spec->name, juce::String ("Ocean"));
                  expect (spec->dark.has_value () && spec->light.has_value ());
                  expectEquals (spec->setFor (Appearance::dark)->getWithDefault ("midi2Value", {}).toString (),
                                juce::String ("#4EDE91"));
                  expectEquals (spec->setFor (Appearance::light)->getWithDefault ("windowBackground", {}).toString (),
                                juce::String ("#f8fafc"));
                  expect (!spec->setFor (Appearance::light)->contains ("midi2Value"));
              });

        test ("the built-in Default has today's dark colours and a light set",
              [this] ()
              {
                  const auto& spec = PaletteSpec::builtInDefault ();
                  expectEquals (spec.name, juce::String ("Default"));
                  expect (spec.dark.has_value () && spec.light.has_value ());
                  expectEquals (spec.dark->getWithDefault ("midi2Value", {}).toString (), juce::String ("#4EDE91"));
                  expectEquals (spec.dark->getWithDefault ("divider", {}).toString (), juce::String ("#64748B"));
                  expectEquals (spec.dark->size (), spec.light->size ());
              });

        test ("Default written out reads back the same",
              [this] ()
              {
                  const auto& original = PaletteSpec::builtInDefault ();
                  const auto xml       = original.toXml ();
                  expect (xml != nullptr);
                  if (xml == nullptr)
                      return;
                  const auto readBack = PaletteSpec::fromXml (*xml);
                  expect (readBack.has_value ());
                  if (!readBack)
                      return;
                  expectEquals (readBack->name, original.name);
                  expect (readBack->dark == original.dark);
                  expect (readBack->light == original.light);
              });
    }
};

static Test_PaletteSpec testPaletteSpec;
