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

class Test_ProfilesView : public TestSuite
{
public:
    Test_ProfilesView ()
    : TestSuite ("ProfilesView", "view")
    {
    }

    /// The view's descendants of type T that are in the order a screen reader reads them (top to bottom, then left to
    /// right); the labels that only draw text, which a screen reader passes over, are left out.
    template <typename T> static std::vector<T*> childrenOf (ProfilesView& view)
    {
        std::vector<juce::Component*> all;
        const auto collect = [&] (auto&& self, juce::Component& parent) -> void
        {
            for (auto* c : parent.getChildren ())
            {
                // the containers a screen reader passes over are left out too
                if (c->isAccessible () && c->createAccessibilityHandler ()->getRole () != juce::AccessibilityRole::ignored)
                    all.push_back (c);
                self (self, *c);
            }
        };
        collect (collect, view);
        const auto position = [&view] (juce::Component* c) { return view.getLocalPoint (c->getParentComponent (), c->getPosition ()); };
        std::stable_sort (all.begin (), all.end (),
                          [&] (auto* a, auto* b)
                          {
                              const auto pa = position (a);
                              const auto pb = position (b);
                              return std::make_tuple (pa.y, pa.x) < std::make_tuple (pb.y, pb.x);
                          });
        std::vector<T*> found;
        for (auto* c : all)
            if (auto* t = dynamic_cast<T*> (c))
                found.push_back (t);
        return found;
    }

    void runTest () override
    {
        setup (
            [this] ()
            {
                props = std::make_unique<MidiEndpointProperties> (juce::ump::EndpointId {});
                auto block      = props->deviceInfo.functionBlock (0);
                block.hasInfo   = true;
                block.numGroups = 1;
                auto on         = block.profile ({ 0x7E, 0, 1, 2, 3 }, 0);
                on.enabled      = true;
                block.profile ({ 0x7E, 0, 1, 2, 4 }, 1);
                view = std::make_unique<ProfilesView> ();
            });

        tearDown (
            [this] ()
            {
                view  = nullptr;
                props = nullptr;
            });

        test ("each profile's switch is a button with its label, enabled when it can be used",
              [&] ()
              {
                  view->update (props->deviceInfo, SendReason::canSend);
                  view->layoutForWidth (800);
                  const auto buttons = childrenOf<juce::TextButton> (*view);
                  expectEquals ((int) buttons.size (), 2);
                  if (buttons.size () != 2)
                      return;
                  expectEquals (buttons[0]->getButtonText (), juce::String ("Turn off"));
                  expectEquals (buttons[1]->getButtonText (), juce::String ("Turn on"));
                  for (auto* b : buttons)
                  {
                      expect (b->isEnabled ());
                      expect (b->isVisible ());
                      expect (!b->getBounds ().isEmpty ());
                  }

                  view->update (props->deviceInfo, SendReason::paused);
                  for (auto* b : childrenOf<juce::TextButton> (*view))
                      expect (!b->isEnabled ());
              });

        test ("a switch disabled because nothing can be sent says why to a screen reader and in its tooltip",
              [&] ()
              {
                  view->update (props->deviceInfo, SendReason::offline);
                  view->layoutForWidth (800);
                  for (auto* b : childrenOf<juce::TextButton> (*view))
                  {
                      expect (!b->isEnabled ());
                      expectEquals (b->getDescription (),
                                    juce::String ("The device is offline, so nothing can be sent to it."));
                      expectEquals (b->getTooltip (), b->getDescription ());
                  }
                  view->update (props->deviceInfo, SendReason::canSend);
                  for (auto* b : childrenOf<juce::TextButton> (*view))
                      expect (b->getDescription ().isEmpty ());
              });

        test ("a rejected switch tells a screen reader why, after its label",
              [&] ()
              {
                  auto profile = props->deviceInfo.functionBlock (0).profile ({ 0x7E, 0, 1, 2, 3 }, 0);
                  profile.requestSwitch (false, DeviceInfo::now ());
                  profile.switchRequest ().sent (DeviceInfo::now ());
                  profile.switchRequest ().failed ("Busy");
                  view->update (props->deviceInfo, SendReason::canSend);
                  view->layoutForWidth (800);
                  const auto buttons = childrenOf<juce::TextButton> (*view);
                  if (buttons.empty ())
                      return;
                  expectEquals (buttons[0]->getButtonText (), juce::String ("Retry"));
                  expectEquals (buttons[0]->getDescription (), juce::String ("Rejected: Busy"));
              });

        test ("a screen reader finds one button per profile, each just after its row",
              [&] ()
              {
                  view->update (props->deviceInfo, SendReason::canSend);
                  view->layoutForWidth (800);
                  int buttons = 0;
                  bool lastWasRow = false;
                  for (auto* c : childrenOf<juce::Component> (*view))
                  {
                      if (dynamic_cast<juce::TextButton*> (c) != nullptr)
                      {
                          ++buttons;
                          expect (lastWasRow, "a switch follows its profile's row");
                          lastWasRow = false;
                          continue;
                      }
                      auto handler = c->createAccessibilityHandler ();
                      expect (handler->getRole () == juce::AccessibilityRole::staticText);
                      expect (!handler->getActions ().contains (juce::AccessibilityActionType::press));
                      lastWasRow = c->getTitle ().startsWith ("Profile ID");
                      expect (!c->getTitle ().contains ("Turn "), "the row doesn't say the switch's label");
                  }
                  expectEquals (buttons, 2);
              });

        test ("clicking a switch only asks for the change",
              [&] ()
              {
                  view->update (props->deviceInfo, SendReason::canSend);
                  view->layoutForWidth (800);
                  auto before = childrenOf<juce::TextButton> (*view);
                  expectEquals ((int) before.size (), 2);
                  if (before.size () != 2)
                      return;
                  before[0]->onClick ();
                  auto profile = props->deviceInfo.functionBlock (0).profile ({ 0x7E, 0, 1, 2, 3 }, 0);
                  expect (profile.switchStatus (DeviceInfo::now ()) == SwitchStatus::pending && !profile.switchRequest ().on ());
                  expect (profile.enabled.get (), "still shown on until the device reports it");
                  const auto buttons = childrenOf<juce::TextButton> (*view);
                  if (buttons.size () != 2)
                      return;
                  expectEquals (buttons[0]->getButtonText (), juce::String ("Sending..."));
                  expect (!buttons[0]->isEnabled ());
                  expect (buttons[1]->isEnabled ());
              });
    }

private:
    std::unique_ptr<MidiEndpointProperties> props;
    std::unique_ptr<ProfilesView> view;
};

static Test_ProfilesView testProfilesView;
