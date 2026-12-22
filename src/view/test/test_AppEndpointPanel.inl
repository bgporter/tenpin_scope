// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_AppEndpointPanel : public TestSuite
{
public:
    Test_AppEndpointPanel ()
    : TestSuite ("AppEndpointPanel", "view")
    {
    }

    /// The child of this type whose title a screen reader reads starts with \c title.
    template <typename T> static T* find (juce::Component& parent, const juce::String& title)
    {
        for (auto* c : parent.getChildren ())
            if (auto* t = dynamic_cast<T*> (c); t != nullptr && c->getTitle ().startsWith (title))
                return t;
        return nullptr;
    }

    /// True if some label in the panel shows this text.
    static bool shows (juce::Component& parent, const juce::String& text)
    {
        for (auto* c : parent.getChildren ())
            if (auto* l = dynamic_cast<juce::Label*> (c); l != nullptr && l->isVisible () && l->getText ().contains (text))
                return true;
        return false;
    }

    void runTest () override
    {
        test ("where publishing isn't available, the switch is greyed out and the reason shows; once it is, neither",
              [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  runtime.appEndpoint.reason = static_cast<int> (PublishReason::needsNewerMacOs);
                  AppEndpointPanel panel { context };
                  auto* toggle = find<juce::ToggleButton> (panel, "Publish");
                  expect (toggle != nullptr);
                  if (toggle == nullptr)
                      return;
                  expect (!toggle->isEnabled ());
                  expect (shows (panel, "Needs macOS 15 or later"));

                  runtime.appEndpoint.reason = static_cast<int> (PublishReason::available);
                  expect (toggle->isEnabled ());
                  expect (!shows (panel, "Needs macOS 15 or later"));
              });

        test ("the switch turns the saved setting on and off", [&] ()
              {
                  AppContext context { juce::File () };
                  PersistentContext saved { context };
                  AppEndpointPanel panel { context };
                  auto* toggle = find<juce::ToggleButton> (panel, "Publish");
                  expect (toggle != nullptr && !toggle->getToggleState ());
                  if (toggle == nullptr)
                      return;
                  toggle->setToggleState (true, juce::sendNotificationSync);
                  expect (saved.appEndpoint.publish.get ());
              });

        test ("the name can be edited only while publishing is off", [&] ()
              {
                  AppContext context { juce::File () };
                  PersistentContext saved { context };
                  AppEndpointPanel panel { context };
                  auto* name = find<juce::TextEditor> (panel, "Endpoint name");
                  expect (name != nullptr);
                  if (name == nullptr)
                      return;
                  expectEquals (name->getText (), juce::String ("10-Pin Scope"));
                  expect (name->isEnabled ());
                  name->setText ("Bench Scope", juce::dontSendNotification);
                  name->onReturnKey ();
                  expectEquals (saved.appEndpoint.name.get (), juce::String ("Bench Scope"));

                  saved.appEndpoint.publish = true;
                  expect (!name->isEnabled ());
              });

        test ("it shows the identity it publishes: manufacturer, family, model, revision, Product Instance ID, MUID, block",
              [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  auto& state             = runtime.appEndpoint;
                  state.manufacturerId    = 0x000306;
                  state.deviceFamily      = 1;
                  state.modelNumber       = 1;
                  state.softwareRevision  = 0x00090100;
                  state.productInstanceId = "0123456789ABCDEF";
                  state.muid              = 0x0ABCDEF;
                  AppEndpointPanel panel { context };
                  expect (shows (panel, "00 03 06"));
                  expect (shows (panel, "0.9.1.0"));
                  expect (shows (panel, "0123456789ABCDEF"));
                  expect (shows (panel, "0x0ABCDEF"));
                  expect (shows (panel, "groups 1-16"));
              });

        test ("in the app's look and feel, the switch and the name field are readable on what they sit on", [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  _10PinLookAndFeel laf { context, juce::File {} };
                  AppEndpointPanel panel { context };
                  panel.setLookAndFeel (&laf);
                  auto* toggle = find<juce::ToggleButton> (panel, "Publish");
                  auto* name   = find<juce::TextEditor> (panel, "Endpoint name");
                  expect (toggle != nullptr && name != nullptr);
                  if (toggle == nullptr || name == nullptr)
                      return;
                  for (const auto appearance : { Appearance::light, Appearance::dark })
                  {
                      laf.chooseAppearance (appearance);
                      // the app tells every window; this panel isn't in one
                      panel.sendLookAndFeelChange ();
                      const auto& palette = laf.getPalette ();
                      const auto readable = [&] (juce::Colour text, juce::Colour background, const juce::String& what)
                      {
                          const auto r = paletteContrast::ratio (text, background);
                          expect (r >= paletteContrast::minimumRatio, getAppearanceName (appearance) + ", " + what
                                                                          + ": " + juce::String (r, 2) + ":1");
                      };
                      // the switch is drawn straight onto the panel
                      readable (toggle->findColour (juce::ToggleButton::textColourId), palette.surfaceMid.get (),
                                "the switch's label");
                      readable (toggle->findColour (juce::ToggleButton::tickColourId), palette.surfaceMid.get (),
                                "the switch's tick");
                      readable (name->findColour (juce::TextEditor::textColourId),
                                name->findColour (juce::TextEditor::backgroundColourId), "the name");
                  }
                  panel.setLookAndFeel (nullptr);
              });
    }
};

static Test_AppEndpointPanel test_AppEndpointPanel;
