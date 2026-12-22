// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "profileTestHelpers.h"

class Test_ProfileRegistry : public TestSuite
{
public:
    Test_ProfileRegistry ()
    : TestSuite ("ProfileRegistry", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;
        const auto& standard = ProfileRegistry::standard ();

        test ("the standard profiles are named, whatever their version and level",
              [&] ()
              {
                  expect (standard.name ({ 0x7E, 0x20, 0x00, 0x01, 0x01 }) == "Piano");
                  expect (standard.name ({ 0x7E, 0x20, 0x00, 0x02, 0x7F }) == "Piano");
                  expect (standard.name ({ 0x7E, 0x20, 0x01, 0x01, 0x02 }) == "Drawbar Organ");
                  expect (standard.name ({ 0x7E, 0x21, 0x00, 0x01, 0x00 }) == "Default Control Change Mapping");
                  expect (standard.name ({ 0x7E, 0x21, 0x01, 0x01, 0x01 }) == "Note On Orchestral Articulation");
                  expect (standard.name ({ 0x7E, 0x22, 0x00, 0x01, 0x01 }) == "Rotary Speaker");
                  expect (standard.name ({ 0x7E, 0x31, 0x00, 0x01, 0x01 }) == "MPE");
                  expect (standard.name ({ 0x7E, 0x00, 0x00, 0x01, 0x01 }) == "General MIDI 2");
                  expect (standard.name ({ 0x7E, 0x20, 0x02, 0x01, 0x01 }) == "General MIDI 2 Single Channel");
              });

        test ("an unknown or manufacturer profile has no name",
              [&] ()
              {
                  expect (standard.name ({ 0x7E, 0x7F, 0x7F, 0x01, 0x01 }).empty ());
                  expect (standard.name ({ 0x00, 0x20, 0x00, 0x01, 0x01 }).empty ()); // a manufacturer's own
                  expect (standard.label ({ 0x7E, 0x7F, 0x7F, 0x01, 0x01 }).empty ());
                  expect (standard.find ({ 0x7D, 0x20, 0x00, 0x01, 0x01 }) == nullptr);
              });

        test ("a label adds the version and level",
              [&] () { expect (standard.label ({ 0x7E, 0x20, 0x00, 0x01, 0x02 }) == "Piano (v1, level 2)"); });

        test ("each standard profile has the kind of address its spec gives it",
              [&] ()
              {
                  const auto kindOf = [&] (uint8_t bank, uint8_t number)
                  { return standard.find ({ 0x7E, bank, number, 1, 1 })->kind; };
                  expect (kindOf (0x31, 0x00) == ProfileKind::multiChannel);
                  expect (kindOf (0x00, 0x00) == ProfileKind::functionBlock);
                  expect (kindOf (0x20, 0x00) == ProfileKind::singleChannel);
                  expect (kindOf (0x20, 0x02) == ProfileKind::singleChannel);
              });

        test ("a profile registered without an interpreter makes none and says nothing",
              [&] ()
              {
                  ProfileRegistry registry;
                  const ProfileId silent { 0x7D, 0x01, 0x03, 0x01, 0x01 };
                  registry.add (silent, { "Silent", ProfileKind::singleChannel, {} });
                  expect (registry.makeInterpreter (silent) == nullptr);
                  Interpretation i;
                  i.profile = silent;
                  expect (registry.describe (i).empty ());
              });

        test ("a registered profile with an interpreter makes one and words what it made",
              [&] ()
              {
                  ProfileRegistry registry;
                  const ProfileId id { 0x7D, 0x01, 0x02, 0x01, 0x01 };
                  registry.add (id, { "Echo", ProfileKind::group, [] { return std::make_unique<profile_test::EchoInterpreter> (); } });

                  expect (registry.name (id) == "Echo");
                  expect (registry.find (id)->kind == ProfileKind::group);
                  const auto made = registry.makeInterpreter (id);
                  expect (made != nullptr);
                  Packet p;
                  const auto i = made->interpret (p, { id });
                  expect (i.has_value ());
                  expect (registry.describe (*i) == "Echo Profile: class 0 sub 1");
              });

        test ("an interpreter is made for each profile, so its state is its own",
              [&] ()
              {
                  ProfileRegistry registry;
                  const ProfileId id { 0x7D, 0x01, 0x02, 0x01, 0x01 };
                  registry.add (id, { "Echo", ProfileKind::group, [] { return std::make_unique<profile_test::EchoInterpreter> (); } });
                  auto a = registry.makeInterpreter (id);
                  auto b = registry.makeInterpreter (id);
                  Packet p;
                  a->interpret (p, { id });
                  expectEquals ((int) a->interpret (p, { id })->subclass, 2);
                  expectEquals ((int) b->interpret (p, { id })->subclass, 1);
              });

        test ("adding a profile again replaces it",
              [&] ()
              {
                  ProfileRegistry registry;
                  const ProfileId id { 0x7D, 0x01, 0x02, 0x01, 0x01 };
                  registry.add (id, { "One", ProfileKind::group, {} });
                  registry.add (id, { "Two", ProfileKind::functionBlock, {} });
                  expect (registry.name (id) == "Two");
                  expect (registry.find (id)->kind == ProfileKind::functionBlock);
              });
    }
};

static Test_ProfileRegistry testProfileRegistry;
