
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

class Test_EventListSettingsView : public TestSuite
{
public:
    Test_EventListSettingsView ()
    : TestSuite ("EventListSettingsView", "view")
    {
    }

    void runTest () override
    {
        using View = EventListSettingsView;

        setup (
            [this] ()
            {
                context = std::make_unique<AppContext> (juce::File ());
                view    = std::make_unique<View> (*context);
            });

        tearDown (
            [this] ()
            {
                view    = nullptr;
                context = nullptr;
            });

        test ("narrow: one column, Messages below the last Packets row",
              [&] ()
              {
                  view->setAvailableWidth (view->twoColumnThreshold () - 200);
                  expect (!view->isTwoColumn ());
                  expectEquals (view->getWidth (), View::kColumnWidth);
                  const auto packets  = view->button (Toggle::packets).getBounds ();
                  const auto messages = view->button (Toggle::messages).getBounds ();
                  expectEquals (messages.getX (), packets.getX ());
                  expect (messages.getY () > view->button (Toggle::undefined).getBottom ());
                  expect (view->button (Toggle::peMessages).getBottom () <= view->getHeight ());
              });

        test ("wide: two columns, Messages beside Packets, panel shorter",
              [&] ()
              {
                  view->setAvailableWidth (view->twoColumnThreshold () - 1);
                  const int oneColumnHeight = view->getHeight ();

                  view->setAvailableWidth (view->twoColumnThreshold () + 300);
                  expect (view->isTwoColumn ());
                  // the columns fit their labels, so together they are about as wide as the top block
                  expectEquals (view->getWidth (), view->twoColumnPanelWidth ());
                  expect (view->getWidth () < View::kColumnWidth + 100);
                  const auto packets  = view->button (Toggle::packets).getBounds ();
                  const auto messages = view->button (Toggle::messages).getBounds ();
                  expectEquals (messages.getY (), packets.getY ());
                  expect (messages.getX () >= packets.getRight () + View::kColumnGap);
                  expect (view->button (Toggle::undefined).getBottom () <= view->getHeight ());
                  expect (view->button (Toggle::peMessages).getBottom () < view->button (Toggle::undefined).getBottom ());
                  expect (view->getHeight () < oneColumnHeight);
              });

        test ("the top block is one column wide and centred in both modes",
              [&] ()
              {
                  for (int available : { view->twoColumnThreshold () - 1, view->twoColumnThreshold () })
                  {
                      view->setAvailableWidth (available);
                      const auto combo   = view->octaveTypeComboBox.getBounds ();
                      const auto groups  = view->groupSelector.buttons.front ().getBounds ().getUnion (
                          view->groupSelector.buttons.back ().getBounds ());
                      const int centre   = view->getWidth () / 2;
                      expect (combo.getWidth () <= View::kColumnWidth);
                      expect (std::abs (combo.getCentreX () - centre) <= 1);
                      expect (std::abs (groups.getCentreX () - centre) <= 1);
                      expect (combo.getBottom () < view->button (Toggle::packets).getY ());
                  }
              });

        test ("two columns: each fits its own labels and the pair is centred",
              [&] ()
              {
                  view->setAvailableWidth (view->twoColumnThreshold () + 300);
                  const int packetsW  = View::columnWidth (view->togglesOf (ToggleSection::packets));
                  const int messagesW = View::columnWidth (view->togglesOf (ToggleSection::messages));
                  expectEquals (view->button (Toggle::messages).getX () - view->button (Toggle::packets).getX (),
                                packetsW + View::kColumnGap);
                  const int pairLeft  = view->button (Toggle::packets).getX ();
                  const int pairRight = view->button (Toggle::messages).getX () + messagesW - 2 * 6; // less its margins
                  expect (std::abs (pairLeft - (view->getWidth () - pairRight)) <= 1);
              });

        test ("every filter toggle is wide enough for its label in both modes",
              [&] ()
              {
                  for (int available : { view->twoColumnThreshold () - 1, view->twoColumnThreshold () })
                  {
                      view->setAvailableWidth (available);
                      for (const auto& toggles : { view->togglesOf (ToggleSection::packets), view->togglesOf (ToggleSection::messages) })
                          for (const auto& item : toggles)
                          {
                              expect (item.button->getWidth () >= View::toggleWidthToFit (*item.button),
                                      item.button->getButtonText ());
                              expect (item.button->getRight () <= view->getWidth (), item.button->getButtonText ());
                          }
                  }
              });

        test ("every toggle's button sets and clears its property",
              [&] ()
              {
                  PersistentContext pc { *context };
                  auto& evc = pc.eventViewContext;
                  for (const auto& spec : toggleTable)
                  {
                      auto& b        = view->button (spec.toggle);
                      const auto& id = identifierOf (spec.toggle);
                      expectEquals (b.getButtonText (), juce::String (spec.label));
                      expect (b.getToggleState (), spec.id);

                      b.setToggleState (false, juce::sendNotificationSync);
                      expect (!evc.getattr<bool> (id, true), spec.id);
                      b.setToggleState (true, juce::sendNotificationSync);
                      expect (evc.getattr<bool> (id, false), spec.id);

                      // and follows the property when something else changes it
                      evc.setattr<bool> (id, false);
                      expect (!b.getToggleState (), spec.id);
                      evc.setattr<bool> (id, true);
                  }
              });

        test ("a child button is disabled when an ancestor is off",
              [&] ()
              {
                  PersistentContext pc { *context };
                  auto& evc = pc.eventViewContext;
                  for (const auto& spec : toggleTable)
                      expect (view->button (spec.toggle).isEnabled (), spec.id);

                  evc.setattr<bool> (identifierOf (Toggle::packets), false);
                  expect (view->button (Toggle::packets).isEnabled ());
                  expect (!view->button (Toggle::channelVoice).isEnabled ());
                  expect (!view->button (Toggle::noteOnOff).isEnabled ());
                  expect (!view->button (Toggle::mixedData).isEnabled ());
                  expect (view->button (Toggle::sysex7Message).isEnabled ());

                  evc.setattr<bool> (identifierOf (Toggle::packets), true);
                  evc.setattr<bool> (identifierOf (Toggle::data8), false);
                  expect (view->button (Toggle::data8).isEnabled ());
                  expect (!view->button (Toggle::sysex8Packets).isEnabled ());
                  expect (view->button (Toggle::noteOnOff).isEnabled ());

                  evc.setattr<bool> (identifierOf (Toggle::messages), false);
                  expect (!view->button (Toggle::peChunks).isEnabled ());
                  expect (view->button (Toggle::rx).isEnabled ());
              });

        test ("show all turns every toggle back on",
              [&] ()
              {
                  PersistentContext pc { *context };
                  for (const auto& spec : toggleTable)
                      view->button (spec.toggle).setToggleState (false, juce::sendNotificationSync);
                  view->showAllButton.onClick ();
                  for (const auto& spec : toggleTable)
                      expect (view->button (spec.toggle).getToggleState (), spec.id);
                  expect (!FilterSettings::from (pc.eventViewContext).isNarrowed ());
              });

        test ("the threshold: one pixel below is one column, at it is two",
              [&] ()
              {
                  view->setAvailableWidth (view->twoColumnThreshold () - 1);
                  expect (!view->isTwoColumn ());
                  view->setAvailableWidth (view->twoColumnThreshold ());
                  expect (view->isTwoColumn ());
                  view->setAvailableWidth (view->twoColumnThreshold () - 1);
                  expect (!view->isTwoColumn ());
                  expectEquals (view->getWidth (), View::kColumnWidth);
              });
    }

private:
    std::unique_ptr<AppContext> context;
    std::unique_ptr<EventListSettingsView> view;
};

static Test_EventListSettingsView testEventListSettingsView;
