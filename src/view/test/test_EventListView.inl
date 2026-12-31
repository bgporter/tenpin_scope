// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "view/lookAndFeel.h"
#include "midi/ump/channelVoice2.h"

class Test_EventListView : public TestSuite
{
public:
    Test_EventListView ()
    : TestSuite ("EventListView", "view")
    {
    }

    void runTest () override
    {
        static constexpr int wide   = 3000;
        static constexpr int medium = 700;
        static constexpr int narrow = rowLayout::minWrapWidth + 20;
        static constexpr int viewH  = 300;

        setup (
            [this] ()
            {
                context     = std::make_unique<AppContext> (juce::File ());
                lookAndFeel = std::make_unique<_10PinLookAndFeel> (*context, juce::File {});
                // EventView's values take their fonts from the default look and feel, as in the app
                juce::LookAndFeel::setDefaultLookAndFeel (lookAndFeel.get ());
                addRows (100);
                list     = std::make_unique<EventListView> (*context);
                viewport = std::make_unique<juce::Viewport> ();
                viewport->setSize (wide, viewH);
                viewport->setViewedComponent (list.get (), false);
                list->widthChanged (wide);
            });

        tearDown (
            [this] ()
            {
                viewport = nullptr;
                list     = nullptr;
                juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
                lookAndFeel = nullptr;
                context     = nullptr;
            });

        test ("the first width is measured at once",
              [&] ()
              {
                  expect (list->getHeight () > 0);
                  expect (heightAt (narrow) > list->getHeight ()); // rows wrap, so the tests below can see a rebuild
              });

        test ("a new width is measured only after it stops changing",
              [&] ()
              {
                  const int before = list->getHeight ();
                  list->widthChanged (narrow);
                  juce::Timer::callPendingTimersSynchronously ();
                  expectEquals (list->getWidth (), narrow);
                  expectEquals (list->getHeight (), before);
                  expectEquals (list->getChildComponent (0)->getWidth (), narrow);
                  wait (EventListView::rebuildDelayMs * 2);
                  expectEquals (list->getHeight (), heightAt (narrow));
              });

        test ("each change of width restarts the delay",
              [&] ()
              {
                  // a busy machine can sleep past the whole delay, which says nothing about the list: start again
                  constexpr int maxAttempts { 20 };
                  const int before = list->getHeight ();
                  const auto changesInTime = [&] (int width)
                  {
                      const auto start = juce::Time::getMillisecondCounterHiRes ();
                      list->widthChanged (width);
                      wait (EventListView::rebuildDelayMs * 7 / 10);
                      return juce::Time::getMillisecondCounterHiRes () - start < EventListView::rebuildDelayMs;
                  };
                  bool inTime = false;
                  for (int attempt = 0; attempt < maxAttempts && !inTime; ++attempt)
                  {
                      list->widthChanged (wide);
                      wait (EventListView::rebuildDelayMs * 2);
                      inTime = changesInTime (medium) && changesInTime (narrow);
                  }
                  expect (inTime, "this machine is too slow to tell");
                  expectEquals (list->getHeight (), before);
                  wait (EventListView::rebuildDelayMs);
                  expectEquals (list->getHeight (), heightAt (narrow));
              });

        test ("an unchanged width measures nothing",
              [&] ()
              {
                  const int before = list->getHeight ();
                  viewport->setSize (wide, viewH * 2);
                  list->widthChanged (wide);
                  wait (EventListView::rebuildDelayMs * 2);
                  expectEquals (list->getHeight (), before);
              });

        test ("rows arriving while a rebuild is pending end up measured at the new width",
              [&] ()
              {
                  list->widthChanged (narrow);
                  addRows (10);
                  wait (EventListView::rebuildDelayMs * 2);
                  expectEquals (list->getHeight (), heightAt (narrow));
              });

        test ("the rows in view, and only those near them, have views placed where their rows are",
              [&] ()
              {
                  // down, a little up (views added above), to the bottom, and a jump up
                  const int h = list->getHeight ();
                  for (const int y : { 0, h / 2, h / 2 - 30, h, h / 3 })
                  {
                      scrollTo (y);
                      const auto area = viewport->getViewArea ();
                      std::vector<int> tops;
                      int lowest = 0;
                      for (auto* child : list->getChildren ())
                      {
                          tops.push_back (child->getY ());
                          lowest = std::max (lowest, child->getBottom ());
                      }
                      std::sort (tops.begin (), tops.end ());
                      expect (!tops.empty () && tops.front () <= area.getY (), "from the top edge");
                      if (area.getY () > 200)
                          expect (std::count_if (tops.begin (), tops.end (), [&] (int t) { return t <= area.getY (); })
                                      >= 1 + EventListRows::margin,
                                  "and the margin above it");
                      expect (lowest >= std::min (area.getBottom (), list->getHeight ()), "to the bottom edge");
                      expect (tops.size () < 40, "not every row");
                      for (size_t i = 1; i < tops.size (); ++i)
                          expect (tops[i] > tops[i - 1], "one view a row, one under the other");
                  }
              });

        test ("new rows scroll the list to the bottom while it follows; held or scrolled away, it stays",
              [&] ()
              {
                  scrollTo (list->getHeight ());
                  addRows (10);
                  expect (isAtBottom ());

                  list->handleKey (juce::KeyPress (juce::KeyPress::upKey));
                  list->handleKey (juce::KeyPress (juce::KeyPress::upKey));
                  const int held = viewport->getViewPositionY ();
                  addRows (10);
                  expectEquals (viewport->getViewPositionY (), held, "a selected row above the last holds it");

                  list->handleKey (juce::KeyPress (juce::KeyPress::escapeKey));
                  scrollTo (0);
                  addRows (10);
                  expectEquals (viewport->getViewPositionY (), 0, "scrolled away");
              });

        test ("rows dropped at the event limit leave what is on screen where it is, until it goes",
              [&] ()
              {
                  const int rowH  = list->getHeight () / 100;
                  const auto drop = [this] (int count)
                  {
                      auto& log = context->capture->log;
                      log.dropBefore (log.firstSequence () + static_cast<uint64_t> (count));
                      addRows (count);
                  };
                  const auto tops = [this]
                  {
                      std::vector<int> found;
                      for (auto* child : list->getChildren ())
                          if (const int y = child->getY () - viewport->getViewPositionY (); y >= 0 && y < viewH)
                              found.push_back (y);
                      std::sort (found.begin (), found.end ());
                      return found;
                  };
                  scrollTo (list->getHeight () / 2);
                  const int y       = viewport->getViewPositionY ();
                  const auto before = tops ();
                  drop (10);
                  expectEquals (list->getHeight (), 100 * rowH);
                  expectEquals (viewport->getViewPositionY (), y - 10 * rowH);
                  expect (tops () == before);

                  drop (60); // past what was on screen
                  expectEquals (viewport->getViewPositionY (), 0);
                  expect (!tops ().empty () && tops ().front () == 0);

                  scrollTo (list->getHeight ());
                  drop (10);
                  expect (isAtBottom (), "still following");
                  drop (100); // every row at once
                  expect (isAtBottom ());
                  expectEquals (list->getHeight (), heightAt (wide));
              });

        test ("Esc leaves no row selected",
              [&] ()
              {
                  scrollTo (list->getHeight ());
                  list->handleKey (juce::KeyPress (juce::KeyPress::upKey));
                  expect (list->handleKey (juce::KeyPress (juce::KeyPress::escapeKey)));
                  expect (!list->handleKey (juce::KeyPress (juce::KeyPress::escapeKey)), "nothing to clear");
              });

        test ("Enter shows the selected row's record in the detail panel, whatever the row; Enter again hides it",
              [&] ()
              {
                  scrollTo (list->getHeight ());
                  list->handleKey (juce::KeyPress (juce::KeyPress::upKey));
                  const auto shown = context->capture->view.sequence (context->capture->view.size () - 1);
                  expect (list->handleKey (juce::KeyPress (juce::KeyPress::returnKey)));
                  expect (DetailChoice { *context }.showsRecord (shown), "a note on, which is not expandable");
                  list->handleKey (juce::KeyPress (juce::KeyPress::spaceKey));
                  expect (!DetailChoice { *context }.showsRecord (shown));
              });

        test ("a list showing the last row stays at the bottom as the window shrinks",
              [&] ()
              {
                  scrollTo (list->getHeight ());
                  // as in DataView, the list hears of scroll bar moves, some of them while the viewport resizes
                  ScrollForwarder forwarder { *list, *viewport };
                  list->resizeViewport ({ narrow, viewH / 3 }, narrow);
                  expect (isAtBottom ());
                  wait (EventListView::rebuildDelayMs * 2);
                  expect (isAtBottom ());
              });

        test ("a list showing the last row stays at the bottom when it only gets shorter, and still follows",
              [&] ()
              {
                  scrollTo (list->getHeight ());
                  ScrollForwarder forwarder { *list, *viewport };
                  // the detail panel opening, or the window's bottom edge dragged up: the width stays
                  list->resizeViewport ({ wide, viewH / 3 }, wide);
                  expect (isAtBottom ());
                  addRows (1);
                  expect (isAtBottom ());
              });

        test ("a list scrolled away from the bottom keeps its proportional position",
              [&] ()
              {
                  scrollTo (list->getHeight () / 2);
                  const double before = viewport->getViewPositionY () / (double) list->getHeight ();
                  list->widthChanged (narrow);
                  list->visibleAreaChanged (viewport->getViewArea ());
                  wait (EventListView::rebuildDelayMs * 2);
                  expectWithinAbsoluteError (viewport->getViewPositionY () / (double) list->getHeight (), before, 0.01);
              });

        test ("a drag that starts while a rebuild is pending puts it off until the drag ends",
              [&] ()
              {
                  const int before = list->getHeight ();
                  list->widthChanged (narrow);
                  PersistentContext { *context }.dragging = true;
                  wait (EventListView::rebuildDelayMs * 2);
                  expectEquals (list->getHeight (), before);
              });

        test ("while a resize handle is dragged, no timer measures the rows",
              [&] ()
              {
                  const int before = list->getHeight ();
                  list->widthChanged (medium);
                  PersistentContext { *context }.dragging = true;
                  list->widthChanged (narrow);
                  wait (EventListView::rebuildDelayMs * 2);
                  expectEquals (list->getHeight (), before);
              });
    }

private:
    struct ScrollForwarder : juce::ScrollBar::Listener
    {
        ScrollForwarder (EventListView& theList, juce::Viewport& thePort)
        : list { theList }
        , port { thePort }
        {
            port.getVerticalScrollBar ().addListener (this);
        }
        ~ScrollForwarder () override { port.getVerticalScrollBar ().removeListener (this); }
        void scrollBarMoved (juce::ScrollBar*, double) override { list.visibleAreaChanged (port.getViewArea ()); }

        EventListView& list;
        juce::Viewport& port;
    };

    void addRows (int count)
    {
        using namespace scope;
        using namespace midi_literals;
        for (int i = 0; i < count; ++i)
            context->capture->log.append (Packet (Midi2NoteOn (1_gr, 1_ch, 60, 0x8000)));
        context->capture->view.update ();
    }

    /// The content height of a list measured at this width from the start.
    int heightAt (int width)
    {
        EventListView fresh { *context };
        juce::Viewport port;
        port.setViewedComponent (&fresh, false);
        fresh.widthChanged (width);
        return fresh.getHeight ();
    }

    /// Lets this much time pass, then runs any timer that came due.
    static void wait (int ms)
    {
        juce::Thread::sleep (ms);
        juce::Timer::callPendingTimersSynchronously ();
    }

    void scrollTo (int y)
    {
        viewport->setViewPosition (0, y);
        list->visibleAreaChanged (viewport->getViewArea ());
    }

    bool isAtBottom () const { return viewport->getViewArea ().getBottom () >= list->getHeight (); }

    std::unique_ptr<AppContext> context;
    std::unique_ptr<_10PinLookAndFeel> lookAndFeel;
    std::unique_ptr<EventListView> list;
    std::unique_ptr<juce::Viewport> viewport;
};

static Test_EventListView testEventListView;
