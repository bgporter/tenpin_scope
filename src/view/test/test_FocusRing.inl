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

class Test_FocusRing : public TestSuite
{
public:
    Test_FocusRing ()
    : TestSuite ("FocusRing", "view")
    {
    }

    void runTest () override
    {
        test ("the ring goes where the focused component shows, cut to what holds it",
              [this] ()
              {
                  juce::Component area, holder, inner;
                  area.setBounds (0, 0, 400, 300);
                  holder.setBounds (50, 40, 100, 100);
                  inner.setBounds (20, 30, 200, 20); // runs out past the holder's right edge
                  area.addAndMakeVisible (holder);
                  holder.addAndMakeVisible (inner);
                  expect (FocusRing::visibleArea (inner, area) == juce::Rectangle<int> (70, 70, 80, 20));
                  expect (FocusRing::visibleArea (holder, area) == juce::Rectangle<int> (50, 40, 100, 100));

                  inner.setTopLeftPosition (20, 200); // scrolled out of sight
                  expect (FocusRing::visibleArea (inner, area).isEmpty ());

                  juce::Component elsewhere;
                  expect (FocusRing::visibleArea (elsewhere, area).isEmpty ());
              });

        test ("High Contrast draws a thicker ring",
              [this] ()
              {
                  expectEquals (FocusRing::thickness (PaletteSpec::defaultName), 2);
                  expectEquals (FocusRing::thickness ("Ocean"), 2);
                  expectEquals (FocusRing::thickness (PaletteSpec::highContrastName), 3);
              });

        test ("the ring shows where focus moves by keyboard, and not where a click put it",
              [this] ()
              {
                  juce::Component area, a, b;
                  area.setBounds (0, 0, 400, 300);
                  a.setBounds (10, 10, 50, 20);
                  b.setBounds (10, 40, 50, 20);
                  area.addAndMakeVisible (a);
                  area.addAndMakeVisible (b);
                  FocusRing ring { area };

                  ring.focusMoved (&a);
                  expect (ring.ringArea ().isEmpty (), "the focus a window gives as it opens shows no ring");

                  ring.useKeyboard ();
                  ring.focusMoved (&a);
                  expect (ring.ringArea () == a.getBounds (), "the keyboard moved it");

                  ring.mouseWentDown ();
                  expect (ring.ringArea ().isEmpty (), "a click hides it");
                  ring.focusMoved (&b);
                  expect (ring.ringArea ().isEmpty (), "focus a click moved shows no ring");

                  ring.useKeyboard (); // a key reached the area
                  expect (ring.ringArea ().isEmpty (), "a key alone doesn't bring it back");
                  ring.focusMoved (&a);
                  expect (ring.ringArea () == a.getBounds (), "the key moved focus");

                  ring.mouseWentDown ();
                  ring.useKeyboard (); // as Cmd-1 to 3 do before they move focus
                  ring.focusMoved (&b);
                  expect (ring.ringArea () == b.getBounds ());

                  ring.focusMoved (nullptr);
                  expect (ring.ringArea ().isEmpty (), "nothing focused: no ring");
              });

        test ("the ring follows the focused component as it moves",
              [this] ()
              {
                  juce::Component area, a;
                  area.setBounds (0, 0, 400, 300);
                  a.setBounds (10, 10, 50, 20);
                  area.addAndMakeVisible (a);
                  FocusRing ring { area };
                  ring.useKeyboard ();
                  ring.focusMoved (&a);
                  a.setTopLeftPosition (100, 100);
                  expect (ring.ringArea () == a.getBounds ());
                  a.setVisible (false);
                  expect (ring.ringArea ().isEmpty ());
              });
    }
};

static Test_FocusRing testFocusRing;
