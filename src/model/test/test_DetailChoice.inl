// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_DetailChoice : public TestSuite
{
public:
    Test_DetailChoice ()
    : TestSuite ("DetailChoice", "model")
    {
    }

    void runTest () override
    {
        test ("an expandable row's button shows its record; pressed again, it hides the panel",
              [&] ()
              {
                  AppContext context { juce::File () };
                  DetailChoice choice { context };
                  choice.toggleRecord (12);
                  expect (choice.visible ());
                  expect (choice.showsRecord (12));
                  expect (!choice.showsRecord (13));
                  choice.toggleRecord (12);
                  expect (!choice.visible ());
                  expect (!choice.showsRecord (12));
              });

        test ("whatever was asked for last is shown: another record, or a device",
              [&] ()
              {
                  AppContext context { juce::File () };
                  DetailChoice choice { context };
                  RuntimeContext { context }.selectedEndpoint = 3;
                  choice.toggleRecord (12);
                  choice.toggleRecord (13);
                  expect (choice.visible ());
                  expect (choice.showsRecord (13));
                  expect (!choice.showsDevice (3));

                  choice.toggleDevice (3);
                  expect (choice.visible ());
                  expect (choice.showsDevice (3));
                  expect (!choice.showsRecord (13));
                  expectEquals (RuntimeContext { context }.selectedEndpoint.get (), 3);

                  choice.toggleDevice (3);
                  expect (!choice.visible ());
              });

        test ("another endpoint's info button switches the panel to that device",
              [&] ()
              {
                  AppContext context { juce::File () };
                  DetailChoice choice { context };
                  choice.toggleDevice (3);
                  choice.toggleDevice (4);
                  expect (choice.visible ());
                  expect (choice.showsDevice (4));
                  expectEquals (RuntimeContext { context }.selectedEndpoint.get (), 4);
              });

        test ("the menu shows or hides the panel with what it last showed; at first, a device",
              [&] ()
              {
                  AppContext context { juce::File () };
                  DetailChoice choice { context };
                  RuntimeContext { context }.selectedEndpoint = 2;
                  choice.toggleVisible ();
                  expect (choice.showsDevice (2));

                  choice.toggleRecord (7);
                  choice.toggleVisible ();
                  expect (!choice.visible ());
                  choice.toggleVisible ();
                  expect (choice.showsRecord (7));
              });

        test ("the close button hides the panel; shown again, it shows the same record",
              [&] ()
              {
                  AppContext context { juce::File () };
                  DetailChoice choice { context };
                  choice.toggleRecord (9);
                  choice.hide ();
                  expect (!choice.visible ());
                  choice.toggleVisible ();
                  expect (choice.showsRecord (9));
              });
    }
};

static Test_DetailChoice testDetailChoice;
