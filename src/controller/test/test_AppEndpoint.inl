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

/// Publishing the app's own endpoint, with the system played by a fake.
class Test_AppEndpoint : public TestSuite
{
public:
    Test_AppEndpoint ()
    : TestSuite ("AppEndpoint", "controller")
    {
    }

    /// The system: publishes unless told not to, and lists the endpoints the test says it does.
    struct FakeSystem : public AppEndpoint::Publisher
    {
        PublishReason reason { PublishReason::available };
        bool refuse { false };
        std::optional<StreamDescription> live;
        int publishes { 0 };
        /// Product Instance IDs other endpoints with the app's identity have.
        juce::StringArray othersWithOurIdentity;
        /// Another running instance of the app holds the saved Product Instance ID.
        bool anotherInstanceHoldsIt { false };
        /// How often the saved Product Instance ID was claimed.
        int claims { 0 };

        PublishReason availability () const override { return reason; }
        bool publish (const StreamDescription& d) override
        {
            ++publishes;
            if (refuse || reason != PublishReason::available)
                return false;
            live = d;
            return true;
        }
        void unpublish () override { live.reset (); }
        bool claimSavedProductInstanceId () override
        {
            ++claims;
            return !anotherInstanceHoldsIt;
        }
        bool isTaken (const scope::CiDeviceIdentity& id, const juce::String& productId) const override
        {
            return id.manufacturer == ourIdentity ().manufacturer && othersWithOurIdentity.contains (productId);
        }
    };

    static scope::CiDeviceIdentity ourIdentity ()
    {
        scope::CiDeviceIdentity id;
        id.manufacturer = { 0x00, 0x03, 0x06 };
        id.family       = 1;
        id.model        = 1;
        id.revision     = { 0, 9, 1, 0 };
        return id;
    }

    /// The saved settings and the runtime state live in these, as the app's contexts do.
    struct Rig
    {
        cello::Object saved { "Saved", nullptr };
        cello::Object runtime { "Runtime", nullptr };
        AppEndpointSettings settings { saved };
        AppEndpointState state { runtime };
        FakeSystem system;
        juce::StringArray said;
        int publishedCalls { 0 };
        int unpublishedCalls { 0 };
        /// For each time the endpoint was said to be withdrawn, whether the system still had one then.
        std::vector<bool> liveWhenWithdrawn;
        std::unique_ptr<AppEndpoint> endpoint;

        /// The app starting: a new AppEndpoint over the same saved settings.
        void launch ()
        {
            endpoint.reset ();
            endpoint = std::make_unique<AppEndpoint> (settings, state, system, ourIdentity (),
                                                      AppEndpoint::Hooks { [this] (const juce::String& t) { said.add (t); },
                                                                           [this] (const StreamDescription&) { ++publishedCalls; },
                                                                           [this] { ++unpublishedCalls; },
                                                                           [this] { liveWhenWithdrawn.push_back (system.live.has_value ()); } });
            endpoint->start ();
        }
        bool published () const { return system.live.has_value () && state.published.get (); }
    };

    static bool isHexId (const juce::String& id)
    {
        return id.length () == 16 && id.containsOnly ("0123456789ABCDEF");
    }

    void runTest () override
    {
        test ("publishing is off by default: launching publishes nothing and says nothing", [&] ()
              {
                  Rig rig;
                  rig.launch ();
                  expect (!rig.settings.publish.get ());
                  expect (!rig.published ());
                  expectEquals (rig.system.publishes, 0);
                  expect (rig.said.isEmpty ());
              });

        test ("with the setting on, launching publishes the endpoint with its name, identity and Product Instance ID",
              [&] ()
              {
                  Rig rig;
                  rig.settings.publish = true;
                  rig.settings.name    = "Studio Scope";
                  rig.launch ();
                  expect (rig.published ());
                  expectEquals (rig.publishedCalls, 1);
                  const auto& live = *rig.system.live;
                  expectEquals (live.name, juce::String ("Studio Scope"));
                  expect (live.identity.manufacturer == ourIdentity ().manufacturer);
                  expect (live.identity.revision == ourIdentity ().revision);
                  expect (isHexId (live.productInstanceId), live.productInstanceId);
                  expectEquals (rig.state.productInstanceId.get (), live.productInstanceId);
                  expect (rig.said.isEmpty (), "publishing as asked is not news");
              });

        test ("the first run saves a Product Instance ID of 16 hex digits, and a later run reuses it", [&] ()
              {
                  Rig rig;
                  rig.settings.publish = true;
                  rig.launch ();
                  const auto first = rig.settings.productInstanceId.get ();
                  expect (isHexId (first), first);
                  expectEquals (rig.system.live->productInstanceId, first);
                  rig.launch ();
                  expectEquals (rig.system.live->productInstanceId, first, "the same ID next time");
                  expectEquals (rig.settings.productInstanceId.get (), first);
              });

        test ("another running instance with the saved ID: this run uses a fresh ID, and doesn't save it", [&] ()
              {
                  Rig rig;
                  rig.settings.publish           = true;
                  rig.settings.productInstanceId = "00112233445566AA";
                  rig.system.othersWithOurIdentity.add ("00112233445566AA");
                  rig.launch ();
                  const auto used = rig.system.live->productInstanceId;
                  expect (isHexId (used), used);
                  expect (used != "00112233445566AA");
                  expectEquals (rig.state.productInstanceId.get (), used);
                  expectEquals (rig.settings.productInstanceId.get (), juce::String ("00112233445566AA"), "kept for later runs");
              });

        test ("another instance of the app holding the saved ID: this run uses a fresh one, unsaved, though nothing lists it",
              [&] ()
              {
                  Rig rig;
                  rig.settings.publish           = true;
                  rig.settings.productInstanceId = "00112233445566AA";
                  rig.system.anotherInstanceHoldsIt = true;
                  rig.launch ();
                  expect (rig.published ());
                  const auto used = rig.system.live->productInstanceId;
                  expect (isHexId (used) && used != "00112233445566AA", used);
                  expectEquals (rig.state.productInstanceId.get (), used);
                  expectEquals (rig.settings.productInstanceId.get (), juce::String ("00112233445566AA"),
                                "the saved ID is left for the instance that holds it");
              });

        test ("a first run that loses the claim to another instance saves nothing over the ID that instance publishes",
              [&] ()
              {
                  Rig rig;
                  rig.settings.publish              = true;
                  rig.system.anotherInstanceHoldsIt = true;
                  rig.launch ();
                  expect (rig.published ());
                  expect (isHexId (rig.system.live->productInstanceId));
                  expect (rig.settings.productInstanceId.get ().isEmpty (), rig.settings.productInstanceId.get ());
              });

        test ("no other instance holding it: the saved ID, claimed when publishing and not before", [&] ()
              {
                  Rig rig;
                  rig.settings.productInstanceId = "00112233445566AA";
                  rig.launch ();
                  expectEquals (rig.system.claims, 0, "nothing claimed while publishing is off");
                  rig.settings.publish = true;
                  expect (rig.published ());
                  expectEquals (rig.system.live->productInstanceId, juce::String ("00112233445566AA"));
                  expect (rig.system.claims > 0);
              });

        test ("turning the switch on and off publishes and unpublishes, without a word", [&] ()
              {
                  Rig rig;
                  rig.launch ();
                  rig.settings.publish = true;
                  expect (rig.published ());
                  rig.settings.publish = false;
                  expect (!rig.published ());
                  expectEquals (rig.unpublishedCalls, 1);
                  expect (rig.said.isEmpty ());
              });

        test ("where publishing isn't available, the switch can't be turned on and says why", [&] ()
              {
                  Rig rig;
                  rig.system.reason = PublishReason::needsNewerMacOs;
                  rig.launch ();
                  expect (!rig.state.canSwitch (false));
                  expect (rig.state.publishReason () == PublishReason::needsNewerMacOs);
                  expectEquals (publishReasonText (PublishReason::needsNewerMacOs), juce::String ("Needs macOS 15 or later"));
                  expect (rig.said.isEmpty (), "nothing was asked for");
              });

        test ("with the setting on, publishing failing at launch is announced with the reason", [&] ()
              {
                  for (const auto reason : { PublishReason::serviceNotRunning, PublishReason::failed })
                  {
                      Rig rig;
                      rig.settings.publish = true;
                      if (reason == PublishReason::failed)
                          rig.system.refuse = true;
                      else
                          rig.system.reason = reason;
                      rig.launch ();
                      expect (!rig.published ());
                      expect (rig.state.publishReason () == reason);
                      expect (rig.settings.publish.get (), "the setting stays on");
                      expect (rig.state.canSwitch (true), "the switch can still be turned off");
                      expectEquals (rig.said.size (), 1);
                      expect (rig.said[0].contains (publishReasonText (reason)), rig.said[0]);
                      expect (rig.said[0].contains ("10-Pin Scope"), rig.said[0]);
                  }
              });

        test ("losing the service unpublishes, keeps the setting on and says so; its return republishes and says so",
              [&] ()
              {
                  Rig rig;
                  rig.settings.publish = true;
                  rig.launch ();
                  const auto id = rig.system.live->productInstanceId;

                  rig.system.reason = PublishReason::serviceNotRunning;
                  rig.endpoint->serviceChanged ();
                  expect (!rig.published ());
                  expect (rig.settings.publish.get ());
                  expect (rig.state.publishReason () == PublishReason::serviceNotRunning);
                  expectEquals (rig.said.size (), 1);
                  expect (rig.said[0].contains (publishReasonText (PublishReason::serviceNotRunning)), rig.said[0]);

                  rig.system.reason = PublishReason::available;
                  rig.endpoint->serviceChanged ();
                  expect (rig.published ());
                  expect (rig.state.publishReason () == PublishReason::available);
                  expectEquals (rig.system.live->productInstanceId, id);
                  expectEquals (rig.said.size (), 2);
                  expect (rig.said[1].contains ("published again"), rig.said[1]);
              });

        test ("the service coming and going while the setting is off changes only the reason", [&] ()
              {
                  Rig rig;
                  rig.launch ();
                  rig.system.reason = PublishReason::serviceNotRunning;
                  rig.endpoint->serviceChanged ();
                  expect (rig.state.publishReason () == PublishReason::serviceNotRunning);
                  rig.system.reason = PublishReason::available;
                  rig.endpoint->serviceChanged ();
                  expect (rig.state.publishReason () == PublishReason::available);
                  expect (!rig.published ());
                  expect (rig.said.isEmpty ());
              });

        test ("the state shows the identity it is published with, before it is", [&] ()
              {
                  Rig rig;
                  rig.launch ();
                  expectEquals (rig.state.manufacturerId.get (), 0x000306);
                  expectEquals (rig.state.deviceFamily.get (), 1);
                  expectEquals (rig.state.modelNumber.get (), 1);
                  expectEquals (rig.state.softwareRevision.get (), 0x00090100);
              });

        test ("discovery finding an endpoint listed before ours with our identity and ID: a fresh unsaved ID, republished",
              [&] ()
              {
                  Rig rig;
                  rig.settings.publish           = true;
                  rig.settings.productInstanceId = "00112233445566AA";
                  rig.launch ();
                  expectEquals (rig.system.live->productInstanceId, juce::String ("00112233445566AA"));

                  auto other     = ourIdentity ();
                  other.revision = { 0, 8, 0, 0 };
                  rig.endpoint->heardOf (other, "00112233445566AA", true);
                  expect (rig.published ());
                  const auto fresh = rig.system.live->productInstanceId;
                  expect (isHexId (fresh) && fresh != "00112233445566AA", fresh);
                  expectEquals (rig.state.productInstanceId.get (), fresh);
                  expectEquals (rig.settings.productInstanceId.get (), juce::String ("00112233445566AA"), "kept for later runs");
                  expectEquals (rig.publishedCalls, 2, "published again");
                  expect (rig.said.isEmpty ());

                  rig.endpoint->heardOf (other, "00112233445566AA", true);
                  expectEquals (rig.system.live->productInstanceId, fresh, "the clash is over");
              });

        test ("the published endpoint being taken away is told of, before it is published afresh or left away", [&] ()
              {
                  Rig rig;
                  rig.settings.publish           = true;
                  rig.settings.productInstanceId = "00112233445566AA";
                  rig.launch ();
                  expect (rig.liveWhenWithdrawn.empty (), "publishing it takes nothing away");

                  auto other     = ourIdentity ();
                  other.revision = { 0, 8, 0, 0 };
                  rig.endpoint->heardOf (other, "00112233445566AA", true);
                  expect (rig.liveWhenWithdrawn == std::vector<bool> { false });

                  rig.settings.publish = false;
                  expect (rig.liveWhenWithdrawn == std::vector<bool> { false, false });
              });

        test ("an endpoint with our identity and ID that came after ours yields: ours keeps its ID", [&] ()
              {
                  Rig rig;
                  rig.settings.publish           = true;
                  rig.settings.productInstanceId = "00112233445566AA";
                  rig.launch ();
                  rig.endpoint->heardOf (ourIdentity (), "00112233445566AA", false);
                  expectEquals (rig.system.live->productInstanceId, juce::String ("00112233445566AA"));
                  expectEquals (rig.publishedCalls, 1);
              });

        test ("another model, another ID, or not published: no clash", [&] ()
              {
                  Rig rig;
                  rig.settings.productInstanceId = "00112233445566AA";
                  rig.launch ();
                  rig.endpoint->heardOf (ourIdentity (), "00112233445566AA", true);
                  expect (!rig.published ());
                  expect (rig.state.productInstanceId.get ().isEmpty ());

                  rig.settings.publish = true;
                  auto otherModel      = ourIdentity ();
                  otherModel.model     = 2;
                  rig.endpoint->heardOf (otherModel, "00112233445566AA", true);
                  rig.endpoint->heardOf (ourIdentity (), "FFFFFFFFFFFFFFFF", true);
                  expectEquals (rig.system.live->productInstanceId, juce::String ("00112233445566AA"));
                  expectEquals (rig.publishedCalls, 1);
              });

        test ("stopping unpublishes without a word", [&] ()
              {
                  Rig rig;
                  rig.settings.publish = true;
                  rig.launch ();
                  rig.endpoint->stop ();
                  expect (!rig.published ());
                  expect (rig.said.isEmpty ());
              });
    }
};

static Test_AppEndpoint test_AppEndpoint;
