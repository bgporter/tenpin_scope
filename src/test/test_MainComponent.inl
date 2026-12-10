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

class Test_MainComponent : public TestSuite
{
public:
    Test_MainComponent ()
    : TestSuite ("MainComponent", "app")
    {
    }

    /// Which part of the window a component is in.
    static juce::String areaOf (juce::Component* c)
    {
        for (; c != nullptr; c = c->getParentComponent ())
        {
            if (dynamic_cast<HeaderView*> (c) != nullptr)
                return "header";
            if (dynamic_cast<EventListSettingsView*> (c) != nullptr)
                return "settings";
            if (dynamic_cast<EndpointView*> (c) != nullptr)
                return "endpoint";
            if (dynamic_cast<DataView*> (c) != nullptr)
                return "list";
            if (dynamic_cast<DetailPanel*> (c) != nullptr)
                return "detail";
        }
        return "elsewhere";
    }

    /// The Tab order from the window's start, as the areas it passes through (each once, in order), and every stop.
    static std::pair<juce::StringArray, std::vector<juce::Component*>> tabOrder (MainComponent& main)
    {
        const auto stops = juce::KeyboardFocusTraverser ().getAllComponents (&main);
        juce::StringArray areas;
        for (auto* stop : stops)
            if (areas.isEmpty () || areas[areas.size () - 1] != areaOf (stop))
                areas.add (areaOf (stop));
        return { areas, stops };
    }

    void runTest () override
    {
        setup (
            [this] ()
            {
                context     = std::make_unique<AppContext> (juce::File ());
                lookAndFeel = std::make_unique<_10PinLookAndFeel> (*context, juce::File {});
                juce::LookAndFeel::setDefaultLookAndFeel (lookAndFeel.get ());
                endpoint = std::make_unique<MidiEndpointProperties> (juce::ump::EndpointId {});
                endpoint->name = "Synth";
                RuntimeContext runtime { *context };
                MidiProperties { runtime }.endpoints.append (endpoint.get ());
                PersistentContext { *context }.detailPanelVisible = false;
                main = std::make_unique<MainComponent> (*context);
                main->setSize (1200, 800);
            });

        tearDown (
            [this] ()
            {
                main     = nullptr;
                endpoint = nullptr;
                juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
                lookAndFeel = nullptr;
                context     = nullptr;
            });

        test ("Tab goes through the toolbar, the endpoints, then the event list as one stop",
              [this] ()
              {
                  const auto [areas, stops] = tabOrder (*main);
                  expectEquals (areas.joinIntoString (", "), juce::String ("header, endpoint, list"));
                  int listStops = 0;
                  for (auto* stop : stops)
                      listStops += areaOf (stop) == "list" ? 1 : 0;
                  expectEquals (listStops, 1);
                  expectEquals (stops.front ()->getTitle (), juce::String ("Clear the capture"));
              });

        test ("an endpoint takes the focus itself, before its buttons",
              [this] ()
              {
                  const auto [areas, stops] = tabOrder (*main);
                  for (auto* stop : stops)
                      if (areaOf (stop) == "endpoint")
                      {
                          expect (dynamic_cast<EndpointView*> (stop) != nullptr);
                          return;
                      }
                  expect (false, "no endpoint stop");
              });

        test ("the open settings panel comes right after the toolbar; a closed one isn't a stop",
              [this] ()
              {
                  RuntimeContext { *context }.settingsPos = 1.f;
                  expectEquals (tabOrder (*main).first.joinIntoString (", "),
                                juce::String ("header, settings, endpoint, list"));
                  RuntimeContext { *context }.settingsPos = 0.f;
                  expectEquals (tabOrder (*main).first.joinIntoString (", "), juce::String ("header, endpoint, list"));
              });

        test ("the detail panel comes last, and only while it shows",
              [this] ()
              {
                  PersistentContext { *context }.detailPanelVisible = true;
                  expectEquals (tabOrder (*main).first.joinIntoString (", "),
                                juce::String ("header, endpoint, list, detail"));
              });

        test ("Space or Return on an endpoint selects it, as a click does",
              [this] ()
              {
                  endpoint->endpointIndex = 3;
                  for (auto* stop : tabOrder (*main).second)
                      if (auto* view = dynamic_cast<EndpointView*> (stop))
                      {
                          expect (view->keyPressed (juce::KeyPress (juce::KeyPress::spaceKey)));
                          expectEquals (RuntimeContext { *context }.selectedEndpoint.get (), 3);
                          RuntimeContext { *context }.selectedEndpoint = -1;
                          expect (view->keyPressed (juce::KeyPress (juce::KeyPress::returnKey)));
                          expectEquals (RuntimeContext { *context }.selectedEndpoint.get (), 3);
                          expect (!view->keyPressed (juce::KeyPress ('a')));
                      }
              });

        test ("Escape closes the settings panel, and does nothing while it is closed",
              [this] ()
              {
                  const juce::KeyPress escape { juce::KeyPress::escapeKey };
                  expect (!main->keyPressed (escape));
                  juce::Button* settingsButton = nullptr;
                  for (auto* stop : tabOrder (*main).second)
                      if (stop->getTitle () == "Display and filter settings")
                          settingsButton = dynamic_cast<juce::Button*> (stop);
                  expect (settingsButton != nullptr);
                  if (settingsButton == nullptr)
                      return;
                  settingsButton->setToggleState (true, juce::sendNotification);
                  expect (main->keyPressed (escape));
                  expect (!settingsButton->getToggleState ());
              });

        test ("the area shortcuts' targets: the first endpoint, the event list, the detail panel's first control",
              [this] ()
              {
                  using Area = MainComponent::Area;
                  expect (dynamic_cast<EndpointView*> (main->focusTarget (Area::sidebar)) != nullptr);
                  expectEquals (areaOf (main->focusTarget (Area::eventList)), juce::String ("list"));
                  expect (main->focusTarget (Area::eventList)->getWantsKeyboardFocus ());
                  expect (main->focusTarget (Area::detailPanel) == nullptr, "a hidden panel has none");
                  PersistentContext { *context }.detailPanelVisible = true;
                  expectEquals (areaOf (main->focusTarget (Area::detailPanel)), juce::String ("detail"));
              });

        test ("with no endpoints, the sidebar shortcut goes to the toolbar's first control",
              [this] ()
              {
                  RuntimeContext runtime { *context };
                  MidiProperties { runtime }.endpoints.remove (endpoint.get ());
                  auto* target = main->focusTarget (MainComponent::Area::sidebar);
                  expect (target != nullptr && target->getTitle () == "Clear the capture");
              });
    }

private:
    std::unique_ptr<AppContext> context;
    std::unique_ptr<_10PinLookAndFeel> lookAndFeel;
    std::unique_ptr<MidiEndpointProperties> endpoint;
    std::unique_ptr<MainComponent> main;
};

static Test_MainComponent testMainComponent;
