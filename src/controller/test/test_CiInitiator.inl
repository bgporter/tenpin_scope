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

#include "midi/ci/discovery.h"
#include "midi/ci/profile.h"
#include "midi/ci/propertyExchange.h"

#include <set>

class Test_CiInitiator : public TestSuite
{
public:
    Test_CiInitiator ()
    : TestSuite ("CiInitiator", "controller")
    {
    }

    static constexpr int muid = 0x0123456;

    /// A sender that keeps what it is given (the payloads are copied: a Message only views its bytes).
    struct Rig
    {
        MidiEndpointProperties props { juce::ump::EndpointId {} };
        std::vector<std::vector<uint8_t>> payloads;
        std::vector<int> groups;
        /// The PE messages sent in chunks, each copied whole, and the chunk size each was given.
        struct SentPe
        {
            int group;
            scope::PeAddress address;
            std::vector<uint8_t> payload;
            int maxChunkBytes;
            scope::PeMessage message () const { return { group, address, payload }; }
        };
        std::vector<SentPe> pe;
        bool accept { true };
        bool allowed { true };
        CiInitiator initiator { makeInitiator () };

        /// An initiator over this rig's DeviceInfo that sends into it.
        CiInitiator makeInitiator ()
        {
            return { props.deviceInfo, muid,
                     [this] (const scope::Message& m)
                     {
                         payloads.emplace_back (m.payload.begin (), m.payload.end ());
                         groups.push_back (m.group);
                         return accept;
                     },
                     [this] (const scope::PeMessage& m, int maxChunkBytes)
                     {
                         pe.push_back ({ m.group, m.address (), { m.payload.begin (), m.payload.end () }, maxChunkBytes });
                         return accept;
                     },
                     [this] { return allowed; } };
        }

        /// One controller tick as the Endpoint runs it: a new initiator each time, over the same DeviceInfo.
        void tick (double now) { makeInitiator ().update (now); }

        /// A function block with its info, claiming MIDI-CI at this version.
        FunctionBlockInfo addBlock (int number, int firstGroup, int ciVersion, bool active = true)
        {
            auto block       = props.deviceInfo.functionBlock (number);
            block.hasInfo    = true;
            block.active     = active;
            block.firstGroup = firstGroup;
            block.numGroups  = 1;
            block.midiCiVersion = ciVersion;
            return block;
        }
    };

    void runTest () override
    {
        using namespace scope;

        test ("nothing is sent until the endpoint's own inquiries have gone out",
              [&] ()
              {
                  Rig rig;
                  rig.addBlock (0, 0, 2);
                  rig.initiator.update (1.0);
                  expectEquals ((int) rig.payloads.size (), 0);

                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  expectEquals ((int) rig.payloads.size (), 1);
              });

        test ("a Discovery Inquiry goes to the broadcast MUID from ours, on the block's first group",
              [&] ()
              {
                  Rig rig;
                  rig.addBlock (3, 5, 2);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);

                  expectEquals ((int) rig.payloads.size (), 1);
                  expectEquals (rig.groups[0], 5);
                  scope::Message m { MessageType::ci, 5, rig.payloads[0] };
                  CiDiscoveryInquiry inquiry { m };
                  expectEquals (inquiry.ciType (), CiType::discoveryInquiry);
                  expectEquals (inquiry.sourceMuid (), muid);
                  expect (inquiry.isBroadcast ());
                  expect (inquiry.maxSysexSize () >= 512);
              });

        test ("each block that claims MIDI-CI is asked once, and the question is noted in its record",
              [&] ()
              {
                  Rig rig;
                  rig.addBlock (0, 0, 2);
                  rig.addBlock (1, 1, 1);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (7.5);
                  rig.initiator.update (8.0);
                  expectEquals ((int) rig.payloads.size (), 2);

                  auto block = rig.props.deviceInfo.findFunctionBlock (1);
                  expect (block->ciQueried.get ());
                  expect (block->ciAwaiting.get ());
                  expectEquals (block->ciQueryTime.get (), 7.5);
                  expect (block->ciStatus (8.0) == CiStatus::waiting);
              });

        test ("blocks that do not claim MIDI-CI, are inactive or have no info yet are not asked",
              [&] ()
              {
                  Rig rig;
                  rig.addBlock (0, 0, 0);
                  rig.addBlock (1, 1, 2, false);
                  rig.props.deviceInfo.functionBlock (2).midiCiVersion = 2; // named, but no info yet
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  expectEquals ((int) rig.payloads.size (), 0);
              });

        test ("a block that becomes active is asked then",
              [&] ()
              {
                  Rig rig;
                  auto block = rig.addBlock (0, 0, 2, false);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  expectEquals ((int) rig.payloads.size (), 0);
                  block.active = true;
                  rig.initiator.update (2.0);
                  expectEquals ((int) rig.payloads.size (), 1);
              });

        test ("a block we made up for a MIDI 1.0 device is asked",
              [&] ()
              {
                  Rig rig;
                  auto block      = rig.addBlock (0, 0, 0);
                  block.ciAssumed = true;
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  expectEquals ((int) rig.payloads.size (), 1);
              });

        test ("nothing is sent while sending is not allowed, and it goes out once it is",
              [&] ()
              {
                  Rig rig;
                  rig.addBlock (0, 0, 2);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.allowed = false;
                  rig.initiator.update (1.0);
                  expectEquals ((int) rig.payloads.size (), 0);
                  expect (!rig.props.deviceInfo.findFunctionBlock (0)->ciQueried.get ());

                  rig.allowed = true;
                  rig.initiator.update (2.0);
                  expectEquals ((int) rig.payloads.size (), 1);
              });

        test ("a send the output refuses is not retried: the block reads as not answering",
              [&] ()
              {
                  Rig rig;
                  rig.addBlock (0, 0, 2);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.accept = false;
                  rig.initiator.update (1.0);
                  rig.accept = true;
                  rig.initiator.update (2.0);
                  expectEquals ((int) rig.payloads.size (), 1);
                  expect (rig.props.deviceInfo.findFunctionBlock (0)->ciStatus (10.0) == CiStatus::noReply);
              });

        test ("a new inquiry round (blocks forgotten and learned again) asks again",
              [&] ()
              {
                  Rig rig;
                  rig.addBlock (0, 0, 2);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  rig.props.deviceInfo.forgetWhatWeKnow ();
                  rig.addBlock (0, 0, 2);
                  rig.props.deviceInfo.markQueried (2.0);
                  rig.initiator.update (2.0);
                  expectEquals ((int) rig.payloads.size (), 2);
              });

        /// A block that has answered Discovery, as the updater would have recorded it.
        auto answered = [] (FunctionBlockInfo block, int categories, int blockMuid, int format = 2)
        {
            block.hasCiReply   = true;
            block.ciAwaiting   = false;
            block.ciMuid       = blockMuid;
            block.ciFormat     = format;
            block.ciCategories = categories;
        };

        test ("no Profile Inquiry goes out until the block has answered Discovery",
              [&] ()
              {
                  Rig rig;
                  rig.addBlock (0, 0, 2);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  expectEquals ((int) rig.payloads.size (), 1); // only the Discovery Inquiry
                  rig.initiator.update (2.0);
                  expectEquals ((int) rig.payloads.size (), 1);
              });

        test ("a block that supports Profiles is sent a Profile Inquiry, from our MUID to its own, once",
              [&] ()
              {
                  Rig rig;
                  auto block = rig.addBlock (0, 4, 2);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  answered (block, CiCategory::profileConfiguration, 0x0ABCDEF, 2);
                  rig.initiator.update (5.5);
                  rig.initiator.update (6.0);

                  expectEquals ((int) rig.payloads.size (), 2);
                  expectEquals (rig.groups[1], 4);
                  scope::Message m { MessageType::ci, 4, rig.payloads[1] };
                  CiProfileInquiry inquiry { m };
                  expectEquals (inquiry.ciType (), CiType::profileInquiry);
                  expectEquals (inquiry.sourceMuid (), muid);
                  expectEquals (inquiry.destMuid (), 0x0ABCDEF);
                  expectEquals (inquiry.messageFormat (), 2);

                  auto after = rig.props.deviceInfo.findFunctionBlock (0);
                  expect (after->profileQueried.get ());
                  expect (after->profileAwaiting.get ());
                  expectEquals (after->profileQueryTime.get (), 5.5);
                  expect (after->profileStatus (6.0) == FeatureStatus::waiting);
              });

        test ("the Profile Inquiry uses the format the block answered in",
              [&] ()
              {
                  Rig rig;
                  auto block = rig.addBlock (0, 0, 1);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  answered (block, CiCategory::profileConfiguration, 0x42, 1);
                  rig.initiator.update (2.0);
                  scope::Message m { MessageType::ci, 0, rig.payloads[1] };
                  expectEquals (CiMessage { m }.messageFormat (), 1);
              });

        test ("a block that does not support Profiles is not sent a Profile Inquiry",
              [&] ()
              {
                  Rig rig;
                  auto block = rig.addBlock (0, 0, 2);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  answered (block, CiCategory::processInquiry, 0x42);
                  rig.initiator.update (2.0);
                  expectEquals ((int) rig.payloads.size (), 1);
              });

        test ("no Profile Inquiry while sending is not allowed; it goes out afterwards",
              [&] ()
              {
                  Rig rig;
                  auto block = rig.addBlock (0, 0, 2);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  answered (block, CiCategory::profileConfiguration, 0x42);
                  rig.allowed = false;
                  rig.initiator.update (2.0);
                  expectEquals ((int) rig.payloads.size (), 1);
                  rig.allowed = true;
                  rig.initiator.update (3.0);
                  expectEquals ((int) rig.payloads.size (), 2);
              });

        /// A block that answered Discovery with Profiles, with a profile on this CI device ID.
        auto withProfile = [&] (Rig& rig, int blockMuid, int address, bool enabled, int channels = 0)
        {
            auto block = rig.addBlock (0, 2, 2);
            rig.props.deviceInfo.markQueried (1.0);
            rig.initiator.update (1.0);
            answered (block, CiCategory::profileConfiguration, blockMuid);
            block.profileQueried = true;
            auto profile         = block.profile ({ 0x7E, 1, 2, 3, 4 }, address);
            profile.enabled      = enabled;
            profile.channels     = channels;
            return profile;
        };

        test ("a switch the user asked for goes out as Set Profile On, to the profile's CI device ID, once",
              [&] ()
              {
                  Rig rig;
                  auto profile = withProfile (rig, 0x0ABCDEF, 3, false);
                  const auto before = rig.payloads.size ();
                  rig.initiator.update (2.0);
                  expectEquals ((int) rig.payloads.size (), (int) before); // nothing asked yet

                  profile.requestSwitch (true, 2.0);
                  rig.initiator.update (5.0);
                  rig.initiator.update (6.0);
                  expectEquals ((int) rig.payloads.size (), (int) before + 1);

                  scope::Message m { MessageType::ci, 2, rig.payloads.back () };
                  CiProfileSetOn on { m };
                  expectEquals (on.ciType (), CiType::profileSetOn);
                  expectEquals (on.deviceId (), 3);
                  expectEquals (on.sourceMuid (), muid);
                  expectEquals (on.destMuid (), 0x0ABCDEF);
                  expect (on.profile () == ProfileId { 0x7E, 1, 2, 3, 4 });
                  expectEquals (on.numChannels (), 1);
                  expectEquals (rig.groups.back (), 2);

                  // sent, and waiting for the device to report it; the profile itself is as it was
                  expect (profile.switchAwaiting.get () && profile.switchTarget.get ());
                  expectEquals (profile.switchTime.get (), 5.0);
                  expect (profile.switchStatus (6.0) == SwitchStatus::waiting);
                  expect (!profile.enabled.get ());
              });

        test ("Set Profile Off goes to the function block's device ID, and On asks for the channels it was on",
              [&] ()
              {
                  Rig rig;
                  auto profile = withProfile (rig, 0x42, ProfileInfo::addressFunctionBlock, true, 4);
                  profile.requestSwitch (false, 2.0);
                  rig.initiator.update (3.0);
                  scope::Message off { MessageType::ci, 2, rig.payloads.back () };
                  expectEquals (CiProfileSetOff { off }.ciType (), CiType::profileSetOff);
                  expectEquals (CiProfileSetOff { off }.deviceId (), (int) ProfileInfo::addressFunctionBlock);

                  profile.switchAwaiting = false;
                  profile.requestSwitch (true, 4.0);
                  rig.initiator.update (5.0);
                  scope::Message on { MessageType::ci, 2, rig.payloads.back () };
                  expectEquals (CiProfileSetOn { on }.numChannels (), 4);
              });

        test ("a switch is not sent while sending is not allowed, and goes out afterwards",
              [&] ()
              {
                  Rig rig;
                  auto profile = withProfile (rig, 0x42, 1, false);
                  const auto before = rig.payloads.size ();
                  profile.requestSwitch (true, 2.0);
                  rig.allowed = false;
                  rig.initiator.update (3.0);
                  expectEquals ((int) rig.payloads.size (), (int) before);
                  expect (profile.switchStatus (3.0) == SwitchStatus::pending);
                  rig.allowed = true;
                  rig.initiator.update (4.0);
                  expectEquals ((int) rig.payloads.size (), (int) before + 1);
              });

        test ("a switch the output refuses reads as rejected, not as waiting",
              [&] ()
              {
                  Rig rig;
                  auto profile = withProfile (rig, 0x42, 1, false);
                  profile.requestSwitch (true, 2.0);
                  rig.accept = false;
                  rig.initiator.update (3.0);
                  expect (profile.switchStatus (3.0) == SwitchStatus::rejected);
              });

        /// The header text of a Get Property Data Inquiry sent as payload i.
        auto getHeader = [] (const std::vector<uint8_t>& payload)
        {
            scope::Message m { MessageType::ci, 0, payload };
            CiPeGetPropertyDataInquiry inquiry { m };
            const auto h = inquiry.headerData ();
            return juce::JSON::fromString (juce::String::fromUTF8 (reinterpret_cast<const char*> (h.data ()), (int) h.size ()));
        };

        test ("a block that does not support Property Exchange is never sent PE messages",
              [&] ()
              {
                  Rig rig;
                  auto block = rig.addBlock (0, 0, 2);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  answered (block, CiCategory::profileConfiguration, 0x42);
                  rig.initiator.update (2.0);
                  rig.initiator.update (3.0);
                  expectEquals ((int) rig.payloads.size (), 2); // Discovery, Profile Inquiry
                  expect (!block.peQueried.get ());
              });

        test ("a block that supports Property Exchange is sent PE Capabilities, from our MUID to its own, once",
              [&] ()
              {
                  Rig rig;
                  auto block = rig.addBlock (0, 3, 2);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  answered (block, CiCategory::propertyExchange, 0x0ABCDEF, 2);
                  rig.initiator.update (5.5);
                  rig.initiator.update (6.0);

                  expectEquals ((int) rig.payloads.size (), 2);
                  expectEquals (rig.groups[1], 3);
                  scope::Message m { MessageType::ci, 3, rig.payloads[1] };
                  CiPeCapabilitiesInquiry inquiry { m };
                  expectEquals (inquiry.ciType (), CiType::peCapabilitiesInquiry);
                  expectEquals (inquiry.sourceMuid (), muid);
                  expectEquals (inquiry.destMuid (), 0x0ABCDEF);
                  expect (block.peQueried.get () && block.peAwaiting.get ());
                  expectEquals (block.peQueryTime.get (), 5.5);
              });

        test ("Get ResourceList goes out once the capabilities have been answered, and only once",
              [&] ()
              {
                  Rig rig;
                  auto block = rig.addBlock (0, 0, 2);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  answered (block, CiCategory::propertyExchange, 0x42);
                  rig.initiator.update (2.0);
                  rig.initiator.update (3.0); // still no capabilities reply
                  expectEquals ((int) rig.payloads.size (), 2);

                  block.hasPeReply = true;
                  rig.initiator.update (4.0);
                  rig.initiator.update (5.0);
                  expectEquals ((int) rig.payloads.size (), 3);

                  scope::Message m { MessageType::ci, 0, rig.payloads[2] };
                  CiPeGetPropertyDataInquiry inquiry { m };
                  expectEquals (inquiry.ciType (), CiType::peGetPropertyDataInquiry);
                  expectEquals (inquiry.destMuid (), 0x42);
                  expectEquals (getHeader (rig.payloads[2]).getProperty ("resource", {}).toString (),
                                juce::String ("ResourceList"));
                  expectEquals (inquiry.requestId (), block.listRequestId.get ());
                  expect (block.listAwaiting.get ());
              });

        test ("a ResourceList someone else got first is not asked for again",
              [&] ()
              {
                  Rig rig;
                  auto block = rig.addBlock (0, 0, 2);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  answered (block, CiCategory::propertyExchange, 0x42);
                  block.peQueried       = true;
                  block.hasPeReply      = true;
                  block.hasResourceList = true;
                  rig.initiator.update (2.0);
                  expectEquals ((int) rig.payloads.size (), 1);
              });

        test ("each resource that can be got is asked for, one at a time when the block says so, with its own request ID",
              [&] ()
              {
                  Rig rig;
                  auto block = rig.addBlock (0, 0, 2);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  answered (block, CiCategory::propertyExchange, 0x42);
                  block.peQueried       = true;
                  block.hasPeReply      = true;
                  block.peSimultaneous  = 1;
                  block.listQueried     = true;
                  block.hasResourceList = true;
                  block.resource ("DeviceInfo");
                  block.resource ("ChannelList");
                  block.resource ("Secret").canGet = false;
                  block.resource ("ResourceList");

                  rig.initiator.update (2.0);
                  expectEquals ((int) rig.payloads.size (), 2); // Discovery and DeviceInfo
                  expectEquals (getHeader (rig.payloads[1]).getProperty ("resource", {}).toString (), juce::String ("DeviceInfo"));
                  rig.initiator.update (2.5);
                  expectEquals ((int) rig.payloads.size (), 2); // waiting for the first

                  // its reply arrives: the next goes out
                  auto first      = block.findResource ("DeviceInfo");
                  first->awaiting = false;
                  first->hasReply = true;
                  rig.initiator.update (3.0);
                  expectEquals ((int) rig.payloads.size (), 3);
                  expectEquals (getHeader (rig.payloads[2]).getProperty ("resource", {}).toString (), juce::String ("ChannelList"));
                  expect (block.findResource ("ChannelList")->requestId.get () != first->requestId.get ());

                  block.findResource ("ChannelList")->awaiting = false;
                  rig.initiator.update (4.0);
                  expectEquals ((int) rig.payloads.size (), 3); // Secret and ResourceList are not asked for
              });

        test ("a resource that never answers does not hold up the rest",
              [&] ()
              {
                  Rig rig;
                  auto block = rig.addBlock (0, 0, 2);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  answered (block, CiCategory::propertyExchange, 0x42);
                  block.peQueried       = true;
                  block.hasPeReply      = true;
                  block.peSimultaneous  = 1;
                  block.listQueried     = true;
                  block.hasResourceList = true;
                  block.resource ("A");
                  block.resource ("B");
                  rig.initiator.update (2.0);
                  expectEquals ((int) rig.payloads.size (), 2);
                  rig.initiator.update (2.0 + kDeviceInfoNoReplySeconds + 1.0);
                  expectEquals ((int) rig.payloads.size (), 3);
              });

        test ("a block asked for resources more than once in a row gets distinct request IDs",
              [&] ()
              {
                  Rig rig;
                  auto block = rig.addBlock (0, 0, 2);
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.initiator.update (1.0);
                  answered (block, CiCategory::propertyExchange, 0x42);
                  block.peQueried       = true;
                  block.hasPeReply      = true;
                  block.peSimultaneous  = 4;
                  block.listQueried     = true;
                  block.hasResourceList = true;
                  for (const char* name : { "A", "B", "C" })
                      block.resource (name);
                  rig.initiator.update (2.0);
                  expectEquals ((int) rig.payloads.size (), 4);
                  std::set<int> ids;
                  for (auto& r : block.resources ())
                      ids.insert (r.requestId.get ());
                  expectEquals ((int) ids.size (), 3);
              });

        /// A block that has answered Discovery, PE Capabilities and its ResourceList, taking this many requests at once.
        auto listed = [&] (Rig& rig, int simultaneous)
        {
            auto block = rig.addBlock (0, 0, 2);
            rig.props.deviceInfo.markQueried (1.0);
            rig.tick (1.0);
            answered (block, CiCategory::propertyExchange, 0x42);
            block.peQueried       = true;
            block.hasPeReply      = true;
            block.peSimultaneous  = simultaneous;
            block.listQueried     = true;
            block.hasResourceList = true;
            return block;
        };

        test ("a request ID still in use is not given out again on a later tick, though each tick has a new initiator",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 2);
                  auto a     = block.resource ("A");
                  auto b     = block.resource ("B");
                  auto c     = block.resource ("C");
                  rig.tick (2.0); // A and B go out
                  expect (a.awaiting.get () && b.awaiting.get ());
                  expect (a.requestId.get () != b.requestId.get ());

                  b.awaiting = false; // B is answered, A is not
                  b.hasReply = true;
                  rig.tick (2.1);
                  expect (c.awaiting.get ());
                  expect (c.requestId.get () != a.requestId.get (), "C took the ID A is still waiting on");
              });

        test ("a request ID still waiting for its reply is not used again, after the IDs wrap past 127",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 2);
                  auto held  = block.resource ("Held");
                  rig.tick (2.0);
                  expect (held.awaiting.get ());
                  const int heldId = held.requestId.get ();

                  // 200 more Gets, each answered before the next goes out, while Held never is
                  std::set<int> seen;
                  for (int i = 0; i < 200; ++i)
                  {
                      auto r = block.resource ("R" + juce::String (i));
                      rig.tick (2.0 + i * 0.001);
                      expect (r.awaiting.get ());
                      expect (r.requestId.get () != heldId, "reused " + juce::String (heldId));
                      expect (r.requestId.get () >= 0 && r.requestId.get () <= 127);
                      seen.insert (r.requestId.get ());
                      r.awaiting = false;
                      r.hasReply = true;
                  }
                  expectEquals ((int) seen.size (), 127); // every ID but the held one came round
              });

        test ("a resource that needs a resId is not asked for: a Get without one can only fail",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 4);
                  block.resource ("X-Patch").requireResId = true;
                  block.resource ("DeviceInfo");
                  rig.tick (2.0);
                  rig.tick (3.0);
                  expectEquals ((int) rig.payloads.size (), 2); // Discovery and DeviceInfo
                  expectEquals (getHeader (rig.payloads[1]).getProperty ("resource", {}).toString (), juce::String ("DeviceInfo"));
                  expect (!block.findResource ("X-Patch")->queried.get ());
              });

        /// A resource of the listed block that needs a resId, with p01 linked.
        auto programs = [&] (FunctionBlockInfo& block)
        {
            auto r          = block.resource ("X-Program");
            r.requireResId  = true;
            r.canSet        = "full";
            r.canSubscribe  = true;
            return *r.addLinkedResId ("p01", "Warm Pad");
        };

        test ("a resId is read only once it is wanted, and its Get names it",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 4);
                  auto p01   = programs (block);
                  rig.tick (2.0);
                  expectEquals ((int) rig.payloads.size (), 1, "nothing read because it was found");

                  p01.want ();
                  rig.tick (3.0);
                  rig.tick (3.1);
                  expectEquals ((int) rig.payloads.size (), 2);
                  if (rig.payloads.size () != 2)
                      return;
                  const auto header = getHeader (rig.payloads[1]);
                  expectEquals (header.getProperty ("resource", {}).toString (), juce::String ("X-Program"));
                  expectEquals (header.getProperty ("resId", {}).toString (), juce::String ("p01"));
                  scope::Message m { MessageType::ci, 0, rig.payloads[1] };
                  expectEquals (CiPeGetPropertyDataInquiry { m }.requestId (), p01.requestId.get ());
              });

        test ("an ordinary resource's Get names no resId",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 4);
                  block.resource ("DeviceInfo");
                  rig.tick (2.0);
                  expectEquals ((int) rig.payloads.size (), 2);
                  expect (!getHeader (rig.payloads[1]).hasProperty ("resId"));
              });

        test ("a list the device reads in pages asks for its first page; any other resource's Get carries no offset or limit",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 4);
                  block.resource ("X-ProgramList").canPaginate = true;
                  block.resource ("DeviceInfo");
                  rig.tick (2.0);
                  expectEquals ((int) rig.payloads.size (), 3);
                  if (rig.payloads.size () != 3)
                      return;
                  const auto paged = getHeader (rig.payloads[1]);
                  expectEquals (paged.getProperty ("resource", {}).toString (), juce::String ("X-ProgramList"));
                  expectEquals (static_cast<int> (paged.getProperty ("offset", -1)), 0);
                  expectEquals (static_cast<int> (paged.getProperty ("limit", -1)), 50);
                  const auto whole = getHeader (rig.payloads[2]);
                  expect (!whole.hasProperty ("offset") && !whole.hasProperty ("limit"));
              });

        test ("Read more goes out as an ordinary Get for the next page; a re-read asks for as many entries as were read",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 1);
                  auto list  = block.resource ("X-ProgramList");
                  list.canPaginate = true;
                  rig.tick (2.0);
                  list.awaiting = false;
                  list.recordPage (50, 128);

                  list.requestReadMore ();
                  rig.allowed = false;
                  rig.tick (3.0);
                  expectEquals ((int) rig.payloads.size (), 2, "not while sending is not allowed");
                  rig.allowed = true;
                  block.resource ("Busy").ask (3.0, block.takeRequestId ());
                  rig.tick (3.1);
                  expectEquals ((int) rig.payloads.size (), 2, "it counts against the requests the block takes at once");
                  block.resource ("Busy").awaiting = false;
                  rig.tick (3.2);
                  expectEquals ((int) rig.payloads.size (), 3);
                  if (rig.payloads.size () != 3)
                      return;
                  auto header = getHeader (rig.payloads[2]);
                  expectEquals (static_cast<int> (header.getProperty ("offset", -1)), 50);
                  expectEquals (static_cast<int> (header.getProperty ("limit", -1)), 50);
                  scope::Message m { MessageType::ci, 0, rig.payloads[2] };
                  expectEquals (CiPeGetPropertyDataInquiry { m }.requestId (), list.requestId.get (), "its own request ID");

                  list.awaiting = false;
                  list.recordPage (50, 128);
                  list.readAgain ();
                  rig.tick (4.0);
                  expectEquals ((int) rig.payloads.size (), 4);
                  if (rig.payloads.size () != 4)
                      return;
                  header = getHeader (rig.payloads[3]);
                  expectEquals (static_cast<int> (header.getProperty ("offset", -1)), 0);
                  expectEquals (static_cast<int> (header.getProperty ("limit", -1)), 100);
              });

        const auto peHeader = [] (const Rig::SentPe& sent) { return sent.message ().header (); };

        test ("a Set of a resId names it",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 4);
                  auto p01   = programs (block);
                  p01.requestSet (R"({"volume":1})", false, "ASCII", 2.0);
                  rig.tick (2.0);
                  expectEquals ((int) rig.pe.size (), 1);
                  if (rig.pe.size () != 1)
                      return;
                  expectEquals (peHeader (rig.pe[0]).getProperty ("resource", {}).toString (), juce::String ("X-Program"));
                  expectEquals (peHeader (rig.pe[0]).getProperty ("resId", {}).toString (), juce::String ("p01"));
                  expect (!peHeader (rig.pe[0]).hasProperty ("setPartial"));
              });
        const auto peBody   = [] (const Rig::SentPe& sent)
        {
            const auto decoded = sent.message ().decodedData ();
            return juce::String::fromUTF8 (reinterpret_cast<const char*> (decoded.bytes.data ()), (int) decoded.bytes.size ());
        };

        test ("a Set the user asked for goes out once, from our MUID to the block's, with a request ID of its own",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 4);
                  auto r     = block.resource ("X-Patch");
                  r.canGet   = false;
                  r.canSet   = "full";
                  expect (r.requestSet (R"({ "volume" : 99 })", false, "ASCII", 2.0));
                  rig.tick (2.0);
                  rig.tick (2.1);

                  expectEquals ((int) rig.pe.size (), 1);
                  const auto& sent = rig.pe[0];
                  expectEquals (sent.address.ciType, CiType::peSetPropertyDataInquiry);
                  expectEquals (sent.address.sourceMuid, muid);
                  expectEquals (sent.address.destMuid, 0x42);
                  expectEquals (sent.group, 0);
                  expectEquals (sent.address.requestId, r.setRequestId.get ());
                  expectEquals (peHeader (sent).getProperty ("resource", {}).toString (), juce::String ("X-Patch"));
                  expect (!peHeader (sent).hasProperty ("setPartial"));
                  expectEquals (peBody (sent), juce::String (R"({ "volume" : 99 })"));
                  expect (r.setStatus (2.2) == SetStatus::waiting);
              });

        test ("a partial Set says so in its header, and the data goes in the encoding asked for",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 4);
                  auto r     = block.resource ("X-Patch");
                  r.canGet   = false;
                  r.canSet   = "partial";
                  r.requestSet (R"({"/volume":99})", true, "zlib+Mcoded7", 2.0);
                  rig.tick (2.0);
                  expectEquals ((int) rig.pe.size (), 1);
                  expect (static_cast<bool> (peHeader (rig.pe[0]).getProperty ("setPartial", false)));
                  expectEquals (peHeader (rig.pe[0]).getProperty ("mutualEncoding", {}).toString (), juce::String ("zlib+Mcoded7"));
                  expectEquals (peBody (rig.pe[0]), juce::String (R"({"/volume":99})"));
              });

        test ("a Set is cut into chunks that fit the block's largest sysex message, or 512 bytes if it gave none",
              [&] ()
              {
                  for (const auto [maxSysex, limit] : { std::pair { 300, 300 }, std::pair { 0, 512 } })
                  {
                      Rig rig;
                      auto block       = listed (rig, 4);
                      block.ciMaxSysex = maxSysex;
                      auto r           = block.resource ("X-Patch");
                      r.canGet         = false;
                      r.requestSet ("\"" + juce::String::repeatedString ("x", 2000) + "\"", false, "ASCII", 2.0);
                      rig.tick (2.0);
                      expectEquals ((int) rig.pe.size (), 1);
                      const auto& sent = rig.pe[0];
                      expect (sent.maxChunkBytes > 0);
                      // every chunk, the first with the header, is within the limit
                      for (const auto& chunk : splitPeChunks (sent.message (), sent.maxChunkBytes))
                          expect (chunk.size () + 2 <= static_cast<size_t> (limit), // + F0 and F7
                                  juce::String (chunk.size ()) + " > " + juce::String (limit));
                  }
              });

        // A resource name that makes the Set's header exactly this long.
        const auto nameForHeader = [] (int headerLength)
        {
            const auto base = scope::peSetHeader ("", false, "ASCII").getNumBytesAsUTF8 ();
            return juce::String::repeatedString ("x", headerLength - static_cast<int> (base));
        };

        test ("a Set whose header cannot fit in one chunk under the block's largest sysex is not sent, and says why",
              [&] ()
              {
                  Rig rig;
                  auto block       = listed (rig, 4);
                  block.ciMaxSysex = 300;
                  // 300 bytes, less 24 of chunk framing, leaves 276: room for a 275-byte header and 1 byte of data
                  auto r   = block.resource (nameForHeader (276));
                  r.canGet = false;
                  r.requestSet ("\"abc\"", false, "ASCII", 2.0);
                  rig.tick (2.0);
                  expectEquals ((int) rig.pe.size (), 0, "not sent");
                  expect (r.setStatus (2.0) == SetStatus::rejected);
                  expectEquals (r.setRejection.get (), juce::String ("Header is too large for the device's max sysex size"));
                  expect (!r.setAwaiting.get ());
              });

        test ("a Set whose header just fits still goes out, in chunks within the limit",
              [&] ()
              {
                  Rig rig;
                  auto block       = listed (rig, 4);
                  block.ciMaxSysex = 300;
                  auto r           = block.resource (nameForHeader (275));
                  r.canGet         = false;
                  r.requestSet ("\"abc\"", false, "ASCII", 2.0);
                  rig.tick (2.0);
                  expectEquals ((int) rig.pe.size (), 1);
                  if (rig.pe.empty ())
                      return;
                  const auto& sent = rig.pe[0];
                  for (const auto& chunk : splitPeChunks (sent.message (), sent.maxChunkBytes))
                      expect (chunk.size () + 2 <= 300u, juce::String (chunk.size ()) + " > 300"); // + F0 and F7
              });

        test ("a Set waits while the block is working on as many requests as it takes",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 1);
                  auto get   = block.resource ("DeviceInfo");
                  auto r     = block.resource ("X-Patch");
                  r.canGet   = false;
                  rig.tick (2.0); // the Get goes out
                  expect (get.awaiting.get ());
                  r.requestSet ("{}", false, "ASCII", 2.1);
                  rig.tick (2.1);
                  expectEquals ((int) rig.pe.size (), 0);
                  get.awaiting = false;
                  get.hasReply = true;
                  rig.tick (2.2);
                  expectEquals ((int) rig.pe.size (), 1);
              });

        test ("a Set is not sent while sending is not allowed, and one the output refuses reads as rejected",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 4);
                  auto r     = block.resource ("X-Patch");
                  r.canGet   = false;
                  r.requestSet ("{}", false, "ASCII", 2.0);
                  rig.allowed = false;
                  rig.tick (2.0);
                  expectEquals ((int) rig.pe.size (), 0);
                  expect (r.setStatus (2.0) == SetStatus::pending);

                  rig.allowed = true;
                  rig.accept  = false;
                  rig.tick (2.1);
                  expect (r.setStatus (2.1) == SetStatus::rejected);
                  expectEquals (r.setRejection.get (), juce::String ("Could not be sent"));
              });

        /// The single-chunk PE messages of this type that were sent, with the group each went on.
        auto sentOfType = [&] (Rig& rig, int ciType)
        {
            std::vector<std::pair<int, std::vector<uint8_t>>> found;
            for (size_t i = 0; i < rig.payloads.size (); ++i)
            {
                scope::Message m { MessageType::ci, rig.groups[i], rig.payloads[i] };
                if (CiPeData { m }.ciType () == ciType)
                    found.emplace_back (rig.groups[i], rig.payloads[i]);
            }
            return found;
        };
        const auto headerOf = [] (const std::vector<uint8_t>& payload)
        {
            scope::Message m { MessageType::ci, 0, payload };
            const auto h = CiPeData { m }.headerData ();
            return juce::JSON::parse (juce::String::fromUTF8 (reinterpret_cast<const char*> (h.data ()), (int) h.size ()));
        };
        /// A resource of the listed block that can be subscribed to.
        auto subscribable = [&] (FunctionBlockInfo& block)
        {
            auto r         = block.resource ("CurrentMode");
            r.canGet       = false;
            r.canSubscribe = true;
            return r;
        };

        test ("a start the user asked for goes out once, from our MUID to the block's, naming the resource, with a request ID of its own",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 4);
                  auto r     = subscribable (block);
                  expect (r.requestSubscribe (true, 2.0));
                  rig.tick (2.0);
                  rig.tick (2.1);

                  const auto sent = sentOfType (rig, CiType::peSubscriptionInquiry);
                  expectEquals ((int) sent.size (), 1);
                  if (sent.size () != 1)
                      return;
                  expectEquals (sent[0].first, 0);
                  scope::Message m { MessageType::ci, 0, sent[0].second };
                  const CiPeSubscriptionInquiry inquiry { m };
                  expectEquals (inquiry.sourceMuid (), muid);
                  expectEquals (inquiry.destMuid (), 0x42);
                  expectEquals (inquiry.requestId (), r.subscription ()->requestId.get ());
                  const auto header = headerOf (sent[0].second);
                  expectEquals (header.getProperty ("command", {}).toString (), juce::String ("start"));
                  expectEquals (header.getProperty ("resource", {}).toString (), juce::String ("CurrentMode"));
                  expect (r.subscription ()->status (2.2) == SwitchStatus::waiting);
              });

        test ("a start for a resId names it; one for an ordinary resource names none",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 4);
                  auto p01   = programs (block);
                  auto plain = subscribable (block);
                  p01.requestSubscribe (true, 2.0);
                  plain.requestSubscribe (true, 2.0);
                  rig.tick (2.0);
                  const auto sent = sentOfType (rig, CiType::peSubscriptionInquiry);
                  expectEquals ((int) sent.size (), 2);
                  if (sent.size () != 2)
                      return;
                  juce::StringArray named;
                  for (const auto& [group, payload] : sent)
                  {
                      const auto header = headerOf (payload);
                      named.add (header.getProperty ("resource", {}).toString () + "/"
                                 + header.getProperty ("resId", {}).toString ());
                      expect (header.hasProperty ("resId") == (header.getProperty ("resource", {}).toString () == "X-Program"));
                  }
                  named.sort (false);
                  expectEquals (named.joinIntoString (","), juce::String ("CurrentMode/,X-Program/p01"));
              });

        test ("an end names the subscription by the ID the device gave it",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 4);
                  auto r     = subscribable (block);
                  r.requestSubscribe (true, 2.0);
                  rig.tick (2.0);
                  r.subscription ()->answered (200, {}, "sub328");

                  expect (r.requestSubscribe (false, 3.0));
                  rig.tick (3.0);
                  const auto sent = sentOfType (rig, CiType::peSubscriptionInquiry);
                  expectEquals ((int) sent.size (), 2);
                  if (sent.size () != 2)
                      return;
                  const auto header = headerOf (sent[1].second);
                  expectEquals (header.getProperty ("command", {}).toString (), juce::String ("end"));
                  expectEquals (header.getProperty ("subscribeId", {}).toString (), juce::String ("sub328"));
                  expect (!header.hasProperty ("resource"));
              });

        test ("a start waits while the block is working on as many requests as it takes, and one the output refuses reads as rejected",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 1);
                  auto get   = block.resource ("DeviceInfo");
                  auto r     = subscribable (block);
                  rig.tick (2.0); // the Get goes out
                  r.requestSubscribe (true, 2.1);
                  rig.tick (2.1);
                  expectEquals ((int) sentOfType (rig, CiType::peSubscriptionInquiry).size (), 0);
                  get.awaiting = false;
                  get.hasReply = true;
                  rig.accept   = false;
                  rig.tick (2.2);
                  expectEquals ((int) sentOfType (rig, CiType::peSubscriptionInquiry).size (), 1);
                  expect (r.subscription ()->status (2.2) == SwitchStatus::rejected);
                  expectEquals (r.subscription ()->rejection.get (), juce::String ("Could not be sent"));
              });

        test ("replies to the device's Subscription messages go out on the next tick with its request ID, however busy the block is",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 1);
                  block.resource ("DeviceInfo");
                  rig.tick (2.0); // the Get goes out and fills the block's one request
                  rig.props.deviceInfo.queueSubscriptionReply ({ 0, 1, 0x42, 50, 200, {}, "sub1" });
                  rig.props.deviceInfo.queueSubscriptionReply ({ 0, 1, 0x42, 51, 400, "Unknown subscribeId", "x" });
                  rig.tick (2.1);
                  rig.tick (2.2);

                  const auto sent = sentOfType (rig, CiType::peSubscriptionReply);
                  expectEquals ((int) sent.size (), 2, "each once");
                  if (sent.size () != 2)
                      return;
                  scope::Message m { MessageType::ci, 0, sent[0].second };
                  const CiPeSubscriptionReply reply { m };
                  expectEquals (reply.sourceMuid (), muid);
                  expectEquals (reply.destMuid (), 0x42);
                  expectEquals (reply.requestId (), 50);
                  expectEquals (reply.messageFormat (), 1, "in the format the device's message came in");
                  expectEquals (static_cast<int> (headerOf (sent[0].second).getProperty ("status", {})), 200);
                  expectEquals (headerOf (sent[0].second).getProperty ("subscribeId", {}).toString (), juce::String ("sub1"));
                  expectEquals (static_cast<int> (headerOf (sent[1].second).getProperty ("status", {})), 400);
                  expectEquals (headerOf (sent[1].second).getProperty ("message", {}).toString (),
                                juce::String ("Unknown subscribeId"));
                  expect (rig.props.deviceInfo.takeSubscriptionReplies ().empty ());
              });

        test ("replies wait while sending is not allowed",
              [&] ()
              {
                  Rig rig;
                  listed (rig, 1);
                  rig.props.deviceInfo.queueSubscriptionReply ({ 0, 1, 0x42, 50, 200, {}, "sub1" });
                  rig.allowed = false;
                  rig.tick (2.0);
                  expectEquals ((int) sentOfType (rig, CiType::peSubscriptionReply).size (), 0);
                  rig.allowed = true;
                  rig.tick (2.1);
                  expectEquals ((int) sentOfType (rig, CiType::peSubscriptionReply).size (), 1);
              });

        /// Two resources the device has accepted subscriptions to, as "s1" and "s2", with the block's one request busy.
        auto twoOn = [&] (Rig& rig)
        {
            auto block = listed (rig, 4);
            std::vector<ResourceInfo> list;
            for (const auto* name : { "A", "B" })
            {
                auto r         = block.resource (name);
                r.canGet       = false;
                r.canSubscribe = true;
                r.requestSubscribe (true, 2.0);
                list.push_back (r);
            }
            rig.tick (2.0); // both starts go out
            list[0].subscription ()->answered (200, {}, "s1");
            list[1].subscription ()->answered (200, {}, "s2");
            block.peSimultaneous = 1;
            block.resource ("Busy");
            rig.tick (2.1); // its Get fills the block's one request
            return list;
        };

        test ("ending every subscription now sends one end each at once, however busy the block is, and forgets them",
              [&] ()
              {
                  Rig rig;
                  twoOn (rig);
                  const auto starts = sentOfType (rig, CiType::peSubscriptionInquiry).size ();
                  rig.makeInitiator ().endSubscriptions (false);
                  auto sent = sentOfType (rig, CiType::peSubscriptionInquiry);
                  sent.erase (sent.begin (), sent.begin () + (long) starts);
                  expectEquals ((int) sent.size (), 2);
                  if (sent.size () != 2)
                      return;
                  expectEquals (headerOf (sent[0].second).getProperty ("command", {}).toString (), juce::String ("end"));
                  expectEquals (headerOf (sent[0].second).getProperty ("subscribeId", {}).toString (), juce::String ("s1"));
                  expectEquals (headerOf (sent[1].second).getProperty ("subscribeId", {}).toString (), juce::String ("s2"));
                  expect (rig.props.deviceInfo.subscriptions ().empty ());
              });

        test ("ending them to suspend them keeps each, off and suspended, waiting for no reply",
              [&] ()
              {
                  Rig rig;
                  auto list         = twoOn (rig);
                  const auto starts = sentOfType (rig, CiType::peSubscriptionInquiry).size ();
                  rig.makeInitiator ().endSubscriptions (true);
                  expectEquals ((int) (sentOfType (rig, CiType::peSubscriptionInquiry).size () - starts), 2);
                  for (auto& r : list)
                  {
                      auto sub = r.subscription ();
                      expect (sub && sub->suspended.get () && !sub->active.get () && !sub->awaiting.get ());
                  }
              });

        test ("subscriptions are ended even while a Refresh has the blocks being learned again",
              [&] ()
              {
                  Rig rig;
                  twoOn (rig);
                  const auto before = sentOfType (rig, CiType::peSubscriptionInquiry).size ();
                  rig.props.deviceInfo.forgetWhatWeKnow ();
                  rig.makeInitiator ().endSubscriptions (false);
                  const auto sent = sentOfType (rig, CiType::peSubscriptionInquiry);
                  expectEquals ((int) (sent.size () - before), 2);
                  if (sent.size () != before + 2)
                      return;
                  expectEquals (sent.back ().first, 0, "on the group the start went on");
                  scope::Message m { MessageType::ci, 0, sent.back ().second };
                  expectEquals (CiPeSubscriptionInquiry { m }.destMuid (), 0x42);
                  expect (rig.props.deviceInfo.subscriptions ().empty ());
              });

        test ("a start not answered yet, or not sent yet, is suspended with nothing to end, and starts again after",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 4);
                  auto a     = block.resource ("A");
                  auto b     = block.resource ("B");
                  for (auto* r : { &a, &b })
                  {
                      r->canGet       = false;
                      r->canSubscribe = true;
                  }
                  a.requestSubscribe (true, 2.0);
                  rig.tick (2.0); // A's start goes out
                  b.requestSubscribe (true, 2.1);
                  const auto before = sentOfType (rig, CiType::peSubscriptionInquiry).size ();
                  rig.makeInitiator ().endSubscriptions (true);
                  expectEquals ((int) sentOfType (rig, CiType::peSubscriptionInquiry).size (), (int) before);
                  for (auto* r : { &a, &b })
                  {
                      auto sub = r->subscription ();
                      expect (sub && sub->suspended.get () && sub->asked.get () == 0 && !sub->awaiting.get ());
                  }
              });

        test ("a subscription that is not on has nothing to end",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 4);
                  auto r     = subscribable (block);
                  r.requestSubscribe (true, 2.0); // asked, not sent: the device has not got it
                  rig.makeInitiator ().endSubscriptions (false);
                  expectEquals ((int) sentOfType (rig, CiType::peSubscriptionInquiry).size (), 0);
              });

        test ("a subscription to a resource that went away is forgotten once its end goes out",
              [&] ()
              {
                  Rig rig;
                  auto block = listed (rig, 4);
                  auto r     = subscribable (block);
                  r.requestSubscribe (true, 2.0);
                  rig.tick (2.0);
                  r.subscription ()->answered (200, {}, "s1");
                  r.canSubscribe = false;
                  rig.props.deviceInfo.matchSubscriptions (block, 3.0);
                  rig.tick (3.0);
                  const auto sent = sentOfType (rig, CiType::peSubscriptionInquiry);
                  expectEquals ((int) sent.size (), 2);
                  expect (rig.props.deviceInfo.subscriptions ().empty ());
              });

        test ("the app's MUID is stable, valid and not the broadcast MUID",
              [&] ()
              {
                  expectEquals (appMuid (), appMuid ());
                  expect (appMuid () >= 1 && appMuid () < 0x0FFFFF00);
              });
    }
};

static Test_CiInitiator test_CiInitiator;
