// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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

        test ("the ring goes round the outside of a checkbox, still cut to what holds it",
              [this] ()
              {
                  AppContext context { juce::File () };
                  _10PinLookAndFeel lookAndFeel { context, juce::File {} };
                  juce::Component area;
                  juce::ToggleButton checkbox;
                  juce::TextButton button;
                  area.setLookAndFeel (&lookAndFeel);
                  area.setBounds (0, 0, 400, 300);
                  checkbox.setBounds (10, 10, 100, 20);
                  button.setBounds (10, 50, 100, 20);
                  area.addAndMakeVisible (checkbox);
                  area.addAndMakeVisible (button);
                  {
                      FocusRing ring { area };
                      for (const auto* name : { &PaletteSpec::defaultName, &PaletteSpec::highContrastName })
                      {
                          lookAndFeel.choosePalette (*name);
                          area.sendLookAndFeelChange ();
                          const int whole = FocusRing::thickness (lookAndFeel.getShownPaletteName ()) + 1;
                          ring.useKeyboard ();
                          ring.focusMoved (&checkbox);
                          expect (ring.ringArea () == checkbox.getBounds ().expanded (whole), *name);
                          ring.focusMoved (&button);
                          expect (ring.ringArea () == button.getBounds (), *name);
                      }

                      ring.focusMoved (&checkbox);
                      checkbox.setTopLeftPosition (0, 0);
                      expect (ring.ringArea ().getPosition () == juce::Point<int> ());
                      checkbox.setTopLeftPosition (0, -20); // just out of sight: no sliver of ring is left
                      expect (ring.ringArea ().isEmpty ());
                  }
                  area.setLookAndFeel (nullptr);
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
