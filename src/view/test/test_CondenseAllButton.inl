// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_CondenseAllButton : public TestSuite
{
public:
    Test_CondenseAllButton ()
    : TestSuite ("CondenseAllButton", "view")
    {
    }

    void runTest () override
    {
        test ("it condenses every card while any is full size, and otherwise expands them all", [&] ()
              {
                  AppContext context { juce::File () };
                  MidiProperties midi { RuntimeContext { context } };
                  MidiEndpointProperties first { juce::ump::EndpointId {} };
                  MidiEndpointProperties second { juce::ump::EndpointId {} };
                  second.isAppEndpoint = true;
                  midi.endpoints.append (&first);
                  CondenseAllButton button { context };
                  const juce::String condense { "Condense all endpoint cards" };
                  const juce::String expand { "Expand all endpoint cards" };
                  const auto says = [&] (const juce::String& what)
                  {
                      expectEquals (button.getTitle (), what);
                      expectEquals (button.getTooltip (), what);
                  };
                  says (condense);
                  button.onClick ();
                  expect (first.condensed.get ());
                  says (expand);

                  midi.endpoints.append (&second);
                  says (condense);
                  button.onClick ();
                  expect (first.condensed.get () && second.condensed.get ());
                  says (expand);

                  first.condensed = false;
                  says (condense);
                  first.condensed = true;
                  says (expand);
                  button.onClick ();
                  expect (!first.condensed.get () && !second.condensed.get ());
                  says (condense);
              });
    }
};

static Test_CondenseAllButton test_CondenseAllButton;
