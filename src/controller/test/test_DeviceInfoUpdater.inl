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

#include "midi/capture/ingest.h"
#include "midi/ci/discovery.h"
#include "midi/ci/profile.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex7.h"

class Test_DeviceInfoUpdater : public TestSuite
{
public:
    Test_DeviceInfoUpdater ()
    : TestSuite ("DeviceInfoUpdater", "controller")
    {
    }

    static constexpr int mine = 1;

    struct Rig
    {
        scope::CaptureLog log;
        scope::Ingest ingest { log };
        MidiEndpointProperties props { juce::ump::EndpointId {} };
        DeviceInfoUpdater updater { props.deviceInfo, mine };

        void receive (scope::Packet p, int endpoint = mine)
        {
            p.endpointIndex = endpoint;
            p.direction     = scope::Direction::rx;
            ingest.receive (p);
        }
        template <typename Packets> void receiveAll (const Packets& packets, int endpoint = mine)
        {
            for (const auto& p : packets)
                receive (p, endpoint);
        }
    };

    void runTest () override
    {
        using namespace scope;

        test ("an Endpoint Info notification fills in the endpoint fields",
              [&] ()
              {
                  Rig rig;
                  rig.props.deviceInfo.markQueried (1.0);
                  rig.receive (EndpointInfoNotification (1, 1, true, 3, true, false, true, false));
                  rig.updater.update (rig.log);

                  auto& info = rig.props.deviceInfo;
                  expect (info.hasEndpointInfo.get ());
                  expectEquals (info.umpVersionMajor.get (), 1);
                  expectEquals (info.umpVersionMinor.get (), 1);
                  expect (info.staticFunctionBlocks.get ());
                  expectEquals (info.numFunctionBlocks.get (), 3);
                  expect (info.midi2Protocol.get ());
                  expect (!info.midi1Protocol.get ());
                  expect (info.rxJrTimestamp.get ());
                  expect (!info.txJrTimestamp.get ());
                  expect (!info.awaiting.get ());
              });

        test ("a Device Identity notification fills in the identity",
              [&] ()
              {
                  Rig rig;
                  rig.receive (DeviceIdentityNotification (MidiByte (0x00), MidiByte (0x21), MidiByte (0x09),
                                                           MidiWord (0x1234 & 0x3FFF), MidiWord (0x0155),
                                                           MidiByte (1), MidiByte (2), MidiByte (3), MidiByte (4)));
                  rig.updater.update (rig.log);

                  auto& info = rig.props.deviceInfo;
                  expect (info.hasDeviceIdentity.get ());
                  expectEquals (info.manufacturerId.get (), 0x002109);
                  expectEquals (info.deviceFamily.get (), 0x1234 & 0x3FFF);
                  expectEquals (info.modelNumber.get (), 0x0155);
                  expectEquals (info.softwareRevision.get (), 0x01020304);
              });

        test ("Function Block info and names are joined by block number",
              [&] ()
              {
                  Rig rig;
                  rig.receive (FunctionBlockInfoNotification (true, 1, 2, 0, 3, 4, 2, 16, 8));
                  rig.receiveAll (makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 1, "Pads"));
                  rig.updater.update (rig.log);

                  auto block = rig.props.deviceInfo.findFunctionBlock (1);
                  expect (block.has_value ());
                  expect (block->hasInfo.get ());
                  expect (block->active.get ());
                  expectEquals (block->direction.get (), 3);
                  expectEquals (block->firstGroup.get (), 4);
                  expectEquals (block->numGroups.get (), 2);
                  expectEquals (block->maxSysex8Streams.get (), 8);
                  expectEquals (block->name.get (), juce::String ("Pads"));
                  expectEquals ((int) rig.props.deviceInfo.functionBlocks ().size (), 1);
              });

        test ("a name that arrives before its block's info does not lose either",
              [&] ()
              {
                  Rig rig;
                  rig.receiveAll (makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 0, "Keys"));
                  rig.updater.update (rig.log);
                  expect (!rig.props.deviceInfo.findFunctionBlock (0)->hasInfo.get ());

                  rig.receive (FunctionBlockInfoNotification (false, 0, 0, 0, 1, 0, 1, 0, 0));
                  rig.updater.update (rig.log);
                  auto block = rig.props.deviceInfo.findFunctionBlock (0);
                  expect (block->hasInfo.get ());
                  expect (!block->active.get ());
                  expectEquals (block->name.get (), juce::String ("Keys"));
              });

        test ("endpoint name and product instance ID text messages are recorded",
              [&] ()
              {
                  Rig rig;
                  rig.receiveAll (makeStreamTextPackets (StreamStatus::endpointNameNotification, 0,
                                                         "A name that needs more than one packet to send"));
                  rig.receiveAll (makeStreamTextPackets (StreamStatus::productInstanceId, 0, "SN-0042"));
                  rig.updater.update (rig.log);

                  expectEquals (rig.props.deviceInfo.name.get (),
                                juce::String ("A name that needs more than one packet to send"));
                  expectEquals (rig.props.deviceInfo.productInstanceId.get (), juce::String ("SN-0042"));
              });

        test ("records of other endpoints and our own sends are ignored",
              [&] ()
              {
                  Rig rig;
                  rig.receive (EndpointInfoNotification (1, 0, false, 1, true, true, false, false), mine + 1);
                  Packet sent { EndpointInfoNotification (1, 0, false, 1, true, true, false, false) };
                  sent.endpointIndex = mine;
                  rig.ingest.transmit (sent);
                  rig.updater.update (rig.log);
                  expect (!rig.props.deviceInfo.hasEndpointInfo.get ());
              });

        test ("a record is applied once: later updates only look at what is new, and a clear does not undo it",
              [&] ()
              {
                  Rig rig;
                  rig.receive (EndpointInfoNotification (1, 0, false, 1, true, true, false, false));
                  rig.updater.update (rig.log);
                  rig.props.deviceInfo.numFunctionBlocks = 9;
                  rig.updater.update (rig.log);
                  expectEquals (rig.props.deviceInfo.numFunctionBlocks.get (), 9);

                  rig.ingest.clear ();
                  rig.updater.update (rig.log);
                  expect (rig.props.deviceInfo.hasEndpointInfo.get ());

                  rig.receive (EndpointInfoNotification (1, 1, false, 2, true, true, false, false));
                  rig.updater.update (rig.log);
                  expectEquals (rig.props.deviceInfo.numFunctionBlocks.get (), 2);
              });

        test ("a Discovery Reply fills in the block that has the group it came on",
              [&] ()
              {
                  Rig rig;
                  rig.receive (FunctionBlockInfoNotification (true, 0, 3, 0, 3, 0, 1, 2, 8));
                  rig.receive (FunctionBlockInfoNotification (true, 1, 3, 0, 3, 2, 2, 2, 8));
                  const int categories = CiCategory::profileConfiguration | CiCategory::propertyExchange;
                  rig.receiveAll (makeSysex7Packets (
                      MidiGroup { 4 }, // user group 4 is zero-based group 3: the second block's second group
                      CiDiscoveryReply::make (2, 0x0ABCDEF, 0x0123456, CiDeviceIdentity {}, categories, 512, 0, 1)));
                  rig.updater.update (rig.log);

                  auto first  = rig.props.deviceInfo.findFunctionBlock (0);
                  auto second = rig.props.deviceInfo.findFunctionBlock (1);
                  expect (!first->hasCiReply.get ());
                  expect (second->hasCiReply.get ());
                  expectEquals (second->ciMuid.get (), 0x0ABCDEF);
                  expectEquals (second->ciFormat.get (), 2);
                  expectEquals (second->ciCategories.get (), categories);
                  expectEquals (second->ciMaxSysex.get (), 512);
                  expect (second->supportsProfiles ());
                  expect (second->supportsPropertyExchange ());
                  expectEquals (second->midiCiVersion.get (), 2);
              });

        test ("a Discovery Reply ends that block's wait, whoever the reply was addressed to",
              [&] ()
              {
                  Rig rig;
                  rig.receive (FunctionBlockInfoNotification (true, 0, 3, 0, 3, 0, 1, 2, 8));
                  rig.updater.update (rig.log);
                  auto block        = rig.props.deviceInfo.findFunctionBlock (0);
                  block->ciQueried  = true;
                  block->ciAwaiting = true;
                  rig.receiveAll (makeSysex7Packets (
                      MidiGroup { 1 }, CiDiscoveryReply::make (2, 0x0000001, 0x0FFFF00 & 0x0FFFFFF, CiDeviceIdentity {},
                                                               0, 512, 0, 0)));
                  rig.updater.update (rig.log);
                  expect (!rig.props.deviceInfo.findFunctionBlock (0)->ciAwaiting.get ());
                  expect (rig.props.deviceInfo.findFunctionBlock (0)->hasCiReply.get ());
              });

        test ("a Discovery Reply on a group no block has is ignored",
              [&] ()
              {
                  Rig rig;
                  rig.receive (FunctionBlockInfoNotification (true, 0, 3, 0, 3, 0, 1, 2, 8));
                  rig.receiveAll (makeSysex7Packets (
                      MidiGroup { 9 }, CiDiscoveryReply::make (2, 0x0000001, 0x0000002, CiDeviceIdentity {}, 0, 512)));
                  rig.updater.update (rig.log);
                  expect (!rig.props.deviceInfo.findFunctionBlock (0)->hasCiReply.get ());
              });

        // a block on group 1 (user group 1), to hang profiles on
        auto withBlock = [] (Rig& rig)
        {
            rig.receive (FunctionBlockInfoNotification (true, 0, 3, 0, 3, 0, 1, 2, 8));
            rig.updater.update (rig.log);
        };
        const ProfileId piano { 0x7E, 0x00, 0x01, 0x02, 0x03 };
        const ProfileId drums { 0x7E, 0x04, 0x05, 0x06, 0x07 };
        const ProfileId organ { 0x7E, 0x08, 0x09, 0x0A, 0x0B };

        test ("a Profile Inquiry Reply lists the block's profiles, enabled and not, at the address it came from",
              [&] ()
              {
                  Rig rig;
                  withBlock (rig);
                  auto block         = rig.props.deviceInfo.findFunctionBlock (0);
                  block->profileQueried  = true;
                  block->profileAwaiting = true;

                  const std::array<ProfileId, 1> on { piano };
                  const std::array<ProfileId, 2> off { drums, organ };
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 },
                                                     CiProfileInquiryReply::make (2, 0x42, 0x01, on, off)));
                  rig.updater.update (rig.log);

                  auto after = rig.props.deviceInfo.findFunctionBlock (0);
                  expect (after->hasProfileReply.get ());
                  expect (!after->profileAwaiting.get ());
                  const auto profiles = after->profiles ();
                  expectEquals ((int) profiles.size (), 3);
                  expect (profiles[0].id () == piano && profiles[0].enabled.get ());
                  expect (profiles[1].id () == drums && !profiles[1].enabled.get ());
                  expect (profiles[2].id () == organ && !profiles[2].enabled.get ());
                  // the helper builds messages to the function block (0x7F), which is where the reply says they are
                  expectEquals (profiles[0].address.get (), (int) ProfileInfo::addressFunctionBlock);
              });

        test ("a later Profile Inquiry Reply replaces what was at that address, and leaves other addresses alone",
              [&] ()
              {
                  Rig rig;
                  withBlock (rig);
                  auto block = rig.props.deviceInfo.findFunctionBlock (0);
                  block->profile (organ, 3).enabled = true; // a channel's, learned some other way

                  const std::array<ProfileId, 1> one { piano };
                  const std::array<ProfileId, 1> two { drums };
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileInquiryReply::make (2, 0x42, 1, one, {})));
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileInquiryReply::make (2, 0x42, 1, {}, two)));
                  rig.updater.update (rig.log);

                  const auto profiles = rig.props.deviceInfo.findFunctionBlock (0)->profiles ();
                  expectEquals ((int) profiles.size (), 2); // the channel's organ, and the block's drums
                  expect (profiles[0].id () == organ && profiles[0].address.get () == 3);
                  expect (profiles[1].id () == drums && !profiles[1].enabled.get ());
              });

        test ("a reply whose counts do not fit its length is ignored whole",
              [&] ()
              {
                  Rig rig;
                  withBlock (rig);
                  auto bytes = CiProfileInquiryReply::make (2, 0x42, 1, {}, {});
                  bytes[13]  = 0x7F; // claims 0x3FFF enabled profiles in a message that holds none
                  bytes[14]  = 0x7F;
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, bytes));
                  rig.updater.update (rig.log);
                  auto block = rig.props.deviceInfo.findFunctionBlock (0);
                  expectEquals ((int) block->profiles ().size (), 0);
                  expect (!block->hasProfileReply.get ());

                  // a message that claims one profile too many in its second list
                  const std::array<ProfileId, 1> one { piano };
                  auto shortBytes = CiProfileInquiryReply::make (2, 0x42, 1, one, {});
                  shortBytes[shortBytes.size () - 2] = 1; // the disabled count: one, with no room for it
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, shortBytes));
                  rig.updater.update (rig.log);
                  expectEquals ((int) rig.props.deviceInfo.findFunctionBlock (0)->profiles ().size (), 0);
              });

        test ("profile messages on a block's other groups, or from another MUID, are not its profiles",
              [&] ()
              {
                  Rig rig;
                  // one block on groups 1-2 (zero-based 0-1); its MIDI-CI, and so its profiles, are on group 0
                  rig.receive (FunctionBlockInfoNotification (true, 0, 3, 0, 3, 0, 2, 2, 8));
                  rig.updater.update (rig.log);
                  const std::array<ProfileId, 1> on { piano };
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 2 }, CiProfileInquiryReply::make (2, 0x42, 1, on, {})));
                  rig.updater.update (rig.log);
                  expectEquals ((int) rig.props.deviceInfo.findFunctionBlock (0)->profiles ().size (), 0);

                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileInquiryReply::make (2, 0x42, 1, on, {})));
                  rig.updater.update (rig.log);
                  auto block = rig.props.deviceInfo.findFunctionBlock (0);
                  expectEquals ((int) block->profiles ().size (), 1);

                  // a block that has told us its MUID: only that MUID's messages
                  block->hasCiReply = true;
                  block->ciMuid     = 0x42;
                  const std::array<ProfileId, 1> other { drums };
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileInquiryReply::make (2, 0x99, 1, other, {})));
                  rig.updater.update (rig.log);
                  const auto profiles = rig.props.deviceInfo.findFunctionBlock (0)->profiles ();
                  expectEquals ((int) profiles.size (), 1);
                  expect (profiles.front ().id () == piano);
              });

        test ("a reply keeps the channel count of a profile that stays enabled",
              [&] ()
              {
                  Rig rig;
                  withBlock (rig);
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileEnabled::make (2, 0x42, piano, 4)));
                  rig.updater.update (rig.log);
                  const std::array<ProfileId, 1> on { piano };
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileInquiryReply::make (2, 0x42, 1, on, {})));
                  rig.updater.update (rig.log);
                  expectEquals (rig.props.deviceInfo.findFunctionBlock (0)->profiles ().front ().channels.get (), 4);
              });

        test ("Profile Enabled and Disabled reports set a profile, with its channel count, whoever asked",
              [&] ()
              {
                  Rig rig;
                  withBlock (rig);
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileEnabled::make (2, 0x42, piano, 3)));
                  rig.updater.update (rig.log);
                  auto profile = rig.props.deviceInfo.findFunctionBlock (0)->profiles ().front ();
                  expect (profile.enabled.get ());
                  expectEquals (profile.channels.get (), 3);

                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileDisabled::make (2, 0x42, piano, 0)));
                  rig.updater.update (rig.log);
                  const auto after = rig.props.deviceInfo.findFunctionBlock (0)->profiles ();
                  expectEquals ((int) after.size (), 1);
                  expect (!after.front ().enabled.get ());
              });

        test ("Profile Added and Removed reports add an off profile and drop one",
              [&] ()
              {
                  Rig rig;
                  withBlock (rig);
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileAdded::make (2, 0x42, piano)));
                  rig.updater.update (rig.log);
                  auto profiles = rig.props.deviceInfo.findFunctionBlock (0)->profiles ();
                  expectEquals ((int) profiles.size (), 1);
                  expect (!profiles.front ().enabled.get ());

                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileRemoved::make (2, 0x42, piano)));
                  rig.updater.update (rig.log);
                  expectEquals ((int) rig.props.deviceInfo.findFunctionBlock (0)->profiles ().size (), 0);
              });

        test ("a profile message on a group no block has is ignored",
              [&] ()
              {
                  Rig rig;
                  withBlock (rig);
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 9 }, CiProfileEnabled::make (2, 0x42, piano, 1)));
                  rig.updater.update (rig.log);
                  expectEquals ((int) rig.props.deviceInfo.findFunctionBlock (0)->profiles ().size (), 0);
              });

        test ("a reply clears the stale mark",
              [&] ()
              {
                  Rig rig;
                  rig.props.deviceInfo.hasEndpointInfo = true;
                  rig.props.deviceInfo.markReconnected ();
                  expect (rig.props.deviceInfo.status (1.0) == DeviceInfo::Status::stale);
                  rig.receive (EndpointInfoNotification (1, 0, false, 1, true, true, false, false));
                  rig.updater.update (rig.log);
                  expect (rig.props.deviceInfo.status (1.0) == DeviceInfo::Status::data);
              });
    }
};

static Test_DeviceInfoUpdater test_DeviceInfoUpdater;
