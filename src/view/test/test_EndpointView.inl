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

class Test_EndpointView : public TestSuite
{
public:
    Test_EndpointView ()
    : TestSuite ("EndpointView", "view")
    {
    }

    /// Clicks the endpoint view's info button, found by the title a screen reader reads.
    static void clickInfo (EndpointView& view)
    {
        for (auto* c : view.getChildren ())
            if (auto* b = dynamic_cast<juce::Button*> (c); b != nullptr && b->getTitle ().endsWith ("in the detail panel"))
            {
                b->onClick ();
                return;
            }
        jassertfalse;
    }

    void runTest () override
    {
        test ("an endpoint's info button shows its device, replaces another's, and hides the panel when it shows it already",
              [&] ()
              {
                  AppContext context { juce::File () };
                  MidiEndpointProperties first { juce::ump::EndpointId {} };
                  MidiEndpointProperties second { juce::ump::EndpointId {} };
                  first.endpointIndex  = 0;
                  second.endpointIndex = 1;
                  EndpointView one { context, first };
                  EndpointView two { context, second };
                  DetailChoice choice { context };

                  clickInfo (one);
                  expect (choice.showsDevice (0));
                  clickInfo (two);
                  expect (choice.visible (), "another endpoint replaces what the panel shows");
                  expect (choice.showsDevice (1));
                  expectEquals (RuntimeContext { context }.selectedEndpoint.get (), 1);
                  clickInfo (two);
                  expect (!choice.visible (), "the same endpoint again hides it");
              });
    }
};

static Test_EndpointView test_EndpointView;
