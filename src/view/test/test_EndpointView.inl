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

    /// The view's eye button (it hides or shows the endpoint's records), found by the title a screen reader reads.
    static juce::Button& eye (EndpointView& view)
    {
        for (auto* c : view.getChildren ())
            if (auto* b = dynamic_cast<juce::Button*> (c);
                b != nullptr && (b->getTitle ().startsWith ("Hide ") || b->getTitle ().contains ("solo")))
                return *b;
        jassertfalse;
        return *static_cast<juce::Button*> (view.getChildren ().getFirst ());
    }

    /// Clicks a toggle button, as a mouse click or Space on it does, at once (triggerClick () waits for the message
    /// loop).
    static void click (juce::Button& button)
    {
        button.setToggleState (!button.getToggleState (), juce::sendNotificationSync);
    }

    /// Clicks a toggle button with the shift key down, as a shift+click or a shift+Space on it does.
    static void shiftClick (juce::Button& button)
    {
        const auto before                    = juce::ModifierKeys::currentModifiers;
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys (juce::ModifierKeys::shiftModifier);
        click (button);
        juce::ModifierKeys::currentModifiers = before;
    }

    /// True if some visible label in the view shows this text.
    static bool shows (EndpointView& view, const juce::String& text)
    {
        for (auto* c : view.getChildren ())
            if (auto* l = dynamic_cast<juce::Label*> (c); l != nullptr && l->isVisible () && l->getText () == text)
                return true;
        return false;
    }

    /// What a screen reader reads as the row's description.
    static juce::String description (EndpointView& view)
    {
        // made directly: JUCE makes one for a view only once it is on screen
        const auto handler = view.createAccessibilityHandler ();
        return handler != nullptr ? handler->getDescription () : juce::String ();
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
                  // three lines of 24 px text, at least: the name, the status line, the counts
                  expectGreaterOrEqual (large, 72);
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
                  expect (shows (view, "Not published"));
                  expect (!shows (view, "Rx:"));
                  expect (!shows (view, "Tx:"));
                  expectEquals (description (view), juce::String ("Not published"));

                  own.isInputAlive  = true;
                  own.isOutputAlive = true;
                  expect (!shows (view, "Not published"));
                  expect (shows (view, "Receive and send"));
                  expect (shows (view, "Rx:"));
                  expect (shows (view, "Tx:"));
              });

        test ("another endpoint's row never says it is not published", [&] ()
              {
                  AppContext context { juce::File () };
                  MidiEndpointProperties other { juce::ump::EndpointId {} };
                  EndpointView view { context, other };
                  expect (!shows (view, "Not published"));
                  // never seen alive: no direction, so both counts
                  expect (shows (view, "Rx:"));
                  expect (shows (view, "Tx:"));
              });

        test ("a row says its direction and shows only the counts that apply", [&] ()
              {
                  AppContext context { juce::File () };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.isInputAlive = true;
                  endpoint.rxCount      = 120;
                  endpoint.txCount      = 4;
                  EndpointView view { context, endpoint };
                  expect (shows (view, "Receive only"));
                  expect (shows (view, "Rx:"));
                  expect (!shows (view, "Tx:"));
                  expectEquals (description (view), juce::String ("Received 120"));

                  endpoint.isOutputAlive = true;
                  expect (shows (view, "Receive and send"));
                  expect (shows (view, "Rx:") && shows (view, "Tx:"));
                  expectEquals (description (view), juce::String ("Received 120, sent 4"));

                  endpoint.isInputAlive = false;
                  expect (shows (view, "Send only"));
                  expect (!shows (view, "Rx:"));
                  expect (shows (view, "Tx:"));
                  expectEquals (description (view), juce::String ("Sent 4"));
              });

        test ("disconnecting adds Disconnected to the status line and keeps the counts; reconnecting takes it away",
              [&] ()
              {
                  AppContext context { juce::File () };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.isInputAlive = true;
                  endpoint.rxCount      = 120;
                  EndpointView view { context, endpoint };
                  const auto disconnected = juce::String::fromUTF8 ("Receive only \xc2\xb7 Disconnected");

                  endpoint.isInputAlive = false;
                  expect (shows (view, disconnected));
                  expect (shows (view, "Rx:"));
                  expect (shows (view, "120"));
                  expectEquals (description (view), juce::String ("Disconnected, received 120"));

                  endpoint.isInputAlive = true;
                  expect (shows (view, "Receive only"));
                  expect (!shows (view, disconnected));
              });

        test ("a plain click on the eye hides the endpoint; a shift+click asks for a solo and hides nothing",
              [&] ()
              {
                  AppContext context { juce::File () };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  EndpointView view { context, endpoint };

                  click (eye (view));
                  expect (endpoint.hide.get ());
                  expect (!endpoint.soloRequested.get ());
                  click (eye (view));
                  expect (!endpoint.hide.get ());

                  shiftClick (eye (view));
                  expect (endpoint.soloRequested.get ());
                  expect (!endpoint.hide.get ());
                  expect (!eye (view).getToggleState (), "the eye stays open until the solo hides the others");
              });

        test ("a soloed endpoint's eye says so, and that a click ends the solo",
              [&] ()
              {
                  AppContext context { juce::File () };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.name = "Synth";
                  EndpointView view { context, endpoint };
                  expect (!eye (view).getTooltip ().contains ("solo"), "not soloed");

                  endpoint.solo = true;
                  expectEquals (eye (view).getTitle (), juce::String ("Synth is soloed in the event list. Click to end the solo"));
                  expect (eye (view).getTooltip ().containsIgnoreCase ("click any eye to end the solo"), eye (view).getTooltip ());

                  endpoint.solo = false;
                  expectEquals (eye (view).getTitle (), juce::String ("Hide Synth in the event list"));
                  expect (eye (view).getTooltip ().containsIgnoreCase ("shift-click to show only this endpoint"),
                          eye (view).getTooltip ());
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
