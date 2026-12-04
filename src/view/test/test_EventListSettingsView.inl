
/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to so, subject to the following conditions:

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
                  const auto packets  = view->showPacketsButton.getBounds ();
                  const auto messages = view->showMessagesButton.getBounds ();
                  expectEquals (messages.getX (), packets.getX ());
                  expect (messages.getY () > view->showUndefinedButton.getBottom ());
                  expect (view->showPeMessagesButton.getBottom () <= view->getHeight ());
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
                  const auto packets  = view->showPacketsButton.getBounds ();
                  const auto messages = view->showMessagesButton.getBounds ();
                  expectEquals (messages.getY (), packets.getY ());
                  expect (messages.getX () >= packets.getRight () + View::kColumnGap);
                  expect (view->showUndefinedButton.getBottom () <= view->getHeight ());
                  expect (view->showPeMessagesButton.getBottom () < view->showUndefinedButton.getBottom ());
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
                      expect (combo.getBottom () < view->showPacketsButton.getY ());
                  }
              });

        test ("two columns: each fits its own labels and the pair is centred",
              [&] ()
              {
                  view->setAvailableWidth (view->twoColumnThreshold () + 300);
                  const int packetsW  = View::columnWidth (view->packetRows ());
                  const int messagesW = View::columnWidth (view->messageRows ());
                  expectEquals (view->showMessagesButton.getX () - view->showPacketsButton.getX (),
                                packetsW + View::kColumnGap);
                  const int pairLeft  = view->showPacketsButton.getX ();
                  const int pairRight = view->showMessagesButton.getX () + messagesW - 2 * 6; // less its margins
                  expect (std::abs (pairLeft - (view->getWidth () - pairRight)) <= 1);
              });

        test ("every filter toggle is wide enough for its label in both modes",
              [&] ()
              {
                  for (int available : { view->twoColumnThreshold () - 1, view->twoColumnThreshold () })
                  {
                      view->setAvailableWidth (available);
                      for (const auto& rows : { view->packetRows (), view->messageRows () })
                          for (const auto& row : rows)
                          {
                              expect (row.button->getWidth () >= View::toggleWidthToFit (*row.button),
                                      row.button->getButtonText ());
                              expect (row.button->getRight () <= view->getWidth (), row.button->getButtonText ());
                          }
                  }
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
