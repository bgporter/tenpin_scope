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

    /// The view's button whose title, as a screen reader reads it, starts with this.
    static juce::Button& button (EndpointView& view, const juce::String& titleStart)
    {
        for (auto* c : view.getChildren ())
            if (auto* b = dynamic_cast<juce::Button*> (c); b != nullptr && b->getTitle ().startsWith (titleStart))
                return *b;
        jassertfalse;
        static juce::TextButton none;
        return none;
    }

    static bool engaged (juce::Button& b)
    {
        auto* endpointButton = dynamic_cast<EndpointButton*> (&b);
        return endpointButton != nullptr && endpointButton->isEngaged ();
    }

    /// Clicks a button at once (triggerClick () waits for the message loop).
    static void click (juce::Button& b) { b.onClick (); }

    /// Clicks a button with the shift key down, as a shift+click or a shift+Space on it does.
    static void shiftClick (juce::Button& b)
    {
        const auto before                    = juce::ModifierKeys::currentModifiers;
        juce::ModifierKeys::currentModifiers = juce::ModifierKeys (juce::ModifierKeys::shiftModifier);
        click (b);
        juce::ModifierKeys::currentModifiers = before;
    }

    static juce::String utf8 (const char* text) { return juce::String (juce::CharPointer_UTF8 (text)); }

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

    /// The visible child with this component ID, if any.
    static juce::Component* visibleChild (EndpointView& view, const juce::String& id)
    {
        auto* child = view.findChildWithID (id);
        return child != nullptr && child->isVisible () ? child : nullptr;
    }

    /// How many buttons a click or the keyboard can reach.
    static int usableButtons (EndpointView& view)
    {
        int count = 0;
        for (auto* c : view.getChildren ())
            if (auto* b = dynamic_cast<juce::Button*> (c);
                b != nullptr && b->isVisible () && b->getWantsKeyboardFocus ())
                ++count;
        return count;
    }

    void runTest () override
    {
#if JUCE_DEBUG
        test ("a condensed card is one line: the name, and no status, counts or buttons", [&] ()
              {
                  AppContext context { juce::File () };
                  _10PinLookAndFeel lookAndFeel { context, juce::File {} };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.name          = "Synth";
                  endpoint.isInputAlive  = true;
                  endpoint.isRestartable = true;
                  EndpointView view { context, endpoint };
                  view.setLookAndFeel (&lookAndFeel);
                  PersistentContext persistent { context };

                  endpoint.condensed = true;
                  expect (shows (view, "Synth"));
                  expect (!shows (view, "Rx:"));
                  expect (!shows (view, utf8 ("MIDI 2.0 \xc2\xb7 Receive only")));
                  expectEquals (usableButtons (view), 0);
                  endpoint.mute = true;
                  endpoint.isOutputAlive = true;
                  expect (!shows (view, "Tx:"), "a change of state brings nothing back");

                  for (const auto textHeight : { 8.f, 14.f, 24.f })
                  {
                      persistent.eventViewContext.textHeight = textHeight;
                      view.sendLookAndFeelChange ();
                      const int condensed = view.getIdealHeight ();
                      endpoint.condensed  = false;
                      expectLessThan (condensed * 2, view.getIdealHeight ());
                      endpoint.condensed = true;
                      view.setSize (200, condensed);
                      expectGreaterOrEqual (tightestLabelRoom (view), 0.f);
                      auto* mark = visibleChild (view, "muteMark");
                      expect (mark != nullptr && view.getLocalBounds ().contains (mark->getBounds ()));
                  }
                  view.setLookAndFeel (nullptr);
              });
#endif

        test ("a condensed card marks whichever of M, S and pause are on, dashed where something else put them on",
              [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.condensed = true;
                  EndpointView view { context, endpoint };
                  const auto mark = [&view] (const char* id)
                  { return dynamic_cast<EndpointButton*> (visibleChild (view, id)); };
                  expect (mark ("muteMark") == nullptr && mark ("soloMark") == nullptr
                          && mark ("pauseMark") == nullptr);

                  endpoint.mute = true;
                  expect (mark ("muteMark") != nullptr && !mark ("muteMark")->isEngaged ());
                  endpoint.mute        = false;
                  endpoint.mutedBySolo = true;
                  expect (mark ("muteMark") != nullptr && mark ("muteMark")->isEngaged ());
                  endpoint.solo = true;
                  expect (mark ("soloMark") != nullptr);
                  endpoint.pause = true;
                  expect (mark ("pauseMark") != nullptr && !mark ("pauseMark")->isEngaged ());
                  runtime.midiProperties.pause = true;
                  expect (mark ("pauseMark") != nullptr && mark ("pauseMark")->isEngaged ());

                  endpoint.condensed = false;
                  expect (mark ("muteMark") == nullptr && mark ("soloMark") == nullptr
                          && mark ("pauseMark") == nullptr);
              });

        test ("the chevron condenses the card and leaves the selection alone", [&] ()
              {
                  AppContext context { juce::File () };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.name          = "Synth";
                  endpoint.endpointIndex = 3;
                  EndpointView view { context, endpoint };
                  view.setSize (200, view.getIdealHeight ());
                  auto& chevron = button (view, "Condense Synth");
                  expectEquals (chevron.getWidth (), 20);
                  expectEquals (chevron.getHeight (), 20);
                  expect (chevron.getWantsKeyboardFocus ());

                  click (chevron);
                  expect (endpoint.condensed.get ());
                  expectEquals (RuntimeContext { context }.selectedEndpoint.get (), -1);
              });

        test ("a click, Space, Return or a screen reader's press on a condensed card expands and selects it", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.endpointIndex = 3;
                  EndpointView view { context, endpoint };
                  const auto expectExpands = [&] (std::function<void ()> act)
                  {
                      endpoint.condensed       = true;
                      runtime.selectedEndpoint = -1;
                      act ();
                      expect (!endpoint.condensed.get ());
                      expectEquals (runtime.selectedEndpoint.get (), 3);
                  };
                  expectExpands (
                      [&]
                      {
                          const auto now = juce::Time::getCurrentTime ();
                          view.mouseDown ({ juce::Desktop::getInstance ().getMainMouseSource (), {}, {}, 0.f, 0.f, 0.f,
                                            0.f, 0.f, &view, &view, now, {}, now, 1, false });
                      });
                  expectExpands ([&] { view.keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)); });
                  expectExpands ([&] { view.keyPressed (juce::KeyPress (juce::KeyPress::returnKey)); });
                  expectExpands (
                      [&]
                      {
                          view.createAccessibilityHandler ()->getActions ().invoke (
                              juce::AccessibilityActionType::press);
                      });
              });

        test ("a screen reader hears that a condensed card is collapsed, with a full card's description", [&] ()
              {
                  AppContext context { juce::File () };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.isInputAlive = true;
                  EndpointView view { context, endpoint };
                  const auto full = description (view);
                  expect (!view.createAccessibilityHandler ()->getCurrentState ().isExpandable ());

                  endpoint.condensed = true;
                  expect (view.createAccessibilityHandler ()->getCurrentState ().isCollapsed ());
                  expectEquals (description (view), full);
              });

        test ("a condensed card's tooltip is its name, when the name is cut off", [&] ()
              {
                  AppContext context { juce::File () };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.name = "A synthesizer with a very long name indeed";
                  EndpointView view { context, endpoint };
                  view.setSize (150, view.getIdealHeight ());
                  expectEquals (view.getTooltip (), juce::String ());
                  endpoint.condensed = true;
                  view.setSize (150, view.getIdealHeight ());
                  expectEquals (view.getTooltip (), endpoint.name.get ());
                  view.setSize (900, view.getIdealHeight ());
                  expectEquals (view.getTooltip (), juce::String ());
              });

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
                  expect (shows (view, utf8 ("MIDI 2.0 \xc2\xb7 Receive and send")));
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

        test ("a row says its protocol and direction and shows only the counts that apply", [&] ()
              {
                  AppContext context { juce::File () };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.isInputAlive = true;
                  endpoint.deviceKind   = static_cast<int> (DeviceKind::midi1Paired);
                  endpoint.rxCount      = 120;
                  endpoint.txCount      = 4;
                  EndpointView view { context, endpoint };
                  expect (shows (view, utf8 ("MIDI 1.0 \xc2\xb7 Receive only")));
                  expect (shows (view, "Rx:"));
                  expect (!shows (view, "Tx:"));
                  expectEquals (description (view), juce::String ("MIDI 1.0, receive only, received 120"));

                  endpoint.deviceKind    = static_cast<int> (DeviceKind::ump);
                  endpoint.isOutputAlive = true;
                  expect (shows (view, utf8 ("MIDI 2.0 \xc2\xb7 Receive and send")));
                  expect (shows (view, "Rx:") && shows (view, "Tx:"));

                  endpoint.isInputAlive = false;
                  expect (shows (view, utf8 ("MIDI 2.0 \xc2\xb7 Send only")));
                  expect (!shows (view, "Rx:"));
                  expect (shows (view, "Tx:"));
              });

        test ("disconnecting puts Disconnected on the status line and keeps the counts", [&] ()
              {
                  AppContext context { juce::File () };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.isInputAlive = true;
                  endpoint.rxCount      = 120;
                  EndpointView view { context, endpoint };

                  endpoint.isInputAlive = false;
                  expect (shows (view, utf8 ("MIDI 2.0 \xc2\xb7 Disconnected")));
                  expect (shows (view, "Rx:"));
                  expect (shows (view, "120"));

                  endpoint.isInputAlive = true;
                  expect (shows (view, utf8 ("MIDI 2.0 \xc2\xb7 Receive only")));
              });

        test ("M mutes and unmutes the endpoint and is on while it is muted", [&] ()
              {
                  AppContext context { juce::File () };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.name         = "Synth";
                  endpoint.isInputAlive = true;
                  EndpointView view { context, endpoint };
                  auto& mute = button (view, "Mute Synth");

                  click (mute);
                  expect (endpoint.mute.get () && mute.getToggleState ());
                  expect (shows (view, utf8 ("MIDI 2.0 \xc2\xb7 Muted")));
                  expect (!endpoint.soloRequested.get () && !endpoint.soloOnlyRequested.get ());
                  click (mute);
                  expect (!endpoint.mute.get () && !mute.getToggleState ());
              });

        test ("S asks to join or leave the solo; shift+click asks to solo only this one", [&] ()
              {
                  AppContext context { juce::File () };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.name = "Synth";
                  EndpointView view { context, endpoint };
                  auto& solo = button (view, "Solo Synth");

                  click (solo);
                  expect (endpoint.soloRequested.get () && !endpoint.soloOnlyRequested.get ());
                  endpoint.soloRequested = false;
                  shiftClick (solo);
                  expect (endpoint.soloOnlyRequested.get () && !endpoint.soloRequested.get ());
                  expect (!solo.getToggleState (), "on only once the controller says it is soloed");
                  endpoint.solo = true;
                  expect (solo.getToggleState ());
              });

        test ("an endpoint muted by another's solo shows M engaged, not on, and says why", [&] ()
              {
                  AppContext context { juce::File () };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.name         = "Synth";
                  endpoint.isInputAlive = true;
                  EndpointView view { context, endpoint };
                  auto& mute = button (view, "Mute Synth");

                  endpoint.mutedBySolo = true;
                  expect (engaged (mute));
                  expect (!mute.getToggleState ());
                  expect (mute.getTitle ().containsIgnoreCase ("muted by solo"), mute.getTitle ());
                  expect (shows (view, utf8 ("MIDI 2.0 \xc2\xb7 Muted by solo")));

                  endpoint.mutedBySolo = false;
                  expect (!engaged (mute));
              });

        test ("pause stays on its own icon, and is engaged and can't be clicked while everything is paused", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.name         = "Synth";
                  endpoint.isInputAlive = true;
                  EndpointView view { context, endpoint };
                  auto& pause = button (view, "Pause Synth");

                  click (pause);
                  expect (endpoint.pause.get () && pause.getToggleState ());
                  expect (shows (view, utf8 ("MIDI 2.0 \xc2\xb7 Paused")));
                  click (pause);

                  runtime.midiProperties.pause = true;
                  expect (!pause.isEnabled ());
                  expect (engaged (pause));
                  expect (shows (view, utf8 ("MIDI 2.0 \xc2\xb7 Paused")));
              });

        test ("muting dims the card's text but not its buttons, and no state changes the card's height", [&] ()
              {
                  AppContext context { juce::File () };
                  _10PinLookAndFeel lookAndFeel { context, juce::File {} };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.name         = "Synth";
                  endpoint.isInputAlive = true;
                  EndpointView view { context, endpoint };
                  view.setLookAndFeel (&lookAndFeel);
                  view.sendLookAndFeelChange ();
                  const auto nameColour = [&view]
                  {
                      for (auto* c : view.getChildren ())
                          if (auto* l = dynamic_cast<juce::Label*> (c); l != nullptr && l->getText () == "Synth")
                              return l->findColour (juce::Label::textColourId);
                      return juce::Colour ();
                  };
                  const auto height = view.getIdealHeight ();
                  const auto full   = nameColour ();
                  view.setSize (200, height);
                  // the row's face, clear of its text and buttons
                  const auto face = [&view] { return view.createComponentSnapshot (view.getLocalBounds ()).getPixelAt (198, 1); };
                  const auto live = face ();

                  endpoint.mute = true;
                  expect (face () != live, "a muted card's background changes too");
                  expect (nameColour () != full);
                  expectEquals (view.getAlpha (), 1.0f);
                  expectEquals (view.getIdealHeight (), height);
                  endpoint.mute  = false;
                  endpoint.pause = true;
                  expect (nameColour () == full, "paused is not dimmed");
                  endpoint.mutedBySolo = true;
                  expect (nameColour () != full);
                  expectEquals (view.getIdealHeight (), height);
                  view.setLookAndFeel (nullptr);
              });

#if JUCE_DEBUG
        test ("the buttons have a row of their own, at least 20 by 20 and clear of each other", [&] ()
              {
                  AppContext context { juce::File () };
                  _10PinLookAndFeel lookAndFeel { context, juce::File {} };
                  MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                  endpoint.isRestartable = true;
                  EndpointView view { context, endpoint };
                  view.setLookAndFeel (&lookAndFeel);
                  PersistentContext persistent { context };

                  for (const auto textHeight : { 8.f, 14.f, 24.f })
                      for (const int width : { 150, 200 })
                      {
                          persistent.eventViewContext.textHeight = textHeight;
                          view.sendLookAndFeelChange ();
                          view.setSize (width, view.getIdealHeight ());
                          view.resized ();
                          std::vector<juce::Rectangle<int>> buttons;
                          int textBottom = 0;
                          for (auto* c : view.getChildren ())
                              if (!c->isVisible ()
                                  || static_cast<juce::Button*> (&button (view, "Condense ")) == c)
                                  continue;
                              else if (dynamic_cast<juce::Button*> (c) != nullptr)
                                  buttons.push_back (c->getBounds ());
                              else
                                  textBottom = std::max (textBottom, c->getBottom ());
                          expectEquals (static_cast<int> (buttons.size ()), 5);
                          for (size_t i = 0; i < buttons.size (); ++i)
                          {
                              const auto& b = buttons[i];
                              expectGreaterOrEqual (b.getWidth (), 20);
                              expectGreaterOrEqual (b.getHeight (), 20);
                              expectGreaterOrEqual (b.getY (), textBottom);
                              expect (view.getLocalBounds ().contains (b), b.toString ());
                              for (size_t j = i + 1; j < buttons.size (); ++j)
                                  expect (!b.intersects (buttons[j]), "overlap at width " + juce::String (width));
                          }
                      }
                  view.setLookAndFeel (nullptr);
              });
#endif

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

                  click (button (one, "Show "));
                  expect (choice.showsDevice (0));
                  click (button (two, "Show "));
                  expect (choice.visible (), "another endpoint replaces what the panel shows");
                  expect (choice.showsDevice (1));
                  expectEquals (RuntimeContext { context }.selectedEndpoint.get (), 1);
                  click (button (two, "Show "));
                  expect (!choice.visible (), "the same endpoint again hides it");
              });
    }
};

static Test_EndpointView test_EndpointView;
