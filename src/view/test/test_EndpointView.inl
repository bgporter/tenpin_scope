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

    /// True if some visible label in the view shows this text.
    static bool shows (EndpointView& view, const juce::String& text)
    {
        for (auto* c : view.getChildren ())
            if (auto* l = dynamic_cast<juce::Label*> (c); l != nullptr && l->isVisible () && l->getText () == text)
                return true;
        return false;
    }

    /// The visible label whose text area is shortest for its font: what is left of the text's height, so below zero
    /// is clipped.
    static float tightestLabelRoom (EndpointView& view)
    {
        float room = std::numeric_limits<float>::max ();
        for (auto* c : view.getChildren ())
            if (auto* l = dynamic_cast<juce::Label*> (c); l != nullptr && l->isVisible ())
            {
                const auto area = l->getBorderSize ().subtractedFrom (l->getLocalBounds ());
                room            = std::min (room, static_cast<float> (area.getHeight ()) - l->getFont ().getHeight ());
            }
        return room;
    }

    void runTest () override
    {
        test ("a row is as tall as its lines in the current text size, and none of its text is clipped", [&] ()
              {
                  AppContext context { juce::File () };
                  _10PinLookAndFeel lookAndFeel { context, juce::File {} };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.name = "Synth";
                  EndpointView view { context, endpoint };
                  view.setLookAndFeel (&lookAndFeel);
                  PersistentContext persistent { context };
                  auto& textHeight = persistent.eventViewContext.textHeight;

                  textHeight = 8.f;
                  view.sendLookAndFeelChange ();
                  const int small = view.getIdealHeight ();
                  textHeight = 24.f;
                  view.sendLookAndFeelChange ();
                  const int large = view.getIdealHeight ();
                  // two lines of 24 px text, at least
                  expectGreaterOrEqual (large, 48);
                  expectGreaterThan (large, small);

                  view.setSize (300, large);
                  expectGreaterOrEqual (tightestLabelRoom (view), 0.f);
                  view.setLookAndFeel (nullptr);
              });

        test ("the app's own row says it is not published, in place of its counts, until it is", [&] ()
              {
                  AppContext context { juce::File () };
                  MidiEndpointProperties own { juce::ump::EndpointId {} };
                  own.endpointIndex = 0;
                  own.isAppEndpoint = true;
                  EndpointView view { context, own };
                  expect (shows (view, "not published"));
                  expect (!shows (view, "Rx:"));
                  // made directly: JUCE makes one for a view only once it is on screen
                  const auto handler = view.createAccessibilityHandler ();
                  expect (handler != nullptr && handler->getDescription ().contains ("Not published"));

                  own.isInputAlive  = true;
                  own.isOutputAlive = true;
                  expect (!shows (view, "not published"));
                  expect (shows (view, "Rx:"));
              });

        test ("another endpoint's row never says it is not published", [&] ()
              {
                  AppContext context { juce::File () };
                  MidiEndpointProperties other { juce::ump::EndpointId {} };
                  EndpointView view { context, other };
                  expect (!shows (view, "not published"));
                  expect (shows (view, "Rx:"));
              });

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
