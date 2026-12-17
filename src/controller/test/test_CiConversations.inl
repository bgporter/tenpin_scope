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

#include <map>
#include <set>

#include "midi/ci/ciMessage.h"
#include "model/midiEndpointProperties.h"

class Test_CiConversations : public TestSuite
{
public:
    Test_CiConversations ()
    : TestSuite ("CiConversations", "controller")
    {
    }

    /// One message a conversation sent: through which endpoint, as the path closed or not, and its CI type (-1 for
    /// Stream packets).
    struct Sent
    {
        int endpoint;
        bool closing;
        int ciType;
    };

    /// Conversations whose messages are noted, over endpoints with these indices: 1 a UMP device, 2 and 3 the input
    /// and output of a MIDI 1.0 pair.
    struct Rig
    {
        std::map<int, std::unique_ptr<MidiEndpointProperties>> endpoints;
        std::set<int> paused;
        std::vector<Sent> sent;
        int started { 0 };
        /// What the conversations said to forget: endpoint index, first group, number of groups.
        std::vector<std::array<int, 3>> forgotten;
        CiConversations conversations { [this] (const Device& device) { return start (device); },
                                        [this] (int endpointIndex) { return paused.count (endpointIndex) > 0; },
                                        [this] (int endpointIndex, int firstGroup, int numGroups)
                                        { forgotten.push_back ({ endpointIndex, firstGroup, numGroups }); } };

        Rig ()
        {
            for (int i : { 1, 2, 3 })
                endpoints[i] = std::make_unique<MidiEndpointProperties> (juce::ump::EndpointId {});
        }

        DeviceInfo& info (int endpoint) { return endpoints[endpoint]->deviceInfo; }

        Device device (int holder, int asker, DeviceKind kind = DeviceKind::ump)
        {
            Device d;
            d.kind           = kind;
            d.infoEndpoint   = holder;
            d.askingEndpoint = asker;
            d.info.emplace (info (holder));
            d.sendReason = SendReason::canSend;
            return d;
        }
        Device ump () { return device (1, 1); }
        Device pairIn () { return device (2, 3, DeviceKind::midi1Paired); }
        Device pairOut () { return device (2, 3, DeviceKind::midi1Paired); }

        std::unique_ptr<CiConversation> start (const Device& device)
        {
            ++started;
            const int asker = device.askingEndpoint;
            const auto note = [this, asker] (bool closing, int ciType)
            {
                sent.push_back ({ asker, closing, ciType });
                return true;
            };
            return std::make_unique<CiConversation> (
                *device.info, device.infoEndpoint, device.kind != DeviceKind::midi1Paired,
                CiConversation::Outbound { [note] (std::span<const scope::Packet>) { return note (false, -1); },
                                           [note] (const scope::Message& m)
                                           { return note (false, scope::CiMessage { m }.ciType ()); },
                                           [note] (const scope::PeMessage& m, int) { return note (false, m.ciType ()); },
                                           [note] (const scope::Message& m)
                                           { return note (true, scope::CiMessage { m }.ciType ()); },
                                           [this, asker] { return asker >= 0 && paused.count (asker) == 0; } });
        }

        void tick () { conversations.tick (log, DeviceInfo::now ()); }
        scope::CaptureLog log;

        /// A followed, active function block of the device holding this info, which answered with this MUID (0: not
        /// yet).
        FunctionBlockInfo block (int holder, int number, int firstGroup, int numGroups, int muid)
        {
            auto& i = info (holder);
            i.markQueried ();
            auto b       = i.functionBlock (number);
            b.hasInfo    = true;
            b.active     = true;
            b.firstGroup = firstGroup;
            b.numGroups  = numGroups;
            b.ciAssumed  = true;
            if (muid != 0)
                b.recordDiscovery (muid, 2, scope::CiCategory::profileConfiguration, 512);
            return b;
        }

        /// The device's own Discovery, arriving at this endpoint.
        void discover (int endpoint, int group, int muid)
        {
            const auto bytes = scope::CiDiscoveryInquiry::make (2, muid, {}, scope::CiCategory::profileConfiguration, 512);
            conversations.deviceDiscovered (
                endpoint,
                scope::CiDiscoveryInquiry { scope::Message { scope::MessageType::ci, group, bytes } });
        }

        /// A subscription the device holding this info has accepted.
        SubscriptionInfo subscribe (int holder)
        {
            auto& i = info (holder);
            i.markQueried ();
            auto block = i.functionBlock (0);
            block.hasInfo         = true;
            block.active          = true;
            block.hasCiReply      = true;
            block.ciMuid          = 0x42;
            block.hasPeReply      = true;
            block.hasResourceList = true;
            auto r         = block.resource ("CurrentMode");
            r.canGet       = false;
            r.canSubscribe = true;
            r.requestSubscribe (true, DeviceInfo::now ());
            r.subscription ()->sent (DeviceInfo::now (), 1);
            r.subscription ()->answered (200, {}, "s1");
            return *r.subscription ();
        }

        /// How many messages of this CI type went out through this endpoint as the path closed.
        int closingOfType (int endpoint, int ciType) const
        {
            return (int) std::count_if (sent.begin (), sent.end (), [&] (const Sent& s)
                                        { return s.endpoint == endpoint && s.closing && s.ciType == ciType; });
        }

        /// How many Discovery Inquiries went out through this endpoint.
        int discoveries (int endpoint) const
        {
            return (int) std::count_if (sent.begin (), sent.end (), [&] (const Sent& s)
                                        { return s.endpoint == endpoint && s.ciType == scope::CiType::discoveryInquiry; });
        }

        int closingEnds (int endpoint) const
        {
            return (int) std::count_if (sent.begin (), sent.end (), [&] (const Sent& s)
                                        { return s.endpoint == endpoint && s.closing
                                                 && s.ciType == scope::CiType::peSubscriptionInquiry; });
        }
    };

    void runTest () override
    {
        test ("one conversation per device, however many of its endpoints are listed; none for a device with no info",
              [&] ()
              {
                  Rig rig;
                  Device unpaired;
                  unpaired.kind = DeviceKind::midi1Unpaired;
                  rig.conversations.update ({ rig.ump (), rig.pairIn (), rig.pairOut (), unpaired });
                  expectEquals ((int) rig.conversations.size (), 2);
                  expect (rig.conversations.find (2) != nullptr && rig.conversations.find (2) == rig.conversations.find (3),
                          "the pair's two ports reach the one conversation");
                  rig.conversations.update ({ rig.ump (), rig.pairIn (), rig.pairOut () });
                  expectEquals (rig.started, 2, "a device still there keeps its conversation");
              });

        test ("a device that has gone has its conversation closed, its subscriptions ended, before it is dropped",
              [&] ()
              {
                  Rig rig;
                  rig.conversations.update ({ rig.ump (), rig.pairIn () });
                  rig.subscribe (1);
                  rig.conversations.update ({ rig.pairIn () });
                  expectEquals (rig.closingEnds (1), 1);
                  expect (rig.info (1).subscriptions ().empty ());
                  expect (rig.conversations.find (1) == nullptr);
              });

        test ("a device asked through another endpoint now has a new conversation",
              [&] ()
              {
                  Rig rig;
                  rig.conversations.update ({ rig.ump () });
                  rig.conversations.update ({ rig.device (1, -1) });
                  expectEquals (rig.started, 2);
                  expectEquals ((int) rig.conversations.size (), 1);
              });

        test ("reconnecting a MIDI 1.0 device starts it over once and asks it again through the output",
              [&] ()
              {
                  Rig rig;
                  rig.conversations.update ({ rig.pairIn () });
                  rig.info (2).wanted = true;
                  rig.tick ();
                  rig.tick ();
                  const auto asked = rig.sent.size ();
                  expect (asked > 0);
                  rig.subscribe (2);

                  rig.conversations.reconnect ({ 2, 3 });
                  expect (rig.info (2).subscriptions ().empty (), "what it held before is gone");
                  expect (!rig.info (2).queried.get ());
                  rig.tick ();
                  rig.tick ();
                  expectEquals ((int) (rig.sent.size () - asked), 2, "the Stream probe, then one Discovery Inquiry");
                  expect (std::all_of (rig.sent.begin (), rig.sent.end (), [] (const Sent& s) { return s.endpoint == 3; }));

                  rig.conversations.reconnect ({ 1 });
                  expect (rig.info (2).queried.get (), "another device's reconnect leaves it alone");
              });

        test ("pausing the asking endpoint pauses the device's conversation; pausing the input of a pair alone does not",
              [&] ()
              {
                  Rig rig;
                  rig.conversations.update ({ rig.ump (), rig.pairIn () });
                  auto ump  = rig.subscribe (1);
                  auto pair = rig.subscribe (2);

                  rig.paused = { 2 };
                  rig.conversations.pauseChanged (DeviceInfo::now ());
                  expectEquals (rig.closingEnds (3), 0);
                  rig.paused = { 1, 2, 3 };
                  rig.conversations.pauseChanged (DeviceInfo::now ());
                  rig.conversations.pauseChanged (DeviceInfo::now ());
                  expectEquals (rig.closingEnds (1), 1, "once");
                  expectEquals (rig.closingEnds (3), 1);
                  expect (ump.suspended.get () && pair.suspended.get ());

                  rig.paused.clear ();
                  rig.conversations.pauseChanged (DeviceInfo::now ());
                  expect (ump.subscribeRequest ().isPending () && ump.isStart (), "started again");
                  expect (pair.subscribeRequest ().isPending () && pair.isStart ());
              });

        test ("closing (as the app quits) ends every device's subscriptions and drops every conversation",
              [&] ()
              {
                  Rig rig;
                  rig.conversations.update ({ rig.ump (), rig.pairIn () });
                  rig.subscribe (1);
                  rig.subscribe (2);
                  rig.conversations.close ();
                  expectEquals (rig.closingEnds (1), 1);
                  expectEquals (rig.closingEnds (3), 1);
                  expectEquals ((int) rig.conversations.size (), 0);
              });

        test ("quitting sends one Invalidate MUID for the app's MUID to every device that can be asked, after its ends",
              [&] ()
              {
                  Rig rig;
                  rig.conversations.update ({ rig.pairIn () });
                  rig.subscribe (2);
                  rig.conversations.quit ();
                  expectEquals (rig.closingOfType (3, scope::CiType::invalidateMuid), 1);
                  expect (!rig.sent.empty () && rig.sent.back ().ciType == scope::CiType::invalidateMuid,
                          "after the subscription ends, which use the MUID");
                  expectEquals ((int) rig.conversations.size (), 0);

                  Rig unasked;
                  unasked.conversations.update ({ unasked.device (1, -1) });
                  unasked.conversations.quit ();
                  expect (unasked.sent.empty (), "nothing for a device nothing can ask");
              });

        test ("the app's MUID changing ends every transaction, and every device is asked Discovery again",
              [&] ()
              {
                  Rig rig;
                  rig.conversations.update ({ rig.ump (), rig.pairIn () });
                  auto sub = rig.subscribe (1);
                  rig.subscribe (2);
                  rig.info (1).functionBlock (0).midiCiVersion = 2;
                  rig.info (2).functionBlock (0).ciAssumed     = true;
                  rig.conversations.muidChanged ();
                  expect (sub.lost.get (), "the device has forgotten it");
                  rig.tick ();
                  expectEquals (rig.discoveries (1), 1);
                  expectEquals (rig.discoveries (3), 1);
              });

        test ("a device's MUID invalidated: whichever device answered with it has left MIDI-CI",
              [&] ()
              {
                  Rig rig;
                  rig.conversations.update ({ rig.ump (), rig.pairIn () });
                  rig.subscribe (1);
                  rig.conversations.deviceLeft (0x42);
                  expect (rig.info (1).functionBlock (0).ciStatus (1.0) == CiStatus::left);
              });

        test ("a device's own Discovery reaches the device whose endpoint it arrived at: the input of a pair",
              [&] ()
              {
                  Rig rig;
                  rig.conversations.update ({ rig.ump (), rig.pairIn () });
                  rig.subscribe (2);
                  auto block       = rig.info (2).functionBlock (0);
                  block.ciAssumed  = true;
                  block.numGroups  = 1;
                  const auto bytes = scope::CiDiscoveryInquiry::make (2, 0x77, {}, scope::CiCategory::propertyExchange, 512);
                  rig.conversations.deviceDiscovered (2, scope::CiDiscoveryInquiry { scope::Message { scope::MessageType::ci, 0, bytes } });
                  expectEquals (block.ciMuid.get (), 0x77);
                  expectEquals (rig.info (1).functionBlocks ().size (), (size_t) 0, "the other device is not touched");
              });

        test ("an invalidated MUID forgets the profiles of its function blocks alone, on the endpoint whose reports "
              "they are",
              [&] ()
              {
                  Rig rig;
                  rig.conversations.update ({ rig.ump (), rig.pairIn () });
                  rig.block (1, 0, 0, 2, 0x42);
                  rig.block (1, 1, 2, 3, 0x43);
                  rig.block (2, 0, 0, 1, 0x44);
                  rig.conversations.deviceLeft (0x43);
                  expect (rig.forgotten == std::vector<std::array<int, 3>> { { 1, 2, 3 } });
                  rig.conversations.deviceLeft (0x43);
                  rig.conversations.deviceLeft (0x99);
                  expectEquals ((int) rig.forgotten.size (), 1, "gone already, or nobody's");
                  rig.conversations.deviceLeft (0x44);
                  expect (rig.forgotten.back () == std::array<int, 3> { 2, 0, 1 }, "a pair's input");
              });

        test ("a function block's MUID changing forgets its profiles; a first Discovery, a repeat, or one after it "
              "left does not",
              [&] ()
              {
                  Rig rig;
                  rig.conversations.update ({ rig.ump () });
                  rig.block (1, 0, 0, 2, 0x42);
                  rig.block (1, 1, 2, 3, 0);
                  rig.discover (1, 2, 0x43);
                  rig.discover (1, 0, 0x42);
                  expect (rig.forgotten.empty ());
                  rig.discover (1, 0, 0x45);
                  expect (rig.forgotten == std::vector<std::array<int, 3>> { { 1, 0, 2 } });

                  rig.conversations.deviceLeft (0x45);
                  rig.forgotten.clear ();
                  rig.discover (1, 0, 0x46);
                  expect (rig.forgotten.empty (), "forgotten when it left");
              });

        test ("a block's MUID is still known after the model has dropped it, so its going or changing is not missed",
              [&] ()
              {
                  Rig rig;
                  rig.conversations.update ({ rig.ump () });
                  rig.block (1, 0, 0, 2, 0x42);
                  rig.block (1, 1, 2, 3, 0x43);
                  rig.tick ();
                  // another endpoint coming or going, then the app's own MUID changing
                  rig.conversations.reconnect ({ 1 });
                  rig.conversations.muidChanged ();
                  expect (rig.forgotten.empty ());
                  rig.conversations.deviceLeft (0x42);
                  expect (rig.forgotten == std::vector<std::array<int, 3>> { { 1, 0, 2 } });
                  rig.forgotten.clear ();
                  rig.discover (1, 2, 0x43);
                  expect (rig.forgotten.empty ());
                  rig.discover (1, 2, 0x47);
                  expect (rig.forgotten == std::vector<std::array<int, 3>> { { 1, 2, 3 } });
              });

        test ("the app's MUID changing forgets no profiles",
              [&] ()
              {
                  Rig rig;
                  rig.conversations.update ({ rig.ump () });
                  rig.block (1, 0, 0, 1, 0x42);
                  rig.conversations.muidChanged ();
                  expect (rig.forgotten.empty ());
              });
    }
};

static Test_CiConversations test_CiConversations;
