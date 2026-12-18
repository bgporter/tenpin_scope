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

#include "midi/check/packetCheck.h"
#include "midi/ci/discovery.h"
#include "midi/ci/management.h"
#include "midi/ci/profile.h"
#include "midi/ci/peMessage.h"
#include "midi/ci/propertyExchange.h"
#include "midi/message/message.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex7.h"

class Test_SyntheticDevice : public TestSuite
{
public:
    Test_SyntheticDevice ()
    : TestSuite ("SyntheticDevice", "controller")
    {
    }

    static constexpr int app = 0x0123456;
    static constexpr int dev = 0x0654321;

    /// The device, what is sent to it, and what it sent back, read with the app's own Ingest.
    struct Rig
    {
        SyntheticDevice device { dev };
        scope::CaptureLog log;
        scope::Ingest ingest { log };
        double now { 1.0 };

        void send (std::span<const scope::Packet> packets) { device.receive (packets, now); }
        void sendCi (std::span<const uint8_t> bytes)
        {
            const auto typed = scope::makeSysex7Packets (MidiGroup { 1 }, bytes);
            const std::vector<scope::Packet> packets (typed.begin (), typed.end ());
            send (packets);
        }
        void sendPe (int ciType, int requestId, std::string_view header, std::string_view body = {},
                     scope::PeEncoding encoding = scope::PeEncoding::ascii, int dest = dev)
        {
            const auto payload = scope::PeMessage::make (header, body, encoding);
            const scope::PeMessage message { 0, { ciType, 2, 0x7F, app, dest, requestId }, payload };
            for (const auto& chunk : scope::splitPeChunks (message, 400))
                sendCi (chunk);
        }
        /// Moves the clock on and records what came due.
        void advance (double seconds)
        {
            now += seconds;
            for (auto p : device.take (now))
            {
                p.direction     = scope::Direction::rx;
                p.endpointIndex = 0;
                ingest.receive (p);
            }
        }
        template <typename Fn> void forEachMessage (Fn&& fn)
        {
            for (auto s = log.firstSequence (); s < log.endSequence (); ++s)
                if (log.kind (s) == scope::RecordKind::message)
                    fn (log.message (s));
        }
        std::vector<scope::Packet> packets ()
        {
            std::vector<scope::Packet> list;
            for (auto s = log.firstSequence (); s < log.endSequence (); ++s)
                if (log.kind (s) == scope::RecordKind::packet)
                    list.push_back (log.packet (s));
            return list;
        }
        /// The PE messages of this type it sent, joined.
        std::vector<scope::PeMessage> pe (int ciType)
        {
            std::vector<scope::PeMessage> list;
            forEachMessage ([&] (const scope::Message& m)
                            {
                                if (m.type == scope::MessageType::propertyExchange && scope::PeMessage { m }.ciType () == ciType)
                                    list.emplace_back (m);
                            });
            return list;
        }
        /// The CI messages of this type it sent.
        std::vector<scope::Message> ci (int ciType)
        {
            std::vector<scope::Message> list;
            forEachMessage ([&] (const scope::Message& m)
                            {
                                if (m.type == scope::MessageType::ci && scope::CiMessage { m }.ciType () == ciType)
                                    list.push_back (m);
                            });
            return list;
        }
        std::vector<juce::String> texts (int status)
        {
            std::vector<juce::String> list;
            forEachMessage ([&] (const scope::Message& m)
                            {
                                if (m.type != scope::MessageType::streamText)
                                    return;
                                const scope::TextMessage t { m };
                                if (t.status () == status)
                                    list.push_back (juce::String::fromUTF8 (t.text ().data (), (int) t.text ().size ()));
                            });
            return list;
        }

        /// The reply to the last request with this request ID: its status, header and body.
        std::optional<scope::PeMessage> reply (int ciType, int requestId)
        {
            std::optional<scope::PeMessage> found;
            for (const auto& m : pe (ciType))
                if (m.requestId () == requestId)
                    found.emplace (m);
            return found;
        }
        int status (int ciType, int requestId)
        {
            const auto r = reply (ciType, requestId);
            return r ? static_cast<int> (r->header ().getProperty ("status", -1)) : -1;
        }
        /// Gets a resource and returns its data, read as JSON.
        juce::var get (const juce::String& resource, int requestId = 100)
        {
            return getWith ("{\"resource\":\"" + resource + "\"}", requestId);
        }
        /// Gets with this header and returns the data, read as JSON.
        juce::var getWith (const juce::String& header, int requestId)
        {
            sendPe (scope::CiType::peGetPropertyDataInquiry, requestId, header.toStdString ());
            advance (SyntheticDevice::kReplyDelay);
            const auto r = reply (scope::CiType::peGetPropertyDataReply, requestId);
            return r ? r->body () : juce::var ();
        }
        int set (const juce::String& header, std::string_view body, int requestId,
                 scope::PeEncoding encoding = scope::PeEncoding::ascii)
        {
            sendPe (scope::CiType::peSetPropertyDataInquiry, requestId, header.toStdString (), body, encoding);
            advance (SyntheticDevice::kReplyDelay);
            return status (scope::CiType::peSetPropertyDataReply, requestId);
        }
        /// Starts a subscription and returns the ID the device gave it, or empty.
        juce::String subscribe (const juce::String& resource, int requestId, const juce::String& resId = {})
        {
            sendPe (scope::CiType::peSubscriptionInquiry, requestId,
                    ("{\"command\":\"start\",\"resource\":\"" + resource + "\""
                     + (resId.isEmpty () ? juce::String () : ",\"resId\":\"" + resId + "\"") + "}")
                        .toStdString ());
            advance (SyntheticDevice::kReplyDelay);
            const auto r = reply (scope::CiType::peSubscriptionReply, requestId);
            return r ? r->header ().getProperty ("subscribeId", {}).toString () : juce::String ();
        }
        /// The device's own Subscription messages with this command.
        std::vector<scope::PeMessage> updates (const juce::String& command)
        {
            std::vector<scope::PeMessage> list;
            for (const auto& m : pe (scope::CiType::peSubscriptionInquiry))
                if (m.header ().getProperty ("command", {}).toString () == command)
                    list.push_back (m);
            return list;
        }
    };

    void runTest () override
    {
        using namespace scope;

        test ("Endpoint Discovery is answered with its info, identity, name and product instance ID, after the reply delay",
              [&] ()
              {
                  Rig rig;
                  const std::array<Packet, 1> ask { EndpointDiscovery (1, 1, true, true, true, true, false) };
                  rig.send (ask);
                  rig.advance (SyntheticDevice::kReplyDelay / 2);
                  expect (rig.packets ().empty (), "not yet");
                  rig.advance (SyntheticDevice::kReplyDelay / 2 + 0.001);

                  bool info = false, identity = false;
                  for (const auto& p : rig.packets ())
                  {
                      if (p.messageType () != 0xF)
                          continue;
                      const Stream s { p };
                      if (s.status () == StreamStatus::endpointInfoNotification)
                      {
                          const EndpointInfoNotification n { p };
                          info = n.umpVersionMajor () == 1 && n.umpVersionMinor () == 1 && n.staticFunctionBlocks ()
                                 && n.numFunctionBlocks () == 1 && n.midi2Protocol ();
                      }
                      if (s.status () == StreamStatus::deviceIdentityNotification)
                      {
                          const DeviceIdentityNotification n { p };
                          identity = n.mfrId1 () == 0x7D && n.deviceFamily () == 1 && n.modelNumber () == 1 && n.swRev1 () == 1;
                      }
                  }
                  expect (info, "endpoint info");
                  expect (identity, "device identity");
                  expect (rig.texts (StreamStatus::endpointNameNotification) == std::vector<juce::String> { "Synthetic Device" });
                  expect (rig.texts (StreamStatus::productInstanceId) == std::vector<juce::String> { "SYN-0001" });
              });

        test ("nothing it sends has a spec problem",
              [&] ()
              {
                  Rig rig;
                  const std::array<Packet, 2> ask { EndpointDiscovery (1, 1, true, true, true, true, true),
                                                    FunctionBlockDiscovery (0xFF, true, true) };
                  rig.send (ask);
                  rig.advance (SyntheticDevice::kReplyDelay);
                  rig.get ("ResourceList");
                  rig.get ("DeviceInfo", 101);
                  rig.subscribe ("X-PatchNames", 102);
                  rig.advance (60.0);

                  expect (rig.packets ().size () > 20);
                  for (const auto& p : rig.packets ())
                      expect (umpSpecProblems (p).empty (), juce::String::toHexString ((int) p.word (0)));
              });

        test ("Function Block Discovery is answered with block 0: active, bidirectional, group 1, MIDI-CI 1.2, named Main",
              [&] ()
              {
                  Rig rig;
                  const std::array<Packet, 1> ask { FunctionBlockDiscovery (0xFF, true, true) };
                  rig.send (ask);
                  rig.advance (SyntheticDevice::kReplyDelay);
                  bool found = false;
                  for (const auto& p : rig.packets ())
                      if (p.messageType () == 0xF && Stream { p }.status () == StreamStatus::functionBlockInfoNotification)
                      {
                          const FunctionBlockInfoNotification n { p };
                          found = n.active () && n.functionBlockNumber () == 0 && n.direction () == 3 && n.firstGroup () == 0
                                  && n.numGroups () == 1 && n.midiCiVersion () == 2;
                      }
                  expect (found);
                  expect (rig.texts (StreamStatus::functionBlockNameNotification) == std::vector<juce::String> { "Main" });
              });

        test ("Discovery is answered from its MUID, claiming Profile Configuration and Property Exchange, 512-byte sysex",
              [&] ()
              {
                  Rig rig;
                  rig.sendCi (CiDiscoveryInquiry::make (2, app, {}, 0, 512));
                  rig.advance (SyntheticDevice::kReplyDelay);
                  const auto replies = rig.ci (CiType::discoveryReply);
                  expectEquals ((int) replies.size (), 1);
                  if (replies.empty ())
                      return;
                  const CiDiscoveryReply reply { replies[0] };
                  expectEquals (reply.sourceMuid (), dev);
                  expectEquals (reply.destMuid (), app);
                  expectEquals (reply.ciCategories (), CiCategory::profileConfiguration | CiCategory::propertyExchange);
                  expectEquals (reply.maxSysexSize (), 512);
                  expectEquals (replies[0].group, 0);
              });

        test ("a Discovery addressed to another device's MUID is not answered",
              [&] ()
              {
                  Rig rig;
                  auto inquiry = CiDiscoveryInquiry::make (2, app, {}, 0, 512);
                  // destination MUID: bytes 9..12 of the message, 7 bits each
                  for (int i = 0; i < 4; ++i)
                      inquiry[9 + static_cast<size_t> (i)] = static_cast<uint8_t> (((dev + 1) >> (7 * i)) & 0x7F);
                  rig.sendCi (inquiry);
                  rig.advance (1.0);
                  expect (rig.ci (CiType::discoveryReply).empty ());
              });

        // Profile Configuration: a message with no body, at this address
        const auto profileMessage = [] (int ciType, int address)
        { return CiWriter { ciType, 2, app, dev, address }.take (); };

        test ("a Profile Inquiry to the function block gets each channel's reply, then a last one at 0x7F",
              [&] ()
              {
                  Rig rig;
                  rig.sendCi (CiProfileInquiry::make (2, app, dev));
                  rig.advance (SyntheticDevice::kReplyDelay);
                  const auto replies = rig.ci (CiType::profileInquiryReply);
                  expectEquals ((int) replies.size (), 8);
                  if (replies.size () != 8)
                      return;
                  const CiProfileInquiryReply channel { replies[0] };
                  expectEquals (channel.deviceId (), 0);
                  expectEquals (channel.sourceMuid (), dev);
                  expectEquals (channel.destMuid (), app);
                  expectEquals (channel.enabledCount (), 0);
                  expectEquals (channel.disabledCount (), 1);
                  expect (channel.disabled (0) == SyntheticDevice::kChannelProfile);

                  const CiProfileInquiryReply piano { replies[1] };
                  expectEquals (piano.deviceId (), SyntheticDevice::kPianoChannel);
                  expectEquals (piano.enabledCount (), 0);
                  expectEquals (piano.disabledCount (), 1);
                  expect (piano.disabled (0) == SyntheticDevice::kPianoProfile);
                  const CiProfileInquiryReply orchestral { replies[2] };
                  expectEquals (orchestral.deviceId (), SyntheticDevice::kOrchestralChannel);
                  expectEquals (orchestral.enabledCount (), 0);
                  expect (orchestral.disabled (0) == SyntheticDevice::kOrchestralProfile);

                  const CiProfileInquiryReply mapping { replies[3] };
                  expectEquals (mapping.deviceId (), SyntheticDevice::kMappingChannel);
                  expectEquals (mapping.disabledCount (), 1);
                  expect (mapping.disabled (0) == SyntheticDevice::kMappingProfile);
                  // the organ and its rotary speaker share a channel, so one reply lists both
                  const CiProfileInquiryReply organ { replies[4] };
                  expectEquals (organ.deviceId (), SyntheticDevice::kOrganChannel);
                  expectEquals (organ.enabledCount (), 0);
                  expectEquals (organ.disabledCount (), 2);
                  expect (organ.disabled (0) == SyntheticDevice::kOrganProfile);
                  expect (organ.disabled (1) == SyntheticDevice::kRotaryProfile);

                  const CiProfileInquiryReply mpe { replies[5] };
                  expectEquals (mpe.deviceId (), SyntheticDevice::kMpeManagerChannel);
                  expectEquals (mpe.disabledCount (), 1);
                  expect (mpe.disabled (0) == SyntheticDevice::kMpeProfile);

                  const CiProfileInquiryReply melody { replies[6] };
                  expectEquals (melody.deviceId (), SyntheticDevice::kGm2Channel);
                  expectEquals (melody.disabledCount (), 1);
                  expect (melody.disabled (0) == SyntheticDevice::kGm2ChannelProfile);

                  const CiProfileInquiryReply block { replies[7] };
                  expectEquals (block.deviceId (), (int) CiDeviceId::functionBlock);
                  expectEquals (block.enabledCount (), 1);
                  expect (block.enabled (0) == SyntheticDevice::kBlockProfile);
                  expectEquals (block.disabledCount (), 2);
                  expect (block.disabled (0) == SyntheticDevice::kFixedProfile);
                  expect (block.disabled (1) == SyntheticDevice::kGm2Profile);
              });

        test ("a Profile Inquiry to one channel or the group is answered from there alone, empty if it has none",
              [&] ()
              {
                  Rig rig;
                  rig.sendCi (profileMessage (CiType::profileInquiry, 0));
                  rig.advance (SyntheticDevice::kReplyDelay);
                  auto replies = rig.ci (CiType::profileInquiryReply);
                  expectEquals ((int) replies.size (), 1);
                  if (replies.size () == 1)
                  {
                      const CiProfileInquiryReply r { replies[0] };
                      expectEquals (r.deviceId (), 0);
                      expectEquals (r.disabledCount (), 1);
                  }
                  for (int address : { 9, (int) CiDeviceId::group })
                  {
                      rig.log.clear ();
                      rig.sendCi (profileMessage (CiType::profileInquiry, address));
                      rig.advance (SyntheticDevice::kReplyDelay);
                      replies = rig.ci (CiType::profileInquiryReply);
                      expectEquals ((int) replies.size (), 1);
                      if (replies.size () != 1)
                          continue;
                      const CiProfileInquiryReply r { replies[0] };
                      expectEquals (r.deviceId (), address);
                      expectEquals (r.enabledCount (), 0);
                      expectEquals (r.disabledCount (), 0);
                  }
              });

        test ("a Profile Inquiry to another MUID is not answered",
              [&] ()
              {
                  Rig rig;
                  rig.sendCi (CiProfileInquiry::make (2, app, dev + 1));
                  rig.advance (1.0);
                  expect (rig.ci (CiType::profileInquiryReply).empty ());
              });

        test ("Set Profile On / Off switches a profile and reports it from its own address",
              [&] ()
              {
                  Rig rig;
                  rig.sendCi (CiProfileSetOn::make (2, app, dev, SyntheticDevice::kChannelProfile, 1, 0));
                  rig.advance (SyntheticDevice::kReplyDelay);
                  const auto enabled = rig.ci (CiType::profileEnabled);
                  expectEquals ((int) enabled.size (), 1);
                  if (enabled.size () == 1)
                  {
                      const CiProfileEnabled e { enabled[0] };
                      expectEquals (e.deviceId (), 0);
                      expectEquals (e.sourceMuid (), dev);
                      expect (e.isBroadcast ());
                      expect (e.profile () == SyntheticDevice::kChannelProfile);
                      expectEquals (e.numChannels (), 1);
                  }

                  rig.sendCi (CiProfileSetOff::make (2, app, dev, SyntheticDevice::kBlockProfile));
                  rig.advance (SyntheticDevice::kReplyDelay);
                  const auto disabled = rig.ci (CiType::profileDisabled);
                  expectEquals ((int) disabled.size (), 1);
                  if (disabled.size () == 1)
                  {
                      const CiProfileDisabled d { disabled[0] };
                      expectEquals (d.deviceId (), (int) CiDeviceId::functionBlock);
                      expect (d.profile () == SyntheticDevice::kBlockProfile);
                      expectEquals (d.numChannels (), 0);
                  }

                  // the inquiry now says so
                  rig.log.clear ();
                  rig.sendCi (CiProfileInquiry::make (2, app, dev));
                  rig.advance (SyntheticDevice::kReplyDelay);
                  const auto replies = rig.ci (CiType::profileInquiryReply);
                  expectEquals ((int) replies.size (), 8);
                  if (replies.size () == 8)
                  {
                      const CiProfileInquiryReply channel { replies[0] };
                      expectEquals (channel.enabledCount (), 1);
                      const CiProfileInquiryReply block { replies[7] };
                      expectEquals (block.enabledCount (), 0);
                      expectEquals (block.disabledCount (), 3);
                  }
              });

        test ("asked for what it already is, a profile reports what it is",
              [&] ()
              {
                  Rig rig;
                  rig.sendCi (CiProfileSetOn::make (2, app, dev, SyntheticDevice::kBlockProfile, 0));
                  rig.advance (SyntheticDevice::kReplyDelay);
                  expectEquals ((int) rig.ci (CiType::profileEnabled).size (), 1);
                  rig.sendCi (CiProfileSetOff::make (2, app, dev, SyntheticDevice::kChannelProfile, 0));
                  rig.advance (SyntheticDevice::kReplyDelay);
                  expectEquals ((int) rig.ci (CiType::profileDisabled).size (), 1);
              });

        test ("the profile that cannot be switched answers a Set Profile On with Profile Disabled",
              [&] ()
              {
                  Rig rig;
                  rig.sendCi (CiProfileSetOn::make (2, app, dev, SyntheticDevice::kFixedProfile, 0));
                  rig.advance (SyntheticDevice::kReplyDelay);
                  expect (rig.ci (CiType::profileEnabled).empty ());
                  const auto disabled = rig.ci (CiType::profileDisabled);
                  expectEquals ((int) disabled.size (), 1);
                  if (disabled.size () == 1)
                  {
                      const CiProfileDisabled d { disabled[0] };
                      expectEquals (d.deviceId (), (int) CiDeviceId::functionBlock);
                      expect (d.profile () == SyntheticDevice::kFixedProfile);
                  }
              });

        test ("a Set for a profile it does not have at that address gets a NAK: status 0x04, the profile, and text",
              [&] ()
              {
                  Rig rig;
                  rig.sendCi (CiProfileSetOn::make (2, app, dev, SyntheticDevice::kChannelProfile, 1, 5));
                  rig.sendCi (CiProfileSetOff::make (2, app, dev, SyntheticDevice::kChannelProfile));
                  rig.advance (SyntheticDevice::kReplyDelay);
                  expect (rig.ci (CiType::profileEnabled).empty ());
                  expect (rig.ci (CiType::profileDisabled).empty ());
                  const auto naks = rig.ci (CiType::nak);
                  expectEquals ((int) naks.size (), 2);
                  if (naks.size () != 2)
                      return;
                  const CiNak on { naks[0] };
                  expectEquals (on.sourceMuid (), dev);
                  expectEquals (on.destMuid (), app);
                  expectEquals (on.originalSubId (), CiType::profileSetOn);
                  expectEquals (on.statusCode (), CiNakStatus::profileNotSupported);
                  expectEquals (on.deviceId (), 5);
                  const auto& id = SyntheticDevice::kChannelProfile;
                  expect (on.detail (0) == id.byte1 && on.detail (1) == id.byte2 && on.detail (2) == id.byte3
                          && on.detail (3) == id.byte4 && on.detail (4) == id.byte5);
                  expect (!on.messageText ().empty ());
                  const CiNak off { naks[1] };
                  expectEquals (off.originalSubId (), CiType::profileSetOff);
                  expectEquals (off.deviceId (), (int) CiDeviceId::functionBlock);
              });

        test ("PE Capabilities: two requests at once",
              [&] ()
              {
                  Rig rig;
                  rig.sendCi (CiPeCapabilitiesInquiry::make (2, app, dev, 1, 1, 0));
                  rig.advance (SyntheticDevice::kReplyDelay);
                  const auto replies = rig.ci (CiType::peCapabilitiesReply);
                  expectEquals ((int) replies.size (), 1);
                  if (!replies.empty ())
                      expectEquals (CiPeCapabilitiesReply { replies[0] }.simultaneousRequests (), 2);
              });

        test ("what is addressed to another MUID is not answered",
              [&] ()
              {
                  Rig rig;
                  rig.sendCi (CiPeCapabilitiesInquiry::make (2, app, dev + 1, 1, 1, 0));
                  rig.sendPe (CiType::peGetPropertyDataInquiry, 1, R"({"resource":"DeviceInfo"})", {}, PeEncoding::ascii, dev + 1);
                  rig.advance (1.0);
                  expect (rig.log.size () == 0);
              });

        test ("the ResourceList lists the seven resources with what each allows",
              [&] ()
              {
                  Rig rig;
                  const auto list = rig.get ("ResourceList");
                  expect (list.isArray () && list.size () == 7, juce::JSON::toString (list, true));
                  if (!list.isArray () || list.size () != 7)
                      return;
                  const auto entry = [&] (const char* name)
                  {
                      for (const auto& e : *list.getArray ())
                          if (e["resource"].toString () == name)
                              return e;
                      return juce::var ();
                  };
                  expect (entry ("DeviceInfo").isObject ());
                  expectEquals (entry ("CurrentMode")["canSet"].toString (), juce::String ("full"));
                  expect (static_cast<bool> (entry ("CurrentMode")["canSubscribe"]));
                  expectEquals (entry ("X-Settings")["canSet"].toString (), juce::String ("partial"));
                  expectEquals (entry ("X-Settings")["encodings"].size (), 3);
                  expect (static_cast<bool> (entry ("X-PatchNames")["canSubscribe"]));
                  expect (static_cast<bool> (entry ("X-Program")["requireResId"]));
                  expectEquals (entry ("X-Program")["canSet"].toString (), juce::String ("partial"));
                  expect (static_cast<bool> (entry ("X-Program")["canSubscribe"]));
                  expect (entry ("X-ProgramList").isObject ());
                  expectEquals (entry ("X-Quirks")["canSet"].toString (), juce::String ("no"), "broken on purpose");
              });

        test ("X-ProgramList lists 128 programs, each with a title and a link to its X-Program, half link, half links",
              [&] ()
              {
                  Rig rig;
                  const auto list = rig.get ("X-ProgramList", 1);
                  expectEquals (list.size (), 128, "read whole when the Get asks for no page");
                  int links = 0;
                  for (int i = 0; i < list.size (); ++i)
                  {
                      const auto entry = list[i];
                      expect (entry["title"].toString ().isNotEmpty ());
                      const bool plural = entry.hasProperty ("links");
                      links += plural ? 1 : 0;
                      const auto link = entry[plural ? "links" : "link"][0];
                      expectEquals (link["resource"].toString (), juce::String ("X-Program"));
                      expectEquals (link["resId"].toString (), juce::String::formatted ("p%02d", i + 1));
                      expectEquals (link["title"].toString (), entry["title"].toString ());
                  }
                  expectEquals (links, 64);
              });

        test ("X-ProgramList is read in pages: it honours offset and limit, and every reply gives the totalCount",
              [&] ()
              {
                  Rig rig;
                  const auto entries = rig.getWith (R"({"resource":"ResourceList"})", 1);
                  bool paginates     = false;
                  for (const auto& e : *entries.getArray ())
                      if (e["resource"].toString () == "X-ProgramList")
                          paginates = static_cast<bool> (e["canPaginate"]);
                  expect (paginates, "the ResourceList says so");

                  const auto first = rig.getWith (R"({"resource":"X-ProgramList","offset":0,"limit":50})", 2);
                  expectEquals (first.size (), 50);
                  expectEquals (first[0]["title"].toString (), juce::String ("Warm Pad"));
                  const auto last = rig.getWith (R"({"resource":"X-ProgramList","offset":100,"limit":50})", 3);
                  expectEquals (last.size (), 28);
                  expectEquals (last[0][last[0].hasProperty ("links") ? "links" : "link"][0]["resId"].toString (),
                                juce::String ("p101"));
                  const auto past = rig.getWith (R"({"resource":"X-ProgramList","offset":200,"limit":50})", 4);
                  expectEquals (past.size (), 0);
                  for (int id = 1; id <= 4; ++id)
                      expectEquals (static_cast<int> (rig.reply (CiType::peGetPropertyDataReply, id)->header ()
                                                          .getProperty ("totalCount", -1)),
                                    id == 1 ? -1 : 128, "request " + juce::String (id));
                  rig.get ("X-ProgramList", 5);
                  expectEquals (static_cast<int> (rig.reply (CiType::peGetPropertyDataReply, 5)->header ().getProperty ("totalCount", -1)),
                                128, "a whole read too");
              });

        test ("each X-Program resId has its own name, volume and cutoff; an unknown one is 404",
              [&] ()
              {
                  Rig rig;
                  const auto p01 = rig.getWith (R"({"resource":"X-Program","resId":"p01"})", 1);
                  const auto p16 = rig.getWith (R"({"resource":"X-Program","resId":"p128"})", 2);
                  for (const auto& p : { p01, p16 })
                  {
                      expect (p["name"].toString ().isNotEmpty ());
                      expect (p.hasProperty ("volume") && p.hasProperty ("cutoff"));
                  }
                  expect (p01["name"] != p16["name"]);
                  rig.getWith (R"({"resource":"X-Program","resId":"p129"})", 3);
                  expectEquals (rig.status (CiType::peGetPropertyDataReply, 3), 404);
              });

        test ("an X-Program resId takes full and partial Sets, which change it alone",
              [&] ()
              {
                  Rig rig;
                  expectEquals (rig.set (R"({"resource":"X-Program","resId":"p02","setPartial":true})", R"({"/volume":5})", 1), 200);
                  expectEquals (static_cast<int> (rig.getWith (R"({"resource":"X-Program","resId":"p02"})", 2)["volume"]), 5);
                  expect (static_cast<int> (rig.getWith (R"({"resource":"X-Program","resId":"p03"})", 3)["volume"]) != 5);
                  expectEquals (rig.set (R"({"resource":"X-Program","resId":"p02"})", R"({"name":"Mine","volume":1,"cutoff":2})", 4), 200);
                  expectEquals (rig.getWith (R"({"resource":"X-Program","resId":"p02"})", 5)["name"].toString (), juce::String ("Mine"));
                  expectEquals (rig.set (R"({"resource":"X-Program","resId":"p999"})", "{}", 6), 404);
                  expectEquals (rig.set (R"({"resource":"X-Program"})", "{}", 7), 400);
              });

        test ("a subscription to an X-Program resId gets partial updates every 4 s, for that resId alone",
              [&] ()
              {
                  Rig rig;
                  const auto id = rig.subscribe ("X-Program", 1, "p04");
                  expect (id.isNotEmpty ());
                  rig.subscribe ("X-Program", 2, "p999");
                  expectEquals (rig.status (CiType::peSubscriptionReply, 2), 404);
                  rig.advance (SyntheticDevice::kProgramPeriod * 2 + 0.01);
                  const auto partial = rig.updates ("partial");
                  expectEquals ((int) partial.size (), 2);
                  for (const auto& u : partial)
                      expectEquals (u.header ().getProperty ("subscribeId", {}).toString (), id);
                  // the update is the value a Get gives
                  const auto program = rig.getWith (R"({"resource":"X-Program","resId":"p04"})", 3);
                  if (!partial.empty ())
                      for (const auto& p : partial.back ().body ().getDynamicObject ()->getProperties ())
                          expect (program.getProperty (juce::Identifier (p.name.toString ().substring (1)), {}) == p.value);

                  rig.set (R"({"resource":"X-Program","resId":"p05","setPartial":true})", R"({"/volume":3})", 4);
                  expectEquals ((int) rig.updates ("partial").size (), 2, "another resId's Set is not this subscription's");
                  rig.set (R"({"resource":"X-Program","resId":"p04","setPartial":true})", R"({"/volume":3})", 5);
                  expectEquals ((int) rig.updates ("partial").size (), 3);
              });

        test ("each resource can be got; X-PatchNames comes in several chunks",
              [&] ()
              {
                  Rig rig;
                  expect (rig.get ("DeviceInfo", 1)["model"].toString ().isNotEmpty ());
                  expectEquals (rig.get ("CurrentMode", 2).toString (), juce::String ("single"));
                  expect (rig.get ("X-Settings", 3)["lfo"].isObject ());
                  const auto names = rig.get ("X-PatchNames", 4);
                  expectEquals (names.size (), 200);
                  const auto reply = rig.reply (CiType::peGetPropertyDataReply, 4);
                  expect (reply && reply->chunkCount () > 1, "several chunks");
                  expect (reply && !reply->incomplete);
              });

        test ("a Get of a resource it does not list is 404, and of X-Program without a resId 400",
              [&] ()
              {
                  Rig rig;
                  rig.get ("Nope", 1);
                  expectEquals (rig.status (CiType::peGetPropertyDataReply, 1), 404);
                  rig.get ("X-Program", 2);
                  expectEquals (rig.status (CiType::peGetPropertyDataReply, 2), 400);
              });

        test ("a full Set of CurrentMode changes it; a mode it does not know is 400",
              [&] ()
              {
                  Rig rig;
                  expectEquals (rig.set (R"({"resource":"CurrentMode"})", "\"multi\"", 1), 200);
                  expectEquals (rig.get ("CurrentMode", 2).toString (), juce::String ("multi"));
                  expectEquals (rig.set (R"({"resource":"CurrentMode"})", "\"jazz\"", 3), 400);
                  expectEquals (rig.get ("CurrentMode", 4).toString (), juce::String ("multi"));
              });

        test ("Sets it cannot take: unknown resource 404, not settable 405, partial where only full 405",
              [&] ()
              {
                  Rig rig;
                  expectEquals (rig.set (R"({"resource":"Nope"})", "1", 1), 404);
                  expectEquals (rig.set (R"({"resource":"DeviceInfo"})", "{}", 2), 405);
                  expectEquals (rig.set (R"({"resource":"X-PatchNames"})", "[]", 3), 405);
                  expectEquals (rig.set (R"({"resource":"CurrentMode","setPartial":true})", R"({"":"multi"})", 4), 405);
              });

        test ("a partial Set of X-Settings changes what its pointers name; bad data or a bad pointer is 400 with a message",
              [&] ()
              {
                  Rig rig;
                  expectEquals (rig.set (R"({"resource":"X-Settings","setPartial":true})", R"({"/volume":42,"/lfo/shape":"square"})", 1), 200);
                  const auto settings = rig.get ("X-Settings", 2);
                  expectEquals (static_cast<int> (settings["volume"]), 42);
                  expectEquals (settings["lfo"]["shape"].toString (), juce::String ("square"));

                  expectEquals (rig.set (R"({"resource":"X-Settings","setPartial":true})", R"({"/nope":1})", 3), 400);
                  expectEquals (rig.set (R"({"resource":"X-Settings"})", "{\"x\":", 4), 400);
                  const auto r = rig.reply (CiType::peSetPropertyDataReply, 4);
                  expect (r && r->header ().getProperty ("message", {}).toString ().isNotEmpty ());
              });

        test ("X-Settings takes Mcoded7 and zlib+Mcoded7; CurrentMode, which lists only ASCII, answers 415",
              [&] ()
              {
                  Rig rig;
                  expectEquals (rig.set (R"({"resource":"X-Settings","setPartial":true,"mutualEncoding":"Mcoded7"})",
                                         R"({"/volume":7})", 1, PeEncoding::mcoded7),
                                200);
                  expectEquals (rig.set (R"({"resource":"X-Settings","setPartial":true,"mutualEncoding":"zlib+Mcoded7"})",
                                         R"({"/tempo":99})", 2, PeEncoding::zlibMcoded7),
                                200);
                  const auto settings = rig.get ("X-Settings", 3);
                  expectEquals (static_cast<int> (settings["volume"]), 7);
                  expectEquals (static_cast<int> (settings["tempo"]), 99);
                  expectEquals (rig.set (R"({"resource":"CurrentMode","mutualEncoding":"Mcoded7"})", "\"drum\"", 4,
                                         PeEncoding::mcoded7),
                                415);
              });

        test ("a subscription starts with an ID of the device's; one it cannot take is 405, or 404 if unknown; an unknown end is 400",
              [&] ()
              {
                  Rig rig;
                  const auto id = rig.subscribe ("CurrentMode", 1);
                  expect (id.isNotEmpty ());
                  expectEquals (rig.status (CiType::peSubscriptionReply, 1), 200);
                  rig.subscribe ("DeviceInfo", 2);
                  expectEquals (rig.status (CiType::peSubscriptionReply, 2), 405);
                  rig.subscribe ("Nope", 3);
                  expectEquals (rig.status (CiType::peSubscriptionReply, 3), 404);
                  rig.subscribe ("X-Program", 6);
                  expectEquals (rig.status (CiType::peSubscriptionReply, 6), 400, "X-Program without a resId");

                  rig.sendPe (CiType::peSubscriptionInquiry, 4, R"({"command":"end","subscribeId":"nope"})");
                  rig.advance (SyntheticDevice::kReplyDelay);
                  expectEquals (rig.status (CiType::peSubscriptionReply, 4), 400);

                  rig.sendPe (CiType::peSubscriptionInquiry, 5, ("{\"command\":\"end\",\"subscribeId\":\"" + id + "\"}").toStdString ());
                  rig.advance (SyntheticDevice::kReplyDelay);
                  expectEquals (rig.status (CiType::peSubscriptionReply, 5), 200);
                  rig.advance (SyntheticDevice::kModePeriod * 2);
                  expect (rig.updates ("full").empty (), "ended: no updates");
              });

        test ("subscribed resources change on a clock: X-Settings partial, CurrentMode full, X-PatchNames notify",
              [&] ()
              {
                  Rig rig;
                  const auto settings = rig.subscribe ("X-Settings", 1);
                  const auto mode     = rig.subscribe ("CurrentMode", 2);
                  const auto names    = rig.subscribe ("X-PatchNames", 3);
                  rig.advance (SyntheticDevice::kPatchNamesPeriod + 0.01);

                  const auto partial = rig.updates ("partial");
                  expect (partial.size () >= 2, "every 3 s");
                  if (!partial.empty ())
                  {
                      expectEquals (partial[0].header ().getProperty ("subscribeId", {}).toString (), settings);
                      expect (partial[0].body ().isObject ());
                      expectEquals (partial[0].destMuid (), app);
                  }
                  const auto full = rig.updates ("full");
                  expect (full.size () == 1, "every 5 s");
                  if (!full.empty ())
                  {
                      expectEquals (full[0].header ().getProperty ("subscribeId", {}).toString (), mode);
                      expectEquals (full[0].body ().toString (), juce::String ("multi"));
                  }
                  const auto notify = rig.updates ("notify");
                  expect (notify.size () == 1, "every 7 s");
                  if (!notify.empty ())
                      expectEquals (notify[0].header ().getProperty ("subscribeId", {}).toString (), names);
                  // the value the update gave is the value a Get gives
                  expectEquals (rig.get ("CurrentMode", 9).toString (), juce::String ("multi"));
              });

        test ("X-PatchNames ends its subscription itself after its third notify",
              [&] ()
              {
                  Rig rig;
                  const auto names = rig.subscribe ("X-PatchNames", 1);
                  rig.advance (SyntheticDevice::kPatchNamesPeriod * SyntheticDevice::kPatchNamesNotifies + 0.01);
                  expectEquals ((int) rig.updates ("notify").size (), 3);
                  const auto ends = rig.updates ("end");
                  expectEquals ((int) ends.size (), 1);
                  if (!ends.empty ())
                      expectEquals (ends[0].header ().getProperty ("subscribeId", {}).toString (), names);
                  rig.advance (SyntheticDevice::kPatchNamesPeriod * 2);
                  expectEquals ((int) rig.updates ("notify").size (), 3, "nothing after the end");
              });

        test ("a Set sends the new value to each subscription to that resource",
              [&] ()
              {
                  Rig rig;
                  rig.subscribe ("CurrentMode", 1);
                  rig.subscribe ("X-Settings", 2);
                  rig.set (R"({"resource":"CurrentMode"})", "\"drum\"", 3);
                  rig.set (R"({"resource":"X-Settings","setPartial":true})", R"({"/volume":1})", 4);
                  const auto full = rig.updates ("full");
                  expect (!full.empty () && full.back ().body ().toString () == "drum");
                  const auto partial = rig.updates ("partial");
                  expect (!partial.empty () && static_cast<int> (partial.back ().body ()["/volume"]) == 1);
              });

        test ("a restart takes a new MUID, puts every value back and forgets its subscriptions",
              [&] ()
              {
                  Rig rig;
                  rig.set (R"({"resource":"CurrentMode"})", "\"drum\"", 1);
                  rig.subscribe ("CurrentMode", 2);
                  rig.device.restart (dev + 7);
                  expectEquals (rig.device.muid (), dev + 7);
                  const auto before = rig.updates ("full").size ();
                  rig.advance (SyntheticDevice::kModePeriod * 2);
                  expectEquals ((int) rig.updates ("full").size (), (int) before, "no subscriptions");
                  rig.get ("CurrentMode", 3);
                  expect (!rig.reply (CiType::peGetPropertyDataReply, 3).has_value (), "the old MUID is not its own");

                  rig.device.restart (dev);
                  rig.set (R"({"resource":"X-Program","resId":"p01","setPartial":true})", R"({"/name":"Changed"})", 4);
                  rig.device.restart (dev);
                  expect (rig.getWith (R"({"resource":"X-Program","resId":"p01"})", 5)["name"].toString () != "Changed");

                  SyntheticDevice random;
                  expect (random.muid () > 0 && random.muid () < 0x0FFFFF00);
              });

        test ("a restart puts every profile back as it started",
              [&] ()
              {
                  Rig rig;
                  rig.sendCi (CiProfileSetOn::make (2, app, dev, SyntheticDevice::kChannelProfile, 1, 0));
                  rig.sendCi (CiProfileSetOff::make (2, app, dev, SyntheticDevice::kBlockProfile));
                  rig.advance (SyntheticDevice::kReplyDelay);
                  rig.device.restart (dev);
                  rig.log.clear ();
                  rig.sendCi (CiProfileInquiry::make (2, app, dev));
                  rig.advance (SyntheticDevice::kReplyDelay);
                  const auto replies = rig.ci (CiType::profileInquiryReply);
                  expectEquals ((int) replies.size (), 8);
                  if (replies.size () != 8)
                      return;
                  expectEquals (CiProfileInquiryReply { replies[0] }.enabledCount (), 0);
                  const CiProfileInquiryReply block { replies[7] };
                  expectEquals (block.enabledCount (), 1);
                  expect (block.enabled (0) == SyntheticDevice::kBlockProfile);
              });

        test ("a switch of Piano or Orchestral Articulation is followed by a few notes on its channel, and no more",
              [&] ()
              {
                  struct Case
                  {
                      scope::ProfileId profile;
                      int channel;
                      std::vector<int> attributeTypes;
                  };
                  for (const auto& c : { Case { SyntheticDevice::kPianoProfile, SyntheticDevice::kPianoChannel,
                                                { 0x04, 0x04, 0x04, 0x03, 0x00 } },
                                         Case { SyntheticDevice::kOrchestralProfile, SyntheticDevice::kOrchestralChannel,
                                                { 0x10, 0x17, 0x10, 0x18, 0x1A, 0x00 } } })
                  {
                      Rig rig;
                      const auto noteOnTypes = [&]
                      {
                          std::vector<int> types;
                          for (const auto& p : rig.packets ())
                              if (p.messageType () == MessageTypes::midi2ChannelVoice)
                              {
                                  const scope::Midi2Note note { p };
                                  if (note.status () != UmpValues::ChannelVoice::noteOn)
                                      continue;
                                  expectEquals (note.userChannel () - 1, c.channel);
                                  types.push_back (note.attributeType ());
                              }
                          return types;
                      };
                      for (const bool on : { true, false })
                      {
                          rig.log.clear ();
                          if (on)
                              rig.sendCi (CiProfileSetOn::make (2, app, dev, c.profile, 1, c.channel));
                          else
                              rig.sendCi (CiProfileSetOff::make (2, app, dev, c.profile, c.channel));
                          rig.advance (SyntheticDevice::kReplyDelay);
                          expect (noteOnTypes ().empty (), "the report of the switch comes first");
                          rig.advance (2.0);
                          expect (noteOnTypes () == c.attributeTypes);
                          rig.log.clear ();
                          rig.advance (60.0);
                          expect (rig.packets ().empty (), "and then it stops");
                      }
                  }
              });

        test ("a switch of a controller profile is followed by a few of its controllers on its channel, which read as it says",
              [&] ()
              {
                  struct Case
                  {
                      scope::ProfileId profile;
                      int channel;
                      /// The profile line of each message, empty for one the profile does not define.
                      std::vector<std::string> words;
                  };
                  const std::string mapping { "Default CC Mapping Profile: " };
                  const std::string organ { "Drawbar Organ Profile: " };
                  const std::string rotary { "Rotary Speaker Profile: " };
                  const Case cases[] {
                      { SyntheticDevice::kMappingProfile, SyntheticDevice::kMappingChannel,
                        { mapping + "Modulation Wheel or Lever", mapping + "Channel Volume -4.9 dB", mapping + "Pan center",
                          mapping + "Damper Pedal (Sustain) on", mapping + "Sound Controller 5 (Brightness)", "" } },
                      { SyntheticDevice::kOrganProfile, SyntheticDevice::kOrganChannel,
                        { organ + "16' Drawbar 8 (full)", organ + "8' Drawbar 5", organ + "1' Drawbar 0 (off)",
                          organ + "Expression -12.0 dB", organ + "Vibrato/Chorus Type C3", organ + "Percussion on", "" } },
                      { SyntheticDevice::kRotaryProfile, SyntheticDevice::kRotaryChannel,
                        { rotary + "Rotary Speed fast", rotary + "Rotary Brake stop",
                          rotary + "Horn Slow Speed 25% toward fastest", rotary + "Horn Level 78%",
                          rotary + "Rotary Speed slow", "" } },
                  };
                  for (const auto& c : cases)
                  {
                      Rig rig;
                      // the profile line of each channel voice message recorded
                      const auto lines = [&]
                      {
                          std::vector<std::string> words;
                          for (auto seq = rig.log.firstSequence (); seq < rig.log.endSequence (); ++seq)
                          {
                              if (rig.log.kind (seq) != scope::RecordKind::packet
                                  || rig.log.packet (seq).messageType () != MessageTypes::midi2ChannelVoice)
                                  continue;
                              expectEquals (scope::Midi2ChannelVoice { rig.log.packet (seq) }.channel (), c.channel);
                              const auto made = rig.log.interpretation (seq);
                              words.push_back (made ? scope::ProfileRegistry::standard ().describe (*made) : std::string {});
                          }
                          return words;
                      };
                      for (const bool on : { true, false })
                      {
                          rig.log.clear ();
                          if (on)
                              rig.sendCi (CiProfileSetOn::make (2, app, dev, c.profile, 1, c.channel));
                          else
                              rig.sendCi (CiProfileSetOff::make (2, app, dev, c.profile, c.channel));
                          rig.advance (SyntheticDevice::kReplyDelay);
                          expect (lines ().empty (), "the report of the switch comes first");
                          rig.advance (2.0);
                          // once it is off, the same messages say nothing
                          expect (lines () == (on ? c.words : std::vector<std::string> (c.words.size ())));
                          rig.log.clear ();
                          rig.advance (60.0);
                          expect (rig.packets ().empty (), "and then it stops");
                      }
                  }
              });

        test ("with the organ and the rotary speaker both on, each one's controllers read as its own",
              [&] ()
              {
                  Rig rig;
                  const int channel = SyntheticDevice::kOrganChannel;
                  rig.sendCi (CiProfileSetOn::make (2, app, dev, SyntheticDevice::kOrganProfile, 1, channel));
                  rig.advance (2.0);
                  rig.sendCi (CiProfileSetOn::make (2, app, dev, SyntheticDevice::kRotaryProfile, 1, channel));
                  rig.log.clear ();
                  rig.advance (2.0);
                  int read = 0;
                  for (auto seq = rig.log.firstSequence (); seq < rig.log.endSequence (); ++seq)
                      if (const auto made = rig.log.interpretation (seq))
                      {
                          expect (made->profile == SyntheticDevice::kRotaryProfile);
                          ++read;
                      }
                  expectEquals (read, 5, "the organ, still on, has nothing to say about them");
              });

        test ("a switch of MPE is reported over its whole zone, and followed by a note or two that read as it says",
              [&] ()
              {
                  const std::string manager { "MPE Profile: Manager" };
                  const std::string member { "MPE Profile: Member" };
                  // as sent: the zone's sensitivity and bend; a note set up and played on one Member Channel, then
                  // one with the bipolar controllers on the next; more pressure; a Poly Key Pressure, which the
                  // profile does not define; and the Note Offs
                  const std::vector<std::pair<int, std::string>> expected {
                      { 0, manager + ", zone-wide Pitch Bend Sensitivity 48 HCUs" },
                      { 0, manager + ", zone-wide pitch bend" },
                      { 1, member + ", per-note pitch bend" },
                      { 1, member + ", per-note third dimension" },
                      { 1, member + ", per-note pressure" },
                      { 1, member },
                      { 2, member + ", per-note bipolar pressure 0%" },
                      { 2, member + ", per-note bipolar third dimension +50.0%" },
                      { 2, member },
                      { 1, member + ", per-note pressure" },
                      { 2, "" },
                      { 1, member },
                      { 2, member },
                  };
                  Rig rig;
                  const int channel = SyntheticDevice::kMpeManagerChannel;
                  for (const bool on : { true, false })
                  {
                      rig.log.clear ();
                      // the app, which has heard no count yet, asks for one channel
                      if (on)
                          rig.sendCi (CiProfileSetOn::make (2, app, dev, SyntheticDevice::kMpeProfile, 1, channel));
                      else
                          rig.sendCi (CiProfileSetOff::make (2, app, dev, SyntheticDevice::kMpeProfile, channel));
                      rig.advance (SyntheticDevice::kReplyDelay);
                      const auto reports = rig.ci (on ? CiType::profileEnabled : CiType::profileDisabled);
                      expectEquals ((int) reports.size (), 1);
                      if (reports.size () == 1)
                          expectEquals (on ? CiProfileEnabled { reports[0] }.numChannels ()
                                           : CiProfileDisabled { reports[0] }.numChannels (),
                                        SyntheticDevice::kMpeChannels);
                      rig.advance (2.0);

                      std::vector<std::pair<int, std::string>> heard;
                      for (auto seq = rig.log.firstSequence (); seq < rig.log.endSequence (); ++seq)
                      {
                          if (rig.log.kind (seq) != scope::RecordKind::packet
                              || rig.log.packet (seq).messageType () != MessageTypes::midi2ChannelVoice)
                              continue;
                          const auto made = rig.log.interpretation (seq);
                          heard.emplace_back (scope::Midi2ChannelVoice { rig.log.packet (seq) }.channel () - channel,
                                              made ? scope::ProfileRegistry::standard ().describe (*made)
                                                   : std::string {});
                      }
                      auto wanted = expected;
                      // once it is off, the same messages say nothing
                      if (! on)
                          for (auto& [offset, words] : wanted)
                              words.clear ();
                      expect (heard == wanted);
                  }
                  rig.log.clear ();
                  rig.advance (60.0);
                  expect (rig.packets ().empty (), "and then it stops");
              });

        test ("a switch of a General MIDI 2 profile is followed by programs, notes and controllers that read as it says",
              [&] ()
              {
                  struct Case
                  {
                      scope::ProfileId profile;
                      int address;
                      /// The channel (from 1) and profile line of each message, empty for one that means nothing.
                      std::vector<std::pair<int, std::string>> heard;
                  };
                  const std::string block { "General MIDI 2 Profile: " };
                  const std::string one { "GM2 Single Channel Profile: " };
                  const Case cases[] {
                      { SyntheticDevice::kGm2Profile, CiDeviceId::functionBlock,
                        { { 1, block + "Acoustic Grand Piano" },
                          { 1, block + "Lead 1a (square 2)" },
                          { 1, block + "Acoustic Grand Piano (bank 79H/09H undefined: 79H/00H)" },
                          { 1, block + "Pitch Bend Sensitivity" },
                          { 1, block + "Reverb Send Level" },
                          { 10, block + "Bass Drum 1" },
                          { 10, block + "Bass Drum 1" },
                          { 10, block + "Power Set" },
                          { 10, block + "Power Snare Drum" },
                          { 10, block + "Power Snare Drum" },
                          { 11, block + "Analog Set" },
                          { 11, block + "Analog CHH 1" },
                          { 11, block + "Analog CHH 1" } } },
                      { SyntheticDevice::kGm2ChannelProfile, SyntheticDevice::kGm2Channel,
                        { { 16, one + "Drawbar Organ" },
                          { 16, one + "Brightness" },
                          { 16, "" },
                          { 16, "" },
                          { 16, "" },
                          { 16, one + "Acoustic Grand Piano" } } },
                  };
                  for (const auto& c : cases)
                  {
                      Rig rig;
                      for (const bool on : { true, false })
                      {
                          rig.log.clear ();
                          if (on)
                              rig.sendCi (CiProfileSetOn::make (2, app, dev, c.profile, 1, c.address));
                          else
                              rig.sendCi (CiProfileSetOff::make (2, app, dev, c.profile, c.address));
                          rig.advance (3.0);

                          std::vector<std::pair<int, std::string>> heard;
                          for (auto seq = rig.log.firstSequence (); seq < rig.log.endSequence (); ++seq)
                          {
                              if (rig.log.kind (seq) != scope::RecordKind::packet
                                  || rig.log.packet (seq).messageType () != MessageTypes::midi2ChannelVoice)
                                  continue;
                              const auto made = rig.log.interpretation (seq);
                              heard.emplace_back (scope::Midi2ChannelVoice { rig.log.packet (seq) }.userChannel (),
                                                  made ? scope::ProfileRegistry::standard ().describe (*made)
                                                       : std::string {});
                          }
                          auto wanted = c.heard;
                          // once it is off, the same messages say nothing
                          if (! on)
                              for (auto& [channel, words] : wanted)
                                  words.clear ();
                          expect (heard == wanted);
                      }
                      rig.log.clear ();
                      rig.advance (60.0);
                      expect (rig.packets ().empty (), "and then it stops");
                  }
              });

        test ("as an Initiator: after the app's Discovery it sends its own, then asks the app about Profiles and PE",
              [&] ()
              {
                  Rig rig;
                  rig.sendCi (CiDiscoveryInquiry::make (2, app, {}, 0, 512));
                  rig.advance (SyntheticDevice::kReplyDelay * 2);
                  const auto discoveries = rig.ci (CiType::discoveryInquiry);
                  expectEquals ((int) discoveries.size (), 1, "its own Discovery, to everyone");
                  if (discoveries.empty ())
                      return;
                  expectEquals (CiDiscoveryInquiry { discoveries[0] }.sourceMuid (), dev);
                  expect (CiDiscoveryInquiry { discoveries[0] }.isBroadcast ());

                  rig.sendCi (CiDiscoveryReply::make (2, app, dev, {}, 0, 512));
                  rig.advance (SyntheticDevice::kReplyDelay);
                  const auto profiles = rig.ci (CiType::profileInquiry);
                  const auto caps     = rig.ci (CiType::peCapabilitiesInquiry);
                  expectEquals ((int) profiles.size (), 1);
                  expectEquals ((int) caps.size (), 1);
                  if (profiles.empty () || caps.empty ())
                      return;
                  expectEquals (CiMessage { profiles[0] }.destMuid (), app);
                  expectEquals (CiMessage { caps[0] }.destMuid (), app);

                  rig.sendCi (CiDiscoveryInquiry::make (2, app, {}, 0, 512));
                  rig.advance (SyntheticDevice::kReplyDelay * 2);
                  expectEquals ((int) rig.ci (CiType::discoveryInquiry).size (), 1, "the app it knows is not discovered again");
                  rig.sendCi (CiDiscoveryInquiry::make (2, app + 1, {}, 0, 512));
                  rig.advance (SyntheticDevice::kReplyDelay * 2);
                  expectEquals ((int) rig.ci (CiType::discoveryInquiry).size (), 2, "the app with a new MUID is");
              });

        test ("a restart invalidates its old MUID, then announces the new one with a Discovery",
              [&] ()
              {
                  Rig rig;
                  rig.device.restart (dev + 7);
                  rig.advance (0.0);
                  const auto invalidates = rig.ci (CiType::invalidateMuid);
                  const auto discoveries = rig.ci (CiType::discoveryInquiry);
                  expectEquals ((int) invalidates.size (), 1);
                  expectEquals ((int) discoveries.size (), 1);
                  if (invalidates.empty () || discoveries.empty ())
                      return;
                  expectEquals (CiInvalidateMuid { invalidates[0] }.targetMuid (), dev);
                  expectEquals (CiInvalidateMuid { invalidates[0] }.sourceMuid (), dev);
                  expectEquals (CiDiscoveryInquiry { discoveries[0] }.sourceMuid (), dev + 7);
                  expect (invalidates[0].sequence < discoveries[0].sequence, "the old MUID goes first");
              });
    }
};

static Test_SyntheticDevice test_SyntheticDevice;
