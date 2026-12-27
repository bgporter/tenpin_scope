// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_DeviceView : public TestSuite
{
public:
    Test_DeviceView ()
    : TestSuite ("DeviceView", "view")
    {
    }

    /// The viewport the endpoint rows scroll in.
    juce::Viewport& viewport ()
    {
        for (auto* c : view->getChildren ())
            if (auto* v = dynamic_cast<juce::Viewport*> (c))
                return *v;
        jassertfalse;
        static juce::Viewport none;
        return none;
    }

    /// The endpoint rows, top to bottom.
    std::vector<EndpointView*> rows ()
    {
        std::vector<EndpointView*> found;
        if (auto* content = viewport ().getViewedComponent ())
            for (auto* c : content->getChildren ())
                if (auto* row = dynamic_cast<EndpointView*> (c))
                    found.push_back (row);
        std::sort (found.begin (), found.end (), [] (auto* a, auto* b) { return a->getY () < b->getY (); });
        return found;
    }

    /// Lists another endpoint, as MidiController does.
    void addEndpoint ()
    {
        auto endpoint           = std::make_unique<MidiEndpointProperties> (juce::ump::EndpointId {});
        endpoint->endpointIndex = static_cast<int> (endpoints.size ());
        endpoint->name          = "Endpoint " + juce::String (endpoints.size ());
        MidiProperties { RuntimeContext { *context } }.endpoints.append (endpoint.get ());
        endpoints.push_back (std::move (endpoint));
    }

    /// Expects the rows one under the next from the top, each as tall as it needs; returns how tall they are together.
    int expectStacked (const std::vector<EndpointView*>& all)
    {
        int y = 0;
        for (auto* row : all)
        {
            expectEquals (row->getY (), y);
            expectEquals (row->getHeight (), row->getIdealHeight ());
            y += row->getHeight ();
        }
        return y;
    }

    void select (int endpointIndex) { RuntimeContext { *context }.selectedEndpoint = endpointIndex; }

    /// True if the whole row shows in the viewport.
    bool fullyShows (EndpointView* row)
    {
        return viewport ().getViewArea ().contains (row->getBounds ());
    }

    void runTest () override
    {
        // a sidebar with room for about three rows at the starting text size
        static constexpr int listW = 200;
        static constexpr int listH = 300;
        static constexpr int numEndpoints = 10;

        setup (
            [this] ()
            {
                context     = std::make_unique<AppContext> (juce::File ());
                lookAndFeel = std::make_unique<_10PinLookAndFeel> (*context, juce::File {});
                juce::LookAndFeel::setDefaultLookAndFeel (lookAndFeel.get ());
                for (int i = 0; i < numEndpoints; ++i)
                    addEndpoint ();
                view = std::make_unique<DeviceView> (*context);
                view->setSize (listW, listH);
            });

        tearDown (
            [this] ()
            {
                view = nullptr;
                endpoints.clear ();
                juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
                lookAndFeel = nullptr;
                context     = nullptr;
            });

        test ("the rows are stacked in a scrolling list, each as tall as it needs", [&] ()
              {
                  const auto all = rows ();
                  expectEquals (static_cast<int> (all.size ()), numEndpoints);
                  const int y = expectStacked (all);
                  expectEquals (viewport ().getViewedComponent ()->getHeight (), y);
                  expectEquals (viewport ().getHeight (), listH);
                  expect (y > listH, "the list is longer than the sidebar, so it scrolls");
              });

        test ("selecting an endpoint scrolls the list just enough to show its whole row", [&] ()
              {
                  const auto all = rows ();
                  expectEquals (viewport ().getViewPositionY (), 0);
                  select (6);
                  expect (fullyShows (all[6]));
                  expectEquals (viewport ().getViewArea ().getBottom (), all[6]->getBottom (), "scrolled down to it");
                  select (2);
                  expectEquals (viewport ().getViewPositionY (), all[2]->getY (), "scrolled up to it");
                  select (3);
                  expectEquals (viewport ().getViewPositionY (), all[2]->getY (), "a row in view moves nothing");
              });

        test ("the keyboard focus moving onto a row, or one of its buttons, scrolls that row into view", [&] ()
              {
                  // as JUCE tells the view once the focus has moved: a test can't give a component the focus
                  const auto all = rows ();
                  juce::Component* button = nullptr;
                  for (auto* c : all[7]->getChildren ())
                      if (dynamic_cast<juce::Button*> (c) != nullptr && c->isVisible ())
                          button = c;
                  expect (button != nullptr);
                  view->globalFocusChanged (button);
                  expect (fullyShows (all[7]));
                  view->globalFocusChanged (all[1]);
                  expectEquals (viewport ().getViewPositionY (), all[1]->getY ());
                  view->globalFocusChanged (nullptr);
                  view->globalFocusChanged (view.get ());
                  expectEquals (viewport ().getViewPositionY (), all[1]->getY (), "focus elsewhere moves nothing");
              });

        test ("the window coming back to the front, with the focus where it was, doesn't move the list", [&] ()
              {
                  // JUCE tells the view about the focus again when the window becomes active, though it hasn't moved
                  const auto all = rows ();
                  view->globalFocusChanged (all[7]);
                  viewport ().setViewPosition (0, 0);
                  view->globalFocusChanged (all[7]);
                  expectEquals (viewport ().getViewPositionY (), 0);
              });

        test ("an endpoint selected before the list has a size is shown once it has one", [&] ()
              {
                  view = nullptr;
                  select (8);
                  view = std::make_unique<DeviceView> (*context);
                  view->setSize (listW, listH);
                  expect (fullyShows (rows ()[8]));
              });

        test ("an endpoint arriving, leaving or changing state doesn't move the list", [&] ()
              {
                  select (4);
                  viewport ().setViewPosition (0, 100);
                  addEndpoint ();
                  expectEquals (static_cast<int> (rows ().size ()), numEndpoints + 1);
                  expectEquals (viewport ().getViewPositionY (), 100, "arriving");
                  endpoints[4]->isInputAlive = true;
                  endpoints[5]->isOutputAlive = true;
                  expectEquals (viewport ().getViewPositionY (), 100, "changing state");
                  MidiProperties { RuntimeContext { *context } }.endpoints.remove (numEndpoints);
                  expectEquals (static_cast<int> (rows ().size ()), numEndpoints);
                  expectEquals (viewport ().getViewPositionY (), 100, "leaving");
              });

        test ("condensing and expanding restacks the list, and the selected card stays in view", [&] ()
              {
                  select (6);
                  const auto all = rows ();
                  const int full = all[0]->getHeight ();
                  for (auto& endpoint : endpoints)
                      endpoint->condensed = true;
                  expectLessThan (all[0]->getHeight (), full);
                  expectEquals (viewport ().getViewedComponent ()->getHeight (), expectStacked (all));
                  expect (fullyShows (all[6]));
                  for (auto& endpoint : endpoints)
                      endpoint->condensed = false;
                  expectStacked (all);
                  expect (fullyShows (all[6]));
              });

        test ("on screen, a card slides to its new height, and those below move with it", [&] ()
              {
                  auto owned  = std::make_unique<friz::AsyncController> ();
                  auto& clock = *owned;
                  view->animateWith (std::move (owned));
                  const auto all = rows ();
                  const int full = all[0]->getHeight ();
                  const auto visibleButtons = [&]
                  {
                      int count = 0;
                      for (auto* c : all[0]->getChildren ())
                          count += dynamic_cast<juce::Button*> (c) != nullptr && c->isVisible () ? 1 : 0;
                      return count;
                  };
                  const int buttons = visibleButtons ();

                  endpoints[0]->condensed = true;
                  const int oneLine = all[0]->getIdealHeight ();
                  expectEquals (all[0]->getHeight (), full, "it starts from the height it had");
                  clock.gotoTime (1000);
                  clock.gotoTime (1050);
                  const int partWay = all[0]->getHeight ();
                  expect (partWay < full && partWay > oneLine);
                  expectEquals (all[1]->getY (), partWay);
                  expectEquals (visibleButtons (), buttons, "it keeps its buttons until it has closed");

                  // turned back part way
                  endpoints[0]->condensed = false;
                  clock.gotoTime (1060);
                  expectEquals (all[0]->getHeight (), partWay, "no jump");
                  clock.gotoTime (1300);
                  expectEquals (all[0]->getHeight (), full);
                  clock.gotoTime (1310);
                  expect (!clock.isRunning ());

                  endpoints[0]->condensed = true;
                  clock.gotoTime (2000);
                  clock.gotoTime (2200);
                  expectEquals (all[0]->getHeight (), oneLine);
                  expectEquals (visibleButtons (), 0);
                  expectStacked (all);
              });

        test ("an endpoint arriving during a slide is full size at once, and ends the slide", [&] ()
              {
                  auto owned  = std::make_unique<friz::AsyncController> ();
                  auto& clock = *owned;
                  view->animateWith (std::move (owned));
                  endpoints[0]->condensed = true;
                  clock.gotoTime (1000);
                  clock.gotoTime (1050);
                  addEndpoint ();
                  expect (!clock.isRunning ());
                  const auto all = rows ();
                  expectStacked (all);
                  expectGreaterThan (all.back ()->getHeight (), all.front ()->getHeight () * 2);
              });

        test ("an endpoint that arrives while the others are condensed is full size", [&] ()
              {
                  for (auto& endpoint : endpoints)
                      endpoint->condensed = true;
                  addEndpoint ();
                  const auto all = rows ();
                  expectGreaterThan (all.back ()->getHeight (), all.front ()->getHeight () * 2);
                  expectStacked (all);
              });

        test ("a new text size measures the rows again, and the selected row stays in view", [&] ()
              {
                  select (6);
                  const int before = rows ()[6]->getHeight ();
                  PersistentContext { *context }.eventViewContext.textHeight = 24.f;
                  // as MainComponent tells the window when the text size changes
                  view->sendLookAndFeelChange ();
                  const auto all = rows ();
                  expectGreaterThan (all[6]->getHeight (), before);
                  expectStacked (all);
                  expect (fullyShows (all[6]));
              });

        test ("a new size, as the zoom or window changes, keeps the selected row in view", [&] ()
              {
                  select (6);
                  view->setSize (listW, listH / 2);
                  expect (fullyShows (rows ()[6]));
              });

        test ("a selected row out of view stays out of view when the list is measured again", [&] ()
              {
                  select (9);
                  viewport ().setViewPosition (0, 0);
                  PersistentContext { *context }.eventViewContext.textHeight = 18.f;
                  view->sendLookAndFeelChange ();
                  expectEquals (viewport ().getViewPositionY (), 0);
              });

        test ("the live selection is not carried into a saved capture, whose endpoints have the same indexes, or back",
              [&] ()
              {
                  // each endpoint with an id of its own, as real ones have; the second was selected last time
                  AppContext app { juce::File () };
                  RuntimeContext runtime { app };
                  PersistentContext persistent { app };
                  runtime.clearEvents.onPropertyChange ([&app] (const juce::Identifier&)
                                                        { app.capture->ingest.clear (); });
                  std::vector<std::unique_ptr<MidiEndpointProperties>> listed;
                  const auto add = [&] (const juce::String& id)
                  {
                      auto& endpoint = *listed.emplace_back (
                          std::make_unique<MidiEndpointProperties> (juce::ump::EndpointId::makeSrcDst (id, "")));
                      endpoint.endpointIndex = app.capture->addEndpoint (id.toStdString ());
                      runtime.midiProperties.endpoints.append (&endpoint);
                  };
                  add ("A");
                  add ("B");
                  add ("C");
                  // in the file, B has the index that C has now
                  scope::SavedCapture saved;
                  saved.endpoints = juce::ValueTree { "Endpoints" };
                  for (const auto* id : { "X", "Y", "B" })
                  {
                      MidiEndpointProperties endpoint { juce::ump::EndpointId::makeSrcDst (id, "") };
                      endpoint.endpointIndex = saved.endpoints.getNumChildren ();
                      saved.endpoints.appendChild (juce::ValueTree { endpoint }.createCopy (), nullptr);
                  }
                  persistent.selectedEndpointId = juce::String ("B-");
                  DeviceView sidebar { app };
                  expectEquals (runtime.selectedEndpoint.get (), 1);

                  CaptureViewer viewer { app };
                  viewer.open (saved, "A.10-pin");
                  expectEquals (runtime.selectedEndpoint.get (), -1);
                  runtime.selectedEndpoint = 0;
                  viewer.close ();
                  expectEquals (runtime.selectedEndpoint.get (), 1);

                  // nothing selected before is nothing selected after, though the file has the remembered endpoint
                  persistent.selectedEndpointId = juce::String ("");
                  runtime.selectedEndpoint      = -1;
                  viewer.open (saved, "A.10-pin");
                  persistent.selectedEndpointId = juce::String ("Y-");
                  viewer.close ();
                  expectEquals (runtime.selectedEndpoint.get (), -1);
              });
    }

private:
    std::unique_ptr<AppContext> context;
    std::unique_ptr<_10PinLookAndFeel> lookAndFeel;
    std::vector<std::unique_ptr<MidiEndpointProperties>> endpoints;
    std::unique_ptr<DeviceView> view;
};

static Test_DeviceView test_DeviceView;
