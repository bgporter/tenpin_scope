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
#include "midi/ci/management.h"
#include "midi/ci/profile.h"
#include "midi/ci/propertyExchange.h"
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
        constexpr double late = 1.0 + kNoReplySeconds + 1.0;
        /// Our Get of it went out, and it has not been asked to be read again since.
        const auto isRead = [] (ResourceInfo r) { return r.getRequest ().wentOut (); };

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

        test ("names cut off by missed packets are not taken as the device's",
              [&] ()
              {
                  Rig rig;
                  rig.receiveAll (makeStreamTextPackets (StreamStatus::endpointNameNotification, 0, "Old name"));
                  for (const int status : { StreamStatus::endpointNameNotification, StreamStatus::productInstanceId,
                                            StreamStatus::functionBlockNameNotification })
                  {
                      rig.receive (makeStreamTextPackets (status, 0, "A name that needs more than one packet")[0]);
                      rig.ingest.missed (mine);
                  }
                  rig.updater.update (rig.log);

                  expectEquals (rig.props.deviceInfo.name.get (), juce::String ("Old name"));
                  expectEquals (rig.props.deviceInfo.productInstanceId.get (), juce::String ());
                  expect (!rig.props.deviceInfo.findFunctionBlock (0).has_value ());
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
                  block->discoveryRequest ().sent (1.0);
                  rig.receiveAll (makeSysex7Packets (
                      MidiGroup { 1 }, CiDiscoveryReply::make (2, 0x0000001, 0x0FFFF00 & 0x0FFFFFF, CiDeviceIdentity {},
                                                               0, 512, 0, 0)));
                  rig.updater.update (rig.log);
                  expect (rig.props.deviceInfo.findFunctionBlock (0)->discoveryRequest ().status (1.0) == RequestStatus::answered);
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
                  block->profileRequest ().sent (1.0);

                  const std::array<ProfileId, 1> on { piano };
                  const std::array<ProfileId, 2> off { drums, organ };
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 },
                                                     CiProfileInquiryReply::make (2, 0x42, 0x01, on, off)));
                  rig.updater.update (rig.log);

                  auto after = rig.props.deviceInfo.findFunctionBlock (0);
                  expect (after->hasProfileReply.get ());
                  expect (after->profileRequest ().status (1.0) == RequestStatus::answered);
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

        // a block whose Discovery has been answered, with Property Exchange, ready for PE replies
        auto peBlock = [&] (Rig& rig)
        {
            withBlock (rig);
            auto block         = rig.props.deviceInfo.findFunctionBlock (0);
            block->hasCiReply   = true;
            block->ciMuid       = 0x42;
            block->ciCategories = CiCategory::propertyExchange;
            return *block;
        };
        /// A Get Property Data Reply from the block (group 0, MUID 0x42) as the PeAssembler would make it.
        auto getReply = [&] (Rig& rig, int requestId, std::string_view header, std::string_view body,
                             PeEncoding encoding = PeEncoding::ascii, int muid = 0x42,
                             int destMuid = appMuid ())
        {
            static std::vector<uint8_t> payload;
            payload = PeMessage::make (header, body, encoding);
            PeMessage message { 0, { CiType::peGetPropertyDataReply, 2, 0x7F, muid, destMuid, requestId }, payload };
            message.endpointIndex = mine;
            message.direction     = Direction::rx;
            return rig.updater.apply (message);
        };

        test ("a PE Capabilities Reply records how many requests the block takes at once",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  block.capabilitiesRequest ().sent (1.0);
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiPeCapabilitiesReply::make (2, 0x42, 0x0123456, 4, 1, 0)));
                  rig.updater.update (rig.log);
                  expect (block.hasPeReply.get ());
                  expect (block.capabilitiesRequest ().status (1.0) == RequestStatus::answered);
                  expectEquals (block.peSimultaneous.get (), 4);
              });

        test ("a PE Capabilities Reply from another MUID is not the block's",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiPeCapabilitiesReply::make (2, 0x99, 0x0123456, 4, 1, 0)));
                  rig.updater.update (rig.log);
                  expect (!block.hasPeReply.get ());
              });

        test ("the reply to our Get ResourceList lists the block's resources",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  block.listRequest ().sent (1.0, 5);
                  expect (getReply (rig, 5, R"({"status":200})",
                                    R"([{"resource":"DeviceInfo"},{"resource":"Notes","canGet":false,"canSet":"full"}])"));
                  expect (block.hasResourceList.get ());
                  expect (block.listRequest ().status (1.0) == RequestStatus::answered);
                  const auto resources = block.resources ();
                  expectEquals ((int) resources.size (), 2);
                  expectEquals (resources[0].resource.get (), juce::String ("DeviceInfo"));
                  expect (resources[0].canGet.get ());
                  expectEquals (resources[0].canSet.get (), juce::String ("none"));
                  expect (!resources[1].canGet.get ());
                  expectEquals (resources[1].canSet.get (), juce::String ("full"));
              });

        test ("a ResourceList entry's other properties are kept, with the spec's defaults where it says nothing",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  expect (getReply (rig, 5, R"({"status":200})",
                                    R"([{"resource":"Plain"},
                                        {"resource":"X-Patch","canSubscribe":true,"requireResId":true,
                                         "canPaginate":true,"fcOnGet":true,"fcOnSet":true,
                                         "mediaTypes":["application/json","application/octet-stream"],
                                         "encodings":["ASCII","Mcoded7","zlib+Mcoded7"],
                                         "schema":{"type":"object"},
                                         "columns":[{"property":"name","title":"Name"}]}])"));
                  auto plain = *block.findResource ("Plain");
                  expect (!plain.canSubscribe.get ());
                  expect (!plain.requireResId.get ());
                  expect (!plain.canPaginate.get ());
                  expect (!plain.fcOnGet.get ());
                  expect (!plain.fcOnSet.get ());
                  expectEquals (plain.mediaTypes.get ().joinIntoString ("|"), juce::String ("application/json"));
                  expectEquals (plain.encodings.get ().joinIntoString ("|"), juce::String ("ASCII"));
                  expectEquals (plain.schema.get (), juce::String ());
                  expectEquals (plain.columns.get (), juce::String ());

                  auto patch = *block.findResource ("X-Patch");
                  expect (patch.canSubscribe.get ());
                  expect (patch.requireResId.get ());
                  expect (patch.canPaginate.get ());
                  expect (patch.fcOnGet.get ());
                  expect (patch.fcOnSet.get ());
                  expectEquals (patch.mediaTypes.get ().joinIntoString ("|"),
                                juce::String ("application/json|application/octet-stream"));
                  expectEquals (patch.encodings.get ().joinIntoString ("|"), juce::String ("ASCII|Mcoded7|zlib+Mcoded7"));
                  expectEquals (juce::JSON::parse (patch.schema.get ()).getProperty ("type", {}).toString (),
                                juce::String ("object"));
                  expectEquals (juce::JSON::parse (patch.columns.get ())[0].getProperty ("title", {}).toString (),
                                juce::String ("Name"));
              });

        test ("a ResourceList someone else asked for is recognised by its shape",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  expect (getReply (rig, 77, R"({"status":200})", R"([{"resource":"DeviceInfo"}])"));
                  expect (block.hasResourceList.get ());
                  // anything else we did not ask for names no resource, so it is nobody's
                  expect (!getReply (rig, 78, R"({"status":200})", R"({"manufacturer":"x"})"));
              });

        test ("a later ResourceList drops resources no longer in it and keeps what it has for the rest",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  block.resource ("Old");
                  block.resource ("Kept").text = "data";
                  getReply (rig, 1, R"({"status":200})", R"([{"resource":"Kept"},{"resource":"New"}])");
                  expectEquals ((int) block.resources ().size (), 2);
                  expect (!block.findResource ("Old").has_value ());
                  expectEquals (block.findResource ("Kept")->text.get (), juce::String ("data"));
              });

        // the first of two chunks of a reply to our request, then packets that were not recorded
        auto cutOffReply = [&] (Rig& rig, int requestId, std::string_view data)
        {
            rig.receiveAll (makeSysex7Packets (
                MidiGroup { 1 }, CiPeGetPropertyDataReply::make (2, 0x42, appMuid (), requestId, R"({"status":200})", 2,
                                                                 1, data)));
            rig.ingest.missed (mine);
            rig.updater.update (rig.log);
        };

        test ("a ResourceList reply cut off by missed packets fails the list as an incomplete reply",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  block.listRequest ().sent (1.0, 5);
                  cutOffReply (rig, 5, R"([{"resource":"Device)");
                  expect (!block.hasResourceList.get ());
                  expectEquals (block.listError.get (), juce::String ("Incomplete reply"));
                  expect (block.listRequest ().status (1.0) == RequestStatus::answered);
              });

        test ("a Get whose reply is cut off by missed packets is answered, its value marked incomplete",
              [&] ()
              {
                  Rig rig;
                  auto block    = peBlock (rig);
                  auto resource = block.resource ("DeviceInfo");
                  resource.ask (1.0, 3);
                  cutOffReply (rig, 3, R"({"manufacturer":"Ac)");
                  expect (resource.getRequest ().status (late) == RequestStatus::answered);
                  expect (resource.state (late) == ResourceStatus::data);
                  expect (resource.incomplete.get ());

                  // the rest of it, after the gap
                  rig.receiveAll (makeSysex7Packets (
                      MidiGroup { 1 }, CiPeGetPropertyDataReply::make (2, 0x42, appMuid (), 3, "", 2, 2, R"(me"})")));
                  rig.updater.update (rig.log);
                  expect (resource.incomplete.get ());
                  expectEquals (resource.text.get (), juce::String (R"({"manufacturer":"Ac)"));
              });

        test ("a ResourceList error status is kept as what the device said",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  block.listRequest ().sent (1.0, 5);
                  getReply (rig, 5, R"({"status":403,"message":"Not allowed"})", "");
                  expect (!block.hasResourceList.get ());
                  expectEquals (block.listError.get (), juce::String ("Status 403: Not allowed"));
                  expect (block.propertiesStatus (1.0) == FeatureStatus::data);
              });

        test ("the reply to our Get for a resource is recorded on that resource by its request ID",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  auto a = block.resource ("A");
                  auto b = block.resource ("B");
                  a.ask (1.0, 10);
                  b.ask (1.0, 11);

                  expect (getReply (rig, 11, R"({"status":200,"mutualEncoding":"Mcoded7"})", R"({"x":1})", PeEncoding::mcoded7));
                  expect (b.hasReply.get () && !b.getRequest ().isOut ());
                  expectEquals (b.status.get (), 200);
                  expectEquals (b.encoding.get (), juce::String ("Mcoded7"));
                  expectEquals (b.mediaType.get (), juce::String ("application/json"));
                  expect (b.text.get ().contains ("\"x\": 1"), b.text.get ());
                  expectEquals (b.dataSize.get (), 7);
                  expect (!a.hasReply.get () && a.getRequest ().isOut ());
                  expect (b.state (1.0) == ResourceStatus::data);
              });

        test ("a resource's whole decoded data is kept, even when the text shown of it is cut off",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  auto a = block.resource ("A");
                  a.ask (1.0, 4);
                  // a JSON string longer than the viewer keeps
                  const std::string body = "\"" + std::string (300 * 1024, 'x') + "\"";
                  expect (getReply (rig, 4, R"({"status":200,"mutualEncoding":"zlib+Mcoded7"})", body, PeEncoding::zlibMcoded7));
                  expect (a.truncated.get ());
                  const auto bytes = a.body.get ();
                  expectEquals ((int) bytes.getSize (), (int) body.size ());
                  expect (bytes.toString () == juce::String (body), "the bytes are the data as the device meant it");
              });

        test ("a resource that has not answered has no data",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  expectEquals ((int) block.resource ("A").body.get ().getSize (), 0);
              });

        test ("an error reply to a resource is kept with its status and message",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  auto a = block.resource ("A");
                  a.ask (1.0, 3);
                  getReply (rig, 3, R"({"status":404,"message":"No such resource"})", "");
                  expect (a.state (1.0) == ResourceStatus::error);
                  expectEquals (a.status.get (), 404);
                  expectEquals (a.statusMessage.get (), juce::String ("No such resource"));
              });

        /// A resource whose Set went out with request ID 20 and waits for its reply.
        auto setting = [&] (Rig& rig)
        {
            auto block = peBlock (rig);
            auto r     = block.resource ("X-Patch");
            r.ask (0.5, 19);
            r.getRequest ().answered ();
            r.hasReply = true;
            r.status   = 200;
            r.text     = "old";
            r.requestSet ("{}", false, "ASCII", 1.0);
            r.setSent (1.0, 20);
            return r;
        };
        /// A Set Property Data Reply from the block (group 0, MUID 0x42): a header and no data.
        auto setReply = [&] (Rig& rig, int requestId, std::string_view header, int destMuid = appMuid ())
        {
            static std::vector<uint8_t> payload;
            payload = PeMessage::make (header, std::string_view {});
            PeMessage message { 0, { CiType::peSetPropertyDataReply, 2, 0x7F, 0x42, destMuid, requestId }, payload };
            message.endpointIndex = mine;
            message.direction     = Direction::rx;
            return rig.updater.apply (message);
        };

        test ("a Set the device accepts reads as OK, and the resource is read again; what we had shows until then",
              [&] ()
              {
                  Rig rig;
                  auto r = setting (rig);
                  expect (setReply (rig, 20, R"({"status":200})"));
                  expect (r.setStatus (2.0) == SetStatus::ok);
                  expect (!isRead (r), "so the initiator asks for it again");
                  expectEquals (r.text.get (), juce::String ("old"));

                  // the new value arrives: the Set is done with
                  r.ask (2.0, 21);
                  expect (getReply (rig, 21, R"({"status":200})", R"({"volume":99})"));
                  expect (r.setStatus (2.5) == SetStatus::idle);
                  expect (r.text.get ().contains ("99"));
              });

        test ("a Set the device refuses keeps its status and message",
              [&] ()
              {
                  Rig rig;
                  auto r = setting (rig);
                  expect (setReply (rig, 20, R"({"status":400,"message":"Bad value"})"));
                  expect (r.setStatus (2.0) == SetStatus::rejected);
                  expectEquals (r.setRequest ().failure (), juce::String ("Status 400: Bad value"));
                  expect (isRead (r), "nothing changed, so nothing to read again");
              });

        test ("a Set reply to another initiator, or with another request ID, is not the answer to ours",
              [&] ()
              {
                  Rig rig;
                  auto r = setting (rig);
                  expect (!setReply (rig, 20, R"({"status":200})", appMuid () + 1));
                  expect (!setReply (rig, 21, R"({"status":200})"));
                  expect (r.setStatus (2.0) == SetStatus::waiting);
              });

        test ("a NAK to our Set names its request ID, and the Set reads as rejected with the NAK's text",
              [&] ()
              {
                  Rig rig;
                  auto r = setting (rig);
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 },
                                                     CiNak::make (2, 0x42, appMuid (), CiType::peSetPropertyDataInquiry,
                                                                  0x41, 0, { 21, 0, 0, 0, 0 }, "Not that one")));
                  rig.updater.update (rig.log);
                  expect (r.setStatus (2.0) == SetStatus::waiting, "another request's NAK");

                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 },
                                                     CiNak::make (2, 0x42, appMuid (), CiType::peSetPropertyDataInquiry,
                                                                  0x41, 0, { 20, 0, 0, 0, 0 }, "Read-only now")));
                  rig.updater.update (rig.log);
                  expect (r.setStatus (2.0) == SetStatus::rejected);
                  expectEquals (r.setRequest ().failure (), juce::String ("Read-only now"));
              });

        /// A PE message from the block (group 0, MUID 0x42) of this type: a header and, maybe, data.
        auto peFromBlock = [&] (Rig& rig, int ciType, int requestId, std::string_view header, std::string_view body = {},
                                int muid = 0x42, int destMuid = appMuid ())
        {
            static std::vector<uint8_t> payload;
            payload = PeMessage::make (header, body);
            PeMessage message { 0, { ciType, 2, 0x7F, muid, destMuid, requestId }, payload };
            message.endpointIndex = mine;
            message.direction     = Direction::rx;
            return rig.updater.apply (message);
        };
        /// A JSON resource we have read, whose subscription's start went out with request ID 30.
        auto subscribing = [&] (Rig& rig, std::string_view body = R"({"mode":"single","volume":10})")
        {
            auto block = peBlock (rig);
            auto r     = block.resource ("CurrentMode");
            r.canSubscribe = true;
            r.ask (1.0, 3);
            getReply (rig, 3, R"({"status":200})", body);
            r.requestSubscribe (true, 1.0);
            r.subscription ()->sent (1.0, 30);
            return r;
        };
        /// The same, with the device having accepted the start as "sub1".
        auto subscribed = [&] (Rig& rig, std::string_view body = R"({"mode":"single","volume":10})")
        {
            auto r = subscribing (rig, body);
            peFromBlock (rig, CiType::peSubscriptionReply, 30, R"({"status":200,"subscribeId":"sub1"})");
            return r;
        };
        /// What the device's message at request ID 50 got queued as its reply.
        auto onlyReply = [&] (Rig& rig) -> std::optional<SubscriptionReply>
        {
            const auto replies = rig.updater.takeSubscriptionReplies ();
            expectEquals (static_cast<int> (replies.size ()), 1, "one reply");
            if (replies.size () != 1)
                return std::nullopt;
            expectEquals (replies[0].requestId, 50, "the device's request ID");
            expectEquals (replies[0].muid, 0x42, "to the device");
            expectEquals (replies[0].group, 0, "on the group it came on");
            expectEquals (replies[0].format, 2, "in its message format");
            return replies[0];
        };

        test ("a reply with no status fails its request with \"No status in the reply\" and records the spec problem",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  auto r     = block.resource ("A");
                  r.ask (1.0, 10);
                  expect (getReply (rig, 10, R"({"message":"here you are"})", R"({"x":1})"));
                  expect (r.getRequest ().status (1.5) == RequestStatus::failed);
                  expectEquals (r.getRequest ().failure (), juce::String ("No status in the reply"));
                  expect (r.getRequest ().specProblems ().contains (scope::peNoStatusProblem.cited ()));
                  expect (!r.hasReply.get (), "not read as a success");

                  auto set = setting (rig);
                  expect (setReply (rig, 20, R"({})"));
                  expectEquals (set.setRequest ().failure (), juce::String ("No status in the reply"));
                  expect (set.setRequest ().specProblems ().contains (scope::peNoStatusProblem.cited ()));

                  block.listRequest ().sent (1.0, 5);
                  getReply (rig, 5, R"({})", R"([{"resource":"B"}])");
                  expect (!block.hasResourceList.get ());
                  expectEquals (block.listRequest ().failure (), juce::String ("No status in the reply"));
                  expect (block.listRequest ().specProblems ().contains (scope::peNoStatusProblem.cited ()));
              });

        test ("a status outside the spec's table is read as it is, and noted as a spec problem",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  auto r     = block.resource ("A");
                  r.ask (1.0, 10);
                  expect (getReply (rig, 10, R"({"status":299})", R"({"x":1})"));
                  expectEquals (r.status.get (), 299);
                  expectEquals ((int) r.getRequest ().specProblems ().size (), 1);
              });

        test ("a ResourceList entry's spec problems are recorded on its resource, with the default taken",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  block.listRequest ().sent (1.0, 5);
                  getReply (rig, 5, R"({"status":200})", R"([{"resource":"A","canSet":true},{"resource":"B"}])");
                  auto a = *block.findResource ("A");
                  expectEquals (a.canSet.get (), juce::String ("none"));
                  expectEquals ((int) a.specProblems ().size (), 1, a.specProblems ().joinIntoString (" / "));
                  expect (block.findResource ("B")->specProblems ().isEmpty ());
              });

        test ("the device accepting our start turns the subscription on under the ID it gives; nothing is queued",
              [&] ()
              {
                  Rig rig;
                  auto r = subscribing (rig);
                  expect (peFromBlock (rig, CiType::peSubscriptionReply, 30, R"({"status":200,"subscribeId":"sub1"})"));
                  expect (r.isSubscribed ());
                  expectEquals (r.subscription ()->subscribeId.get (), juce::String ("sub1"));
                  expect (r.subscription ()->status (2.0) == SwitchStatus::idle);
                  expect (rig.updater.takeSubscriptionReplies ().empty (), "a reply is not answered");
              });

        test ("a start the device accepts without a subscribeId is a spec problem; the same problem is noted once",
              [&] ()
              {
                  Rig rig;
                  auto r = subscribing (rig);
                  expect (peFromBlock (rig, CiType::peSubscriptionReply, 30, R"({"status":200})"));
                  auto request = r.subscription ()->subscribeRequest ();
                  expect (request.specProblems () == juce::StringArray { scope::peNoSubscribeId.cited () });

                  request.noteSpecProblems ({ scope::peNoSubscribeId.cited (), "another" });
                  expectEquals ((int) request.specProblems ().size (), 2);
              });

        test ("a refused start says why; a reply to someone else or to another request is not the answer to ours",
              [&] ()
              {
                  Rig rig;
                  auto r = subscribing (rig);
                  expect (!peFromBlock (rig, CiType::peSubscriptionReply, 30, R"({"status":200,"subscribeId":"x"})", {},
                                        0x42, appMuid () + 1));
                  expect (!peFromBlock (rig, CiType::peSubscriptionReply, 31, R"({"status":200,"subscribeId":"x"})"));
                  expect (!peFromBlock (rig, CiType::peSubscriptionReply, 30, R"({"status":200,"subscribeId":"x"})", {},
                                        0x99));
                  expect (r.subscription ()->status (2.0) == SwitchStatus::waiting);

                  expect (peFromBlock (rig, CiType::peSubscriptionReply, 30, R"({"status":405,"message":"Busy"})"));
                  expect (r.subscription ()->status (2.0) == SwitchStatus::rejected);
                  expectEquals (r.subscription ()->subscribeRequest ().failure (), juce::String ("Status 405: Busy"));
                  expect (!r.isSubscribed ());
              });

        test ("a start the device accepts after we stopped waiting still turns the subscription on",
              [&] ()
              {
                  Rig rig;
                  auto r = subscribing (rig);
                  rig.props.deviceInfo.recordTimeouts (1.0 + kNoReplySeconds + 1.0);
                  expect (r.subscription ()->status (10.0) == SwitchStatus::noReply);
                  expect (peFromBlock (rig, CiType::peSubscriptionReply, 30, R"({"status":200,"subscribeId":"sub1"})"));
                  expect (r.isSubscribed (), "otherwise the device keeps a subscription we cannot end");
                  expect (r.subscription ()->status (10.0) == SwitchStatus::idle);
              });

        test ("the device accepting our end turns the subscription off",
              [&] ()
              {
                  Rig rig;
                  auto r = subscribed (rig);
                  r.requestSubscribe (false, 2.0);
                  r.subscription ()->sent (2.0, 31);
                  expect (peFromBlock (rig, CiType::peSubscriptionReply, 31, R"({"status":200})"));
                  expect (!r.isSubscribed ());
                  expect (!r.subscription ()->endedByDevice.get (), "we ended it");
              });

        test ("a NAK to our start names its request ID, and the start reads as rejected with the NAK's text",
              [&] ()
              {
                  Rig rig;
                  auto r = subscribing (rig);
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 },
                                                     CiNak::make (2, 0x42, appMuid (), CiType::peSubscriptionInquiry,
                                                                  0x41, 0, { 30, 0, 0, 0, 0 }, "No more subscriptions")));
                  rig.updater.update (rig.log);
                  expect (r.subscription ()->status (2.0) == SwitchStatus::rejected);
                  expectEquals (r.subscription ()->subscribeRequest ().failure (), juce::String ("No more subscriptions"));
              });

        test ("a full update replaces the stored data and its text, and is answered 200",
              [&] ()
              {
                  Rig rig;
                  auto r = subscribed (rig);
                  expect (peFromBlock (rig, CiType::peSubscriptionInquiry, 50, R"({"command":"full","subscribeId":"sub1"})",
                                       R"({"mode":"multi","volume":3})"));
                  expect (r.text.get ().contains ("multi"), r.text.get ());
                  const auto body = r.body.get ();
                  expectEquals (body.toString (), juce::String (R"({"mode":"multi","volume":3})"));
                  expect (isRead (r), "nothing to read again");
                  const auto reply = onlyReply (rig);
                  if (!reply)
                      return;
                  expectEquals (reply->status, 200);
                  expectEquals (reply->subscribeId, juce::String ("sub1"));
              });

        test ("a full update cut off on the way does not replace the value: answered 200, the resource is read again",
              [&] ()
              {
                  Rig rig;
                  auto r = subscribed (rig);
                  static std::vector<uint8_t> payload;
                  payload = PeMessage::make (R"({"command":"full","subscribeId":"sub1"})", R"({"mode":"mu)");
                  PeMessage message { 0, { CiType::peSubscriptionInquiry, 2, 0x7F, 0x42, appMuid (), 50 }, payload };
                  message.endpointIndex = mine;
                  message.direction     = Direction::rx;
                  message.incomplete    = true;
                  expect (rig.updater.apply (message));
                  expectEquals (r.body.get ().toString (), juce::String (R"({"mode":"single","volume":10})"));
                  expect (!r.incomplete.get ());
                  expect (!isRead (r), "so the initiator asks for it again");
                  const auto reply = onlyReply (rig);
                  expect (reply && reply->status == 200);
              });

        test ("a partial update changes what its pointers name, and is answered 200",
              [&] ()
              {
                  Rig rig;
                  auto r = subscribed (rig);
                  expect (peFromBlock (rig, CiType::peSubscriptionInquiry, 50,
                                       R"({"command":"partial","subscribeId":"sub1"})", R"({"/volume":70})"));
                  const auto value = juce::JSON::parse (r.body.get ().toString ());
                  expectEquals (static_cast<int> (value.getProperty ("volume", {})), 70);
                  expectEquals (value.getProperty ("mode", {}).toString (), juce::String ("single"));
                  expect (r.text.get ().contains ("70"), r.text.get ());
                  expectEquals (r.dataSize.get (), static_cast<int> (r.body.get ().getSize ()));
                  expect (isRead (r), "nothing to read again");
                  const auto reply = onlyReply (rig);
                  expect (reply && reply->status == 200);
              });

        test ("a partial update that cannot be applied is still answered 200, and the resource is read again",
              [&] ()
              {
                  Rig rig;
                  auto r = subscribed (rig);
                  expect (peFromBlock (rig, CiType::peSubscriptionInquiry, 50,
                                       R"({"command":"partial","subscribeId":"sub1"})", R"({"/nope":1})"));
                  expect (!isRead (r), "a pointer that leads nowhere");
                  expect (r.text.get ().contains ("single"), "what we had stays until it is read");
                  const auto reply = onlyReply (rig);
                  expect (reply && reply->status == 200);

                  Rig other;
                  auto text = subscribed (other, "not JSON");
                  peFromBlock (other, CiType::peSubscriptionInquiry, 50, R"({"command":"partial","subscribeId":"sub1"})",
                               R"({"/a":1})");
                  expect (!isRead (text), "data that is not JSON");
              });

        test ("notify is answered 200 and the resource is read again",
              [&] ()
              {
                  Rig rig;
                  auto r = subscribed (rig);
                  expect (peFromBlock (rig, CiType::peSubscriptionInquiry, 50, R"({"command":"notify","subscribeId":"sub1"})"));
                  expect (!isRead (r));
                  const auto reply = onlyReply (rig);
                  expect (reply && reply->status == 200);
              });

        test ("the device's end is answered 200 and turns the subscription off, saying the device ended it",
              [&] ()
              {
                  Rig rig;
                  auto r = subscribed (rig);
                  expect (peFromBlock (rig, CiType::peSubscriptionInquiry, 50,
                                       R"({"command":"end","subscribeId":"sub1","endedBy":"responder"})"));
                  expect (!r.isSubscribed ());
                  expect (r.subscription ()->endedByDevice.get ());
                  const auto reply = onlyReply (rig);
                  expect (reply && reply->status == 200);
              });

        test ("a new ResourceList squares the block's subscriptions with it: one whose resource is gone is ended",
              [&] ()
              {
                  Rig rig;
                  auto r     = subscribed (rig);
                  auto block = *rig.props.deviceInfo.findFunctionBlock (0);
                  block.listRequest ().sent (1.0, 7);
                  expect (getReply (rig, 7, R"({"status":200})", R"([{"resource":"DeviceInfo"}])"));
                  auto sub = rig.props.deviceInfo.findSubscription (0x42, "CurrentMode");
                  expect (sub.has_value () && sub->subscribeRequest ().isPending () && !sub->isStart (), "an end to send");
              });

        /// A block whose ResourceList has X-Program (needs a resId, subscribable) and X-ProgramList, the list read
        /// with request ID 3 and answered with this body.
        auto programList = [&] (Rig& rig, std::string_view body)
        {
            auto block = peBlock (rig);
            getReply (rig, 1, R"({"status":200})",
                      R"([{"resource":"X-ProgramList"},{"resource":"X-Other"},
                          {"resource":"X-Program","requireResId":true,"canSubscribe":true,"canSet":"partial"}])");
            auto list = *block.findResource ("X-ProgramList");
            list.ask (1.0, 3);
            getReply (rig, 3, R"({"status":200})", body);
            return *block.findResource ("X-Program");
        };
        auto idsOf = [] (ResourceInfo r)
        {
            juce::StringArray ids;
            for (auto& child : r.resIds ())
                ids.add (child.resId.get () + (child.title.get ().isEmpty () ? "" : "=" + child.title.get ()));
            return ids.joinIntoString (",");
        };

        test ("links in a reply, link or links, at any depth, give the resource they name its resIds, with their titles",
              [&] ()
              {
                  Rig rig;
                  auto programs = programList (rig, R"([
                      {"title":"One","link":[{"resource":"X-Program","resId":"p01","title":"Warm Pad"}]},
                      {"title":"Two","links":[{"resource":"X-Program","resId":"p02"},
                                              {"resource":"X-Other","resId":"o1"},
                                              {"resource":"X-Missing","resId":"m1"},
                                              {"resource":"X-Program"}]},
                      {"deep":{"more":[{"link":{"resource":"X-Program","resId":"p03","title":"Deep"}}]}},
                      {"link":[{"resource":"X-Program","resId":"p01","title":"Again"}]}
                  ])");
                  expectEquals (idsOf (programs), juce::String ("p01=Warm Pad,p02,p03=Deep"));
                  auto block = *programs.block ();
                  expect (block.findResource ("X-Other")->resIds ().empty (), "only a resource that needs a resId gets them");
                  expect (!block.findResource ("X-Missing").has_value ());
                  expect (!isRead (*programs.findResId ("p01")), "nothing is read because it was found");
              });

        test ("a resId's own reply, and its subscription's updates, land on it alone",
              [&] ()
              {
                  Rig rig;
                  auto programs = programList (rig, R"([{"link":[{"resource":"X-Program","resId":"p01"}]},
                                                        {"link":[{"resource":"X-Program","resId":"p02"}]}])");
                  auto p01 = *programs.findResId ("p01");
                  auto p02 = *programs.findResId ("p02");
                  p01.ask (2.0, 20);
                  p02.ask (2.0, 21);
                  expect (getReply (rig, 21, R"({"status":404,"message":"No such program"})", ""));
                  expect (getReply (rig, 20, R"({"status":200})", R"({"name":"A","volume":1})"));
                  expect (p01.state (3.0) == ResourceStatus::data);
                  expect (p02.state (3.0) == ResourceStatus::error);
                  expectEquals (p02.statusMessage.get (), juce::String ("No such program"));
                  expect (!programs.hasReply.get ());

                  p01.requestSubscribe (true, 3.0);
                  p01.subscription ()->sent (3.0, 30);
                  expect (peFromBlock (rig, CiType::peSubscriptionReply, 30, R"({"status":200,"subscribeId":"sub1"})"));
                  expect (p01.isSubscribed ());
                  expect (peFromBlock (rig, CiType::peSubscriptionInquiry, 50,
                                       R"({"command":"partial","subscribeId":"sub1"})", R"({"/volume":99})"));
                  expectEquals (static_cast<int> (juce::JSON::parse (p01.body.get ().toString ()).getProperty ("volume", {})), 99);
                  expect (!p02.hasReply.get () || p02.status.get () == 404);
              });

        test ("a Refresh rebuilds linked resIds from the data read again, keeping typed and subscribed ones",
              [&] ()
              {
                  Rig rig;
                  auto programs = programList (rig, R"([{"link":[{"resource":"X-Program","resId":"p01"}]},
                                                        {"link":[{"resource":"X-Program","resId":"p02"}]}])");
                  programs.addTypedResId ("mine");
                  auto p02 = *programs.findResId ("p02");
                  p02.requestSubscribe (true, 3.0);
                  p02.subscription ()->sent (3.0, 30);
                  peFromBlock (rig, CiType::peSubscriptionReply, 30, R"({"status":200,"subscribeId":"sub1"})");

                  rig.props.deviceInfo.forgetWhatWeKnow ();
                  auto again = programList (rig, R"([{"link":[{"resource":"X-Program","resId":"p09"}]}])");
                  expectEquals (idsOf (again), juce::String ("p09,p02,mine"));
                  expect (again.findResId ("p02")->isSubscribed ());
                  expect (rig.props.deviceInfo.findSubscription (0x42, "X-Program", "p02")->subscribeRequest ().status (10.0) == RequestStatus::answered,
                          "nothing sent");
              });

        /// A JSON list of \c count programs from number \c first (1-based), each a title and a link to its X-Program resId.
        auto programEntries = [] (int first, int count)
        {
            juce::StringArray entries;
            for (int i = first; i < first + count; ++i)
            {
                const auto id = juce::String::formatted ("p%03d", i);
                entries.add (R"({"title":"T)" + juce::String (i) + R"(","link":{"resource":"X-Program","resId":")" + id
                             + R"("}})");
            }
            return ("[" + entries.joinIntoString (",") + "]").toStdString ();
        };
        /// A block with X-ProgramList (read in pages, subscribable, settable) and X-Program (needs a resId).
        auto pagedBlock = [&] (Rig& rig)
        {
            auto block = peBlock (rig);
            getReply (rig, 1, R"({"status":200})",
                      R"([{"resource":"X-ProgramList","canPaginate":true,"canSubscribe":true,"canSet":"partial"},
                          {"resource":"X-Program","requireResId":true}])");
            return block;
        };
        /// Sends the list's next Get (as the initiator would, with request ID 3) and answers it.
        auto readPage = [&] (Rig& rig, std::string_view header, const std::string& body)
        {
            auto list = *rig.props.deviceInfo.findFunctionBlock (0)->findResource ("X-ProgramList");
            list.ask (1.0, 3);
            expect (getReply (rig, 3, header, body));
            return list;
        };
        /// Titles of the stored list's entries, joined: "T1..T50" shows the first and last.
        auto titleSpan = [] (ResourceInfo& list)
        {
            const auto value = juce::JSON::parse (list.body.get ().toString ());
            if (!value.isArray () || value.size () == 0)
                return juce::String ("not a list");
            return value[0].getProperty ("title", {}).toString () + ".."
                   + value[value.size () - 1].getProperty ("title", {}).toString () + " (" + juce::String (value.size ()) + ")";
        };

        test ("pages of a list are joined in order: the first replaces what was read, each later one adds to it",
              [&] ()
              {
                  Rig rig;
                  auto block = pagedBlock (rig);
                  auto list  = readPage (rig, R"({"status":200,"totalCount":128})", programEntries (1, 50));
                  expectEquals (titleSpan (list), juce::String ("T1..T50 (50)"));
                  expect (list.isPartlyRead ());
                  expectEquals (list.totalCount.get (), 128);
                  expectEquals ((int) block.findResource ("X-Program")->resIds ().size (), 50);
                  expect (list.text.get ().contains ("T50"), "the viewer shows it");

                  list.requestReadMore ();
                  readPage (rig, R"({"status":200,"totalCount":128})", programEntries (51, 50));
                  expectEquals (titleSpan (list), juce::String ("T1..T100 (100)"));
                  expectEquals ((int) block.findResource ("X-Program")->resIds ().size (), 100, "links of the new page");
                  expectEquals (list.dataSize.get (), (int) list.body.get ().getSize ());
                  expect (list.text.get ().contains ("T100"));

                  list.requestReadMore ();
                  readPage (rig, R"({"status":200,"totalCount":128})", programEntries (101, 28));
                  expectEquals (titleSpan (list), juce::String ("T1..T128 (128)"));
                  expect (!list.isPartlyRead ());
                  expectEquals ((int) block.findResource ("X-Program")->resIds ().size (), 128);

                  list.readAgain ();
                  readPage (rig, R"({"status":200,"totalCount":128})", programEntries (1, 128));
                  expectEquals (titleSpan (list), juce::String ("T1..T128 (128)"), "a re-read replaces, it does not add");
              });

        test ("without a totalCount the list is read until a page comes back short",
              [&] ()
              {
                  Rig rig;
                  pagedBlock (rig);
                  auto list = readPage (rig, R"({"status":200})", programEntries (1, 50));
                  expect (list.isPartlyRead ());
                  expectEquals (list.totalCount.get (), -1);
                  list.requestReadMore ();
                  readPage (rig, R"({"status":200})", programEntries (51, 10));
                  expect (!list.isPartlyRead ());
                  expectEquals (titleSpan (list), juce::String ("T1..T60 (60)"));
              });

        test ("a later page that fails keeps what was read and says why; Read more asks for it again",
              [&] ()
              {
                  Rig rig;
                  pagedBlock (rig);
                  auto list = readPage (rig, R"({"status":200,"totalCount":128})", programEntries (1, 50));
                  list.requestReadMore ();
                  readPage (rig, R"({"status":500,"message":"Busy"})", "");
                  expectEquals (titleSpan (list), juce::String ("T1..T50 (50)"));
                  expect (list.state (5.0) == ResourceStatus::data);
                  expectEquals (list.status.get (), 200);
                  expectEquals (list.pageError.get (), juce::String ("Status 500: Busy"));
                  expect (list.requestReadMore ());
                  expectEquals (list.pageToRead ()->offset, 50);

                  // one whose chunks stopped coming
                  static std::vector<uint8_t> payload;
                  const auto body = programEntries (51, 50);
                  payload         = PeMessage::make (R"({"status":200,"totalCount":128})", body);
                  PeMessage message { 0, { CiType::peGetPropertyDataReply, 2, 0x7F, 0x42, appMuid (), 3 }, payload };
                  message.endpointIndex = mine;
                  message.direction     = Direction::rx;
                  message.incomplete    = true;
                  list.ask (2.0, 3);
                  rig.updater.apply (message);
                  expectEquals (titleSpan (list), juce::String ("T1..T50 (50)"));
                  expect (list.pageError.get ().isNotEmpty ());
                  expect (list.requestReadMore ());
              });

        test ("a reply that is not a list, or that is the whole list, is kept whole and the list is read whole from then on",
              [&] ()
              {
                  Rig rig;
                  pagedBlock (rig);
                  auto list = readPage (rig, R"({"status":200})", R"({"not":"a list"})");
                  expect (list.readWhole.get ());
                  expect (!list.isPartlyRead ());
                  expect (list.text.get ().contains ("a list"));
                  expect (!list.pageToRead ().has_value ());

                  Rig other;
                  pagedBlock (other);
                  auto ignores = readPage (other, R"({"status":200,"totalCount":128})", programEntries (1, 50));
                  ignores.requestReadMore ();
                  readPage (other, R"({"status":200})", programEntries (1, 128));
                  expect (ignores.readWhole.get (), "more than it asked for: the offset was ignored");
                  expectEquals (titleSpan (ignores), juce::String ("T1..T128 (128)"));
                  expect (!ignores.isPartlyRead ());
              });

        test ("a later page that starts the list over (the device ignored the offset) is not added: the list is read whole",
              [&] ()
              {
                  Rig rig;
                  pagedBlock (rig);
                  auto list = readPage (rig, R"({"status":200})", programEntries (1, 50));
                  list.requestReadMore ();
                  readPage (rig, R"({"status":200})", programEntries (1, 50));
                  expectEquals (titleSpan (list), juce::String ("T1..T50 (50)"), "no entry twice");
                  expect (list.readWhole.get ());
                  expect (!list.isPartlyRead ());
                  expect (!isRead (list), "read again, whole");
                  expect (!list.pageToRead ().has_value ());
              });

        test ("a read again that fails, or a full update that is not a list, leaves no count of pages behind",
              [&] ()
              {
                  Rig rig;
                  pagedBlock (rig);
                  auto list = readPage (rig, R"({"status":200,"totalCount":128})", programEntries (1, 50));
                  list.readAgain ();
                  readPage (rig, R"({"status":404,"message":"Gone"})", "");
                  expect (list.state (5.0) == ResourceStatus::error, "as any read that fails");
                  expect (!list.paged.get ());
                  expect (!list.isPartlyRead ());
                  expectEquals (list.pageToRead ()->limit, 50, "the first page next time");

                  Rig other;
                  pagedBlock (other);
                  auto subscribedList = readPage (other, R"({"status":200,"totalCount":128})", programEntries (1, 50));
                  subscribedList.requestSubscribe (true, 1.0);
                  subscribedList.subscription ()->sent (1.0, 30);
                  peFromBlock (other, CiType::peSubscriptionReply, 30, R"({"status":200,"subscribeId":"sub1"})");
                  peFromBlock (other, CiType::peSubscriptionInquiry, 50, R"({"command":"full","subscribeId":"sub1"})",
                               R"({"not":"a list"})");
                  expect (!subscribedList.paged.get ());
                  expect (!subscribedList.isPartlyRead ());
                  other.updater.takeSubscriptionReplies ();
              });

        test ("a full update makes the list all read; a partial one past the entries read is read again to the same extent",
              [&] ()
              {
                  Rig rig;
                  pagedBlock (rig);
                  auto list = readPage (rig, R"({"status":200,"totalCount":128})", programEntries (1, 50));
                  list.requestSubscribe (true, 1.0);
                  list.subscription ()->sent (1.0, 30);
                  peFromBlock (rig, CiType::peSubscriptionReply, 30, R"({"status":200,"subscribeId":"sub1"})");

                  peFromBlock (rig, CiType::peSubscriptionInquiry, 50, R"({"command":"partial","subscribeId":"sub1"})",
                               R"({"/3/title":"Changed"})");
                  expect (isRead (list), "within what was read: applied");
                  expect (list.text.get ().contains ("Changed"));

                  peFromBlock (rig, CiType::peSubscriptionInquiry, 51, R"({"command":"partial","subscribeId":"sub1"})",
                               R"({"/70/title":"Later"})");
                  expect (!isRead (list), "past what was read: read again");
                  expectEquals (list.pageToRead ()->limit, 50);

                  list.ask (2.0, 4);
                  list.getRequest ().answered ();
                  peFromBlock (rig, CiType::peSubscriptionInquiry, 52, R"({"command":"full","subscribeId":"sub1"})",
                               programEntries (1, 60));
                  expect (!list.isPartlyRead ());
                  expectEquals (list.entriesRead.get (), 60);
                  expectEquals (titleSpan (list), juce::String ("T1..T60 (60)"));
                  rig.updater.takeSubscriptionReplies ();
              });

        test ("a notify or an accepted Set reads a list read to 100 entries again in one Get of 100",
              [&] ()
              {
                  Rig rig;
                  pagedBlock (rig);
                  auto list = readPage (rig, R"({"status":200,"totalCount":128})", programEntries (1, 50));
                  list.requestReadMore ();
                  readPage (rig, R"({"status":200,"totalCount":128})", programEntries (51, 50));

                  list.requestSet (R"({"/0/title":"x"})", true, "ASCII", 2.0);
                  list.setSent (2.0, 20);
                  setReply (rig, 20, R"({"status":200})");
                  expect (!isRead (list));
                  expectEquals (list.pageToRead ()->offset, 0);
                  expectEquals (list.pageToRead ()->limit, 100);

                  readPage (rig, R"({"status":200,"totalCount":128})", programEntries (1, 100));
                  list.requestSubscribe (true, 3.0);
                  list.subscription ()->sent (3.0, 30);
                  peFromBlock (rig, CiType::peSubscriptionReply, 30, R"({"status":200,"subscribeId":"sub1"})");
                  list.requestReadMore ();
                  peFromBlock (rig, CiType::peSubscriptionInquiry, 50, R"({"command":"notify","subscribeId":"sub1"})");
                  expectEquals (list.pageToRead ()->limit, 100, "the notify's read again wins over Read more");
                  expectEquals (list.pageToRead ()->offset, 0);
              });

        test ("a Subscription message with an ID we do not know is answered with an error",
              [&] ()
              {
                  Rig rig;
                  auto r = subscribed (rig);
                  peFromBlock (rig, CiType::peSubscriptionInquiry, 50, R"({"command":"full","subscribeId":"other"})", "1");
                  expect (r.text.get ().contains ("single"), "nothing changed");
                  const auto reply = onlyReply (rig);
                  if (!reply)
                      return;
                  expectEquals (reply->status, 400);
                  expectEquals (reply->subscribeId, juce::String ("other"));
              });

        test ("a Subscription message to another initiator is not ours to answer",
              [&] ()
              {
                  Rig rig;
                  subscribed (rig);
                  expect (!peFromBlock (rig, CiType::peSubscriptionInquiry, 50, R"({"command":"notify","subscribeId":"sub1"})",
                                        {}, 0x42, appMuid () + 1));
                  expect (rig.updater.takeSubscriptionReplies ().empty ());
              });

        test ("a Subscription message is answered even while the device's blocks are being read again",
              [&] ()
              {
                  Rig rig;
                  subscribed (rig);
                  rig.props.deviceInfo.forgetWhatWeKnow ();
                  peFromBlock (rig, CiType::peSubscriptionInquiry, 50, R"({"command":"notify","subscribeId":"sub1"})");
                  const auto reply = onlyReply (rig);
                  expect (reply && reply->status == 200);
              });

        test ("a reply to another initiator's request with the same request ID is not the answer to ours",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  auto a = block.resource ("A");
                  a.ask (1.0, 3);
                  expect (!getReply (rig, 3, R"({"status":200})", "{}", PeEncoding::ascii, 0x42, appMuid () + 1));
                  expect (a.getRequest ().isOut () && !a.hasReply.get ());
              });

        test ("a PE reply from another MUID or group is not the block's",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  auto a = block.resource ("A");
                  a.ask (1.0, 3);
                  expect (!getReply (rig, 3, R"({"status":200})", "{}", PeEncoding::ascii, 0x99));
                  expect (a.getRequest ().isOut ());
              });

        /// A profile the user switched, as the initiator leaves it once the message is out.
        auto switching = [&] (Rig& rig, bool toOn)
        {
            withBlock (rig);
            auto block = rig.props.deviceInfo.findFunctionBlock (0);
            auto p     = block->profile (piano, ProfileInfo::addressFunctionBlock);
            p.enabled = !toOn;
            p.switchRequest ().ask (1.0, toOn);
            p.switchRequest ().sent (1.0);
            return p;
        };

        test ("the Profile Enabled report is what ends the wait, and only then does the profile read as on",
              [&] ()
              {
                  Rig rig;
                  auto p = switching (rig, true);
                  expect (!p.enabled.get ());
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileEnabled::make (2, 0x42, piano, 1)));
                  rig.updater.update (rig.log);
                  expect (p.enabled.get ());
                  expect (p.switchStatus (2.0) == SwitchStatus::idle);
              });

        test ("a report of the opposite state at the profile's address ends the wait as a rejection",
              [&] ()
              {
                  Rig rig;
                  auto on = switching (rig, true);
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileDisabled::make (2, 0x42, piano, 0)));
                  rig.updater.update (rig.log);
                  expect (on.switchStatus (2.0) == SwitchStatus::rejected);
                  expectEquals (on.switchRequest ().failure (), juce::String ("the device kept it off"));
                  expect (!on.enabled.get ());

                  Rig rig2;
                  auto off = switching (rig2, false);
                  rig2.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileEnabled::make (2, 0x42, piano, 0)));
                  rig2.updater.update (rig2.log);
                  expect (off.switchStatus (2.0) == SwitchStatus::rejected);
                  expectEquals (off.switchRequest ().failure (), juce::String ("the device kept it on"));
                  expect (off.enabled.get ());
              });

        test ("a report for the same profile at another address leaves the wait alone",
              [&] ()
              {
                  Rig rig;
                  auto p = switching (rig, true);
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileDisabled::make (2, 0x42, piano, 1, 3)));
                  rig.updater.update (rig.log);
                  expect (p.switchStatus (2.0) == SwitchStatus::waiting);
              });

        test ("a NAK to Set Profile On to us is recorded on the profile that waits for it, with its text",
              [&] ()
              {
                  Rig rig;
                  auto p = switching (rig, true);
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 },
                                                     CiNak::make (2, 0x42, appMuid (), CiType::profileSetOn, 0x13, 0, {}, "Not now")));
                  rig.updater.update (rig.log);
                  expect (p.switchStatus (2.0) == SwitchStatus::rejected);
                  expectEquals (p.switchRequest ().failure (), juce::String ("Not now"));
                  expect (!p.enabled.get ());
              });

        test ("a NAK is for the profile that has waited longest",
              [&] ()
              {
                  Rig rig;
                  auto first  = switching (rig, true);
                  auto second = rig.props.deviceInfo.findFunctionBlock (0)->profile (drums, ProfileInfo::addressFunctionBlock);
                  second.switchRequest ().ask (2.0, true);
                  second.switchRequest ().sent (2.0); // first waited since 1.0
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 },
                                                     CiNak::make (2, 0x42, appMuid (), CiType::profileSetOn, 0x13, 0, {}, "No")));
                  rig.updater.update (rig.log);
                  expect (first.switchStatus (2.5) == SwitchStatus::rejected);
                  expect (second.switchStatus (2.5) == SwitchStatus::waiting);
              });

        test ("a Profile Replies that arrives during a switch keeps the wait, and ends it if it shows the change",
              [&] ()
              {
                  Rig rig;
                  auto p = switching (rig, true);
                  const std::array<ProfileId, 1> off { piano };
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileInquiryReply::make (2, 0x42, 0x7F, {}, off)));
                  rig.updater.update (rig.log);
                  auto kept = rig.props.deviceInfo.findFunctionBlock (0)->profiles ();
                  expectEquals ((int) kept.size (), 1);
                  expect (kept[0].switchStatus (2.0) == SwitchStatus::waiting); // still off: still waiting for the report

                  const std::array<ProfileId, 1> on { piano };
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileInquiryReply::make (2, 0x42, 0x7F, on, {})));
                  rig.updater.update (rig.log);
                  kept = rig.props.deviceInfo.findFunctionBlock (0)->profiles ();
                  expect (kept[0].enabled.get () && kept[0].switchStatus (2.0) == SwitchStatus::idle);
              });

        test ("a NAK with no text says its status, and one to another message or another initiator is not ours",
              [&] ()
              {
                  Rig rig;
                  auto p = switching (rig, true);
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 },
                                                     CiNak::make (2, 0x42, appMuid (), CiType::profileSetOff, 0x13, 0, {}, "")));
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 },
                                                     CiNak::make (2, 0x42, appMuid () + 1, CiType::profileSetOn, 0x13, 0, {}, "x")));
                  rig.updater.update (rig.log);
                  expect (p.switchStatus (2.0) == SwitchStatus::waiting);

                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 },
                                                     CiNak::make (2, 0x42, appMuid (), CiType::profileSetOn, 0x13, 0, {}, "")));
                  rig.updater.update (rig.log);
                  expectEquals (p.switchRequest ().failure (), juce::String ("Status 19"));
              });

        test ("a NAK goes to a switch still waiting ahead of an older one that timed out",
              [&] ()
              {
                  Rig rig;
                  auto first  = switching (rig, true);
                  auto second = rig.props.deviceInfo.findFunctionBlock (0)->profile (drums, ProfileInfo::addressFunctionBlock);
                  rig.props.deviceInfo.recordTimeouts (late);
                  second.switchRequest ().ask (late, true);
                  second.switchRequest ().sent (late);
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 },
                                                     CiNak::make (2, 0x42, appMuid (), CiType::profileSetOn, 0x13, 0, {}, "No")));
                  rig.updater.update (rig.log);
                  expect (second.switchStatus (late) == SwitchStatus::rejected);
                  expect (first.switchStatus (late) == SwitchStatus::noReply);
              });

        test ("a Profile Inquiry Reply that rebuilds the profiles keeps every switch's request as it was",
              [&] ()
              {
                  Rig rig;
                  auto p        = switching (rig, true);
                  auto refused  = rig.props.deviceInfo.findFunctionBlock (0)->profile (drums, ProfileInfo::addressFunctionBlock);
                  refused.switchRequest ().ask (1.5, true);
                  refused.switchRequest ().sent (1.5);
                  refused.switchRequest ().failed ("Busy");
                  auto unsent = rig.props.deviceInfo.findFunctionBlock (0)->profile (organ, ProfileInfo::addressFunctionBlock);
                  unsent.requestSwitch (false, 1.8);

                  const std::array<ProfileId, 1> on { organ };
                  const std::array<ProfileId, 2> off { piano, drums };
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileInquiryReply::make (2, 0x42, 0x7F, on, off)));
                  rig.updater.update (rig.log);

                  auto block = *rig.props.deviceInfo.findFunctionBlock (0);
                  auto piano2 = block.profile (piano, ProfileInfo::addressFunctionBlock);
                  expect (piano2.switchStatus (2.0) == SwitchStatus::waiting);
                  expectEquals (piano2.switchRequest ().time (), 1.0);
                  expect (piano2.switchRequest ().on ());
                  auto drums2 = block.profile (drums, ProfileInfo::addressFunctionBlock);
                  expect (drums2.switchStatus (2.0) == SwitchStatus::rejected);
                  expectEquals (drums2.switchRequest ().failure (), juce::String ("Busy"));
                  auto organ2 = block.profile (organ, ProfileInfo::addressFunctionBlock);
                  expect (organ2.switchStatus (2.0) == SwitchStatus::pending);
                  expect (!organ2.switchRequest ().on ());
                  expectEquals ((int) block.profiles ().size (), 3);
              });

        test ("a profile switch that read as no reply is answered by a report that comes afterwards",
              [&] ()
              {
                  Rig rig;
                  auto p = switching (rig, true);
                  rig.props.deviceInfo.recordTimeouts (late);
                  expect (p.switchStatus (late) == SwitchStatus::noReply);
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 }, CiProfileEnabled::make (2, 0x42, piano, 1)));
                  rig.updater.update (rig.log);
                  expect (p.enabled.get ());
                  expect (p.switchStatus (late) == SwitchStatus::idle);
              });

        test ("a Discovery Inquiry that read as no reply is answered by a reply that comes afterwards",
              [&] ()
              {
                  Rig rig;
                  withBlock (rig);
                  auto block = *rig.props.deviceInfo.findFunctionBlock (0);
                  block.discoveryRequest ().sent (1.0);
                  rig.props.deviceInfo.recordTimeouts (late);
                  expect (block.ciStatus (late) == CiStatus::noReply);
                  rig.receiveAll (makeSysex7Packets (MidiGroup { 1 },
                                                     CiDiscoveryReply::make (2, 0x42, appMuid (), CiDeviceIdentity {}, 0, 512)));
                  rig.updater.update (rig.log);
                  expect (block.ciStatus (late) == CiStatus::replied);
                  expect (block.discoveryRequest ().status (late) == RequestStatus::answered);
              });

        test ("a ResourceList Get that read as no reply is answered by a reply that comes afterwards",
              [&] ()
              {
                  Rig rig;
                  auto block       = peBlock (rig);
                  block.hasPeReply = true;
                  block.listRequest ().sent (1.0, 5);
                  rig.props.deviceInfo.recordTimeouts (late);
                  expect (block.propertiesStatus (late) == FeatureStatus::noReply);
                  expect (getReply (rig, 5, R"({"status":403})", ""), "matched by its request ID: an error has no shape");
                  expect (block.propertiesStatus (late) == FeatureStatus::data);
                  expect (block.listRequest ().status (late) == RequestStatus::answered);
              });

        test ("a Get that read as no reply is answered by a reply that comes afterwards",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  auto a     = block.resource ("A");
                  a.ask (1.0, 3);
                  rig.props.deviceInfo.recordTimeouts (late);
                  expect (a.state (late) == ResourceStatus::noReply);
                  expect (getReply (rig, 3, R"({"status":200})", R"({"x":1})"));
                  expect (a.state (late) == ResourceStatus::data);
              });

        test ("a Set that read as no reply is answered by a reply that comes afterwards",
              [&] ()
              {
                  Rig rig;
                  auto r = setting (rig);
                  rig.props.deviceInfo.recordTimeouts (late);
                  expect (r.setStatus (late) == SetStatus::noReply);
                  expect (setReply (rig, 20, R"({"status":200})"));
                  expect (r.setStatus (late) == SetStatus::ok);
              });

        test ("a subscription's end that read as no reply is answered by a reply that comes afterwards",
              [&] ()
              {
                  Rig rig;
                  auto r = subscribed (rig);
                  r.requestSubscribe (false, 2.0);
                  r.subscription ()->sent (2.0, 31);
                  rig.props.deviceInfo.recordTimeouts (2.0 + late);
                  expect (r.subscription ()->status (2.0 + late) == SwitchStatus::noReply);
                  expect (peFromBlock (rig, CiType::peSubscriptionReply, 31, R"({"status":200})"));
                  expect (!r.isSubscribed ());
                  expect (r.subscription ()->status (2.0 + late) == SwitchStatus::idle);
              });

        test ("a late reply whose request ID a newer request holds answers the newer one",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  auto a     = block.resource ("A");
                  auto b     = block.resource ("B");
                  a.ask (1.0, 3);
                  rig.props.deviceInfo.recordTimeouts (late);
                  b.ask (late, 3);
                  expect (getReply (rig, 3, R"({"status":200})", R"({"x":1})"));
                  expect (b.state (late) == ResourceStatus::data);
                  expect (a.state (late) == ResourceStatus::noReply);
              });

        test ("a late reply to a Get that a newer Get of the same resource replaced matches nothing",
              [&] ()
              {
                  Rig rig;
                  auto block = peBlock (rig);
                  auto a     = block.resource ("A");
                  a.ask (1.0, 3);
                  rig.props.deviceInfo.recordTimeouts (late);
                  a.ask (late, 4);
                  expect (!getReply (rig, 3, R"({"status":200})", R"({"x":1})"));
                  expect (a.state (late) == ResourceStatus::waiting);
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
