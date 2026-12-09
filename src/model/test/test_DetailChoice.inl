/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.
 */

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
