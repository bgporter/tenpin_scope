// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_DetailPanel : public TestSuite
{
public:
    Test_DetailPanel ()
    : TestSuite ("DetailPanel", "view")
    {
    }

    /// The panel's one visible child of this type, if it shows one.
    template <typename T> static bool showing (DetailPanel& panel)
    {
        for (auto* c : panel.getChildren ())
            if (dynamic_cast<T*> (c) != nullptr)
                return c->isVisible ();
        return false;
    }

    /// The button with this screen reader title, anywhere under \c parent and showing.
    static juce::Button* titled (juce::Component& parent, const juce::String& title)
    {
        for (auto* child : parent.getChildren ())
        {
            if (!child->isVisible ())
                continue;
            if (auto* button = dynamic_cast<juce::Button*> (child); button != nullptr && button->getTitle () == title)
                return button;
            if (auto* found = titled (*child, title))
                return found;
        }
        return nullptr;
    }

    void runTest () override
    {
        test ("the device header's tabs join into one control, with refresh and close as icons of one size", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  DetailPanel panel { context };
                  panel.setVisible (true);
                  panel.setSize (800, 300);

                  auto* endpoint   = titled (panel, "Endpoint tab");
                  auto* profiles   = titled (panel, "Profiles tab");
                  auto* properties = titled (panel, "Properties tab");
                  auto* refresh    = dynamic_cast<PanelIconButton*> (titled (panel, "Refresh"));
                  auto* close      = dynamic_cast<PanelIconButton*> (titled (panel, "Hide the detail panel"));
                  if (endpoint == nullptr || profiles == nullptr || properties == nullptr || refresh == nullptr
                      || close == nullptr)
                  {
                      expect (false, "a control is missing");
                      return;
                  }
                  expectEquals (endpoint->getRight (), profiles->getX ());
                  expectEquals (profiles->getRight (), properties->getX ());
                  expect (refresh->getX () > properties->getRight (), "refresh stands apart from the tabs");
                  expect (refresh->getWidth () == close->getWidth () && refresh->getHeight () == close->getHeight ());
                  expectEquals (refresh->getTooltip (), juce::String ("Ask the device about itself again"));
              });

        test ("a saved capture's device is shown with nothing that sends enabled, and the app's own row is not the live one",
              [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  runtime.appEndpoint.endpointIndex   = 0;
                  runtime.midiProperties.savedCapture = juce::String ("A.10-pin");
                  MidiEndpointProperties app { juce::ump::EndpointId {} };
                  app.name          = "Old name (this app)";
                  app.endpointIndex = 0;
                  app.isAppEndpoint = true;
                  runtime.midiProperties.endpoints.append (&app);
                  MidiEndpointProperties synth { juce::ump::EndpointId {} };
                  synth.name          = "Synth";
                  synth.endpointIndex = 1;
                  synth.isOutputAlive = true;
                  runtime.midiProperties.endpoints.append (&synth);
                  DetailPanel panel { context };
                  panel.setVisible (true);
                  panel.setSize (800, 300);

                  const auto says = [&panel] (const juce::String& text)
                  {
                      const std::function<bool (juce::Component&)> find = [&] (juce::Component& c)
                      {
                          if (auto* label = dynamic_cast<juce::Label*> (&c); label != nullptr && label->isVisible ()
                                                                             && label->getText ().contains (text))
                              return true;
                          for (auto* child : c.getChildren ())
                              if (child->isVisible () && find (*child))
                                  return true;
                          return false;
                      };
                      return find (panel);
                  };

                  runtime.selectedEndpoint = 1;
                  expect (says ("Synth"));
                  expect (says ("This is a saved capture"));
                  auto* refresh = titled (panel, "Refresh");
                  expect (refresh != nullptr && !refresh->isEnabled ());
                  expect (!synth.deviceInfo.wanted.get (), "nothing is asked");

                  runtime.selectedEndpoint = 0;
                  expect (!showing<AppEndpointPanel> (panel));
                  expect (says ("Old name (this app)"));
                  expect (says ("the app's own endpoint"));

                  runtime.midiProperties.savedCapture = juce::String ();
                  expect (showing<AppEndpointPanel> (panel));
              });

        test ("the app's own row selected, the panel shows the app's endpoint; another endpoint, its device", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  runtime.appEndpoint.endpointIndex = 0;
                  DetailPanel panel { context };
                  panel.setVisible (true);

                  runtime.selectedEndpoint = 0;
                  expect (showing<AppEndpointPanel> (panel));
                  expect (!showing<DevicePanel> (panel));

                  runtime.selectedEndpoint = 2;
                  expect (!showing<AppEndpointPanel> (panel));
                  expect (showing<DevicePanel> (panel));

                  runtime.selectedEndpoint  = 0;
                  runtime.detailShowsRecord = true;
                  expect (!showing<AppEndpointPanel> (panel), "a record shows in place of either");
                  expect (showing<RecordPanel> (panel));
              });

        test ("the app's own row selected as the app starts: the device panel, built either way, has no device to show",
              [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  MidiEndpointProperties own { juce::ump::EndpointId {} };
                  own.endpointIndex = 0;
                  own.isAppEndpoint = true;
                  runtime.midiProperties.endpoints.append (&own);
                  runtime.appEndpoint.endpointIndex = 0;
                  runtime.selectedEndpoint          = 0;
                  DetailPanel panel { context };
                  panel.setVisible (true);
                  expect (showing<AppEndpointPanel> (panel));
              });
    }
};

static Test_DetailPanel test_DetailPanel;
