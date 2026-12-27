// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "controller/ciConversations.h"
#include "controller/trafficSource.h"
#include "midi/check/ciCheck.h"
#include "midi/check/sequenceCheck.h"
#include "midi/ci/peHeader.h"
#include "midi/ci/propertyExchange.h"
#include <juce_core/juce_core.h>

#include "midi/ci/discovery.h"
#include "midi/ci/profile.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex7.h"
#include "model/requestStatus.h"

/// The conversation with a device over a TrafficSource, its traffic recorded as an Endpoint records it: what the
/// device sends goes into the capture log as RX, and what the conversation sends goes out through a SendPath.
class Test_CiConversationWire : public TestSuite
{
public:
    Test_CiConversationWire ()
    : TestSuite ("CiConversation on the wire", "controller")
    {
    }

    static int StreamStatusOf (const scope::Packet& p) { return scope::Stream (p).status (); }
    /// True if this packet is part of a sysex7 message (what MIDI-CI travels in).
    static bool isSysex7 (const scope::Packet& p) { return p.messageType () == 3; }

    /// A TrafficSource the test fills and inspects.
    struct FakeSource : public TrafficSource
    {
        std::vector<std::pair<scope::Packet, double>> waiting;
        std::vector<scope::Packet> sent;
        bool accept { true };

        void poll (const Receive& receive) override
        {
            for (const auto& [packet, time] : std::exchange (waiting, {}))
                receive (packet, time);
        }
        bool send (std::span<const scope::Packet> packets) override
        {
            if (!accept)
                return false;
            sent.insert (sent.end (), packets.begin (), packets.end ());
            return true;
        }
        void clear () override { waiting.clear (); }
    };

    /// The endpoint index the device's answers arrive on.
    static constexpr int hearing { 1 };

    using StreamSupport = CiConversation::StreamSupport;

    struct Rig
    {
        /**
         * @param heard Where the device's answers come from (and what is sent goes to, unless \c separateOut).
         * @param stream Whether the device answers Stream messages.
         * @param separateOut For a MIDI 1.0 pair: the output port, recorded under endpoint index 2.
         */
        explicit Rig (std::unique_ptr<TrafficSource> heardSource, StreamSupport stream = StreamSupport::yes,
                      std::unique_ptr<TrafficSource> separateOut = nullptr)
        : heard { std::move (heardSource) }
        , output { std::move (separateOut) }
        , sending { output ? 2 : hearing }
        , conversation { props.deviceInfo, hearing, stream,
                         { [this] (std::span<const scope::Packet> p) { return path.send (p); },
                           [this] (const scope::Message& m) { return path.send (m); },
                           [this] (const scope::PeMessage& m, int maxChunkBytes) { return path.send (m, maxChunkBytes); },
                           [this] (const scope::Message& m) { return path.sendClosing (m); },
                           [this] { return online && !paused; } } }
        {
        }

        scope::CaptureLog log;
        scope::Ingest ingest { log };
        CaptureClock clock;
        std::unique_ptr<TrafficSource> heard;
        std::unique_ptr<TrafficSource> output;
        int sending;
        bool paused { false };
        bool online { true };
        /// Runs each time a send records what came in first, after it is recorded.
        std::function<void ()> onFlush;
        SendPath path { ingest, clock, sending,
                        { [this] (std::span<const scope::Packet> p) { return (output ? *output : *heard).send (p); },
                          [this] { return paused; },
                          [this]
                          {
                              poll ();
                              if (onFlush)
                                  onFlush ();
                          },
                          nullptr } };
        MidiEndpointProperties props { juce::ump::EndpointId {} };
        DeviceInfo& info { props.deviceInfo };
        CiConversation conversation;

        /// Records what the device has sent, as its endpoint does: dropped while paused.
        void poll ()
        {
            heard->poll (
                [this] (const scope::Packet& received, double arrivalTime)
                {
                    if (paused)
                        return;
                    auto packet          = received;
                    packet.timestamp     = clock.elapsed (arrivalTime);
                    packet.endpointIndex = hearing;
                    packet.direction     = scope::Direction::rx;
                    ingest.receive (packet);
                });
        }
        /// One controller tick: what came in is recorded, then the conversation runs.
        void tick (double now = DeviceInfo::now ())
        {
            poll ();
            conversation.tick (log, now);
        }

        /// The CI types of the MIDI-CI messages recorded as sent, in order.
        std::vector<int> sentCiTypes () const
        {
            std::vector<int> types;
            for (auto seq = log.firstSequence (); seq < log.endSequence (); ++seq)
            {
                if (log.kind (seq) != scope::RecordKind::message)
                    continue;
                const auto m = log.message (seq);
                if (m.direction == scope::Direction::tx && m.type == scope::MessageType::ci)
                    types.push_back (scope::CiMessage { m }.ciType ());
            }
            return types;
        }
    };

    /// A device on a FakeSource.
    struct FakeRig : Rig
    {
        FakeRig ()
        : Rig { std::make_unique<FakeSource> () }
        {
        }
        FakeSource& source () { return static_cast<FakeSource&> (*heard); }
    };

    /// The two ports of a MIDI 1.0 device: the input that hears it and the output that asks it.
    struct PairRig : Rig
    {
        PairRig ()
        : Rig { std::make_unique<FakeSource> (), StreamSupport::unknown, std::make_unique<FakeSource> () }
        {
        }
        FakeSource& in () { return static_cast<FakeSource&> (*heard); }
        FakeSource& out () { return static_cast<FakeSource&> (*output); }
    };

#if JUCE_DEBUG
    /// The Synthetic Device, its clock moved on 60 ms a tick.
    struct SyntheticRig : Rig
    {
        double deviceTime { 100.0 };
        SyntheticRig ()
        : Rig { std::make_unique<SyntheticDeviceSource> ([this] { return deviceTime; }) }
        {
        }
        void ticks (int times)
        {
            for (int i = 0; i < times; ++i)
            {
                deviceTime += 0.06;
                tick ();
            }
        }
    };
#endif

    /**
     * @brief The app's own endpoint, as another app finds it: what is sent to it is answered by the app's
     * StreamResponder and CiResponder, published with this description, from block 0 and its own MUID.
     */
    struct OwnEndpointSource : public FakeSource
    {
        static constexpr int publishedMuid { 0x0A0B0C0D };
        StreamResponder stream;
        CiResponder ci;
        scope::Sysex7Assembler assembler;
        /// Where its answers arrive: itself, or the input half of a pair as another app lists it.
        FakeSource* answersTo { this };

        explicit OwnEndpointSource (const StreamDescription& self)
        : stream { self }
        , ci { [&]
               {
                   auto d              = appDescription ();
                   d.identity          = self.identity;
                   d.productInstanceId = self.productInstanceId;
                   return d;
               }() }
        {
        }

        bool send (std::span<const scope::Packet> packets) override
        {
            FakeSource::send (packets);
            for (const auto& p : packets)
            {
                for (const auto& answer : stream.answer (p))
                    answersTo->waiting.emplace_back (answer, 1.0);
                assembler.process (p,
                                   [&] (const scope::Message& m)
                                   {
                                       if (m.incomplete || !scope::CiMessage::isCi (m.payload))
                                           return;
                                       for (const auto& reply : ci.answer (m, publishedMuid, 0).replies)
                                           for (const scope::Packet& r : scope::makeSysex7Packets (MidiGroup { reply.group + 1 }, reply.bytes))
                                               answersTo->waiting.emplace_back (r, 1.0);
                                   });
            }
            return true;
        }
    };

    void runTest () override
    {
        using namespace scope;

        test ("refresh sends Endpoint and Function Block discovery, recorded as TX, and marks the query",
              [&] ()
              {
                  FakeRig rig;
                  expect (rig.conversation.refresh ());
                  expectEquals ((int) rig.source ().sent.size (), 2);
                  expect (StreamStatusOf (rig.source ().sent[0]) == StreamStatus::endpointDiscovery);
                  expect (StreamStatusOf (rig.source ().sent[1]) == StreamStatus::functionBlockDiscovery);
                  expect (FunctionBlockDiscovery (rig.source ().sent[1]).functionBlockNumber () == 0xFF);
                  expectEquals ((int) rig.log.size (), 2);
                  expect (rig.log.packet (rig.log.firstSequence ()).direction == Direction::tx);
                  expect (rig.info.queried.get ());
                  expect (rig.info.status () == DeviceInfo::Status::waiting);
              });

        test ("a refused ask is not marked as asked, nor tried again on every tick",
              [&] ()
              {
                  FakeRig rig;
                  rig.source ().accept = false;
                  expect (!rig.conversation.refresh ());
                  expect (!rig.info.queried.get ());

                  rig.info.wanted      = true;
                  rig.source ().accept = true;
                  rig.tick ();
                  expectEquals ((int) rig.source ().sent.size (), 0, "until something changes");
                  rig.conversation.reconnect ();
                  rig.tick ();
                  expectEquals ((int) rig.source ().sent.size (), 2);
              });

        test ("nothing is asked while it can't be sent to, and a new ask forgets the old answer",
              [&] ()
              {
                  FakeRig rig;
                  rig.paused = true;
                  expect (!rig.conversation.refresh ());
                  rig.paused = false;
                  rig.online = false;
                  expect (!rig.conversation.refresh ());
                  expectEquals ((int) rig.source ().sent.size (), 0);
                  expect (!rig.info.queried.get ());

                  rig.online                      = true;
                  rig.info.functionBlock (2).name = "Gone";
                  rig.info.name                   = "Old name";
                  expect (rig.conversation.refresh ());
                  expect (!rig.info.findFunctionBlock (2).has_value ());
                  expectEquals (rig.info.name.get (), juce::String ());
              });

        test ("wanting a device's info asks it on the next tick, once per connection; a Refresh asks again",
              [&] ()
              {
                  FakeRig rig;
                  rig.info.wanted = true;
                  rig.tick ();
                  expectEquals ((int) rig.source ().sent.size (), 2);
                  rig.info.wanted = false;
                  rig.info.wanted = true;
                  rig.tick ();
                  expectEquals ((int) rig.source ().sent.size (), 2);

                  ++rig.info.refresh;
                  expectEquals ((int) rig.source ().sent.size (), 4, "a Refresh asks at once");

                  rig.conversation.reconnect ();
                  rig.tick ();
                  expectEquals ((int) rig.source ().sent.size (), 6, "wanted, so asked again after a reconnect");
              });

        test ("a device wanted while paused is asked once recording resumes",
              [&] ()
              {
                  FakeRig rig;
                  rig.paused      = true;
                  rig.info.wanted = true;
                  rig.tick ();
                  expectEquals ((int) rig.source ().sent.size (), 0);
                  rig.paused = false;
                  rig.conversation.resume (DeviceInfo::now ());
                  rig.tick ();
                  expectEquals ((int) rig.source ().sent.size (), 2);
              });

        test ("received Stream replies fill in the DeviceInfo",
              [&] ()
              {
                  FakeRig rig;
                  rig.conversation.refresh ();
                  rig.source ().waiting = { { EndpointInfoNotification (1, 1, true, 2, true, false, false, false), 1.0 },
                                            { FunctionBlockInfoNotification (true, 0, 3, 0, 3, 0, 1, 2, 16), 1.1 } };
                  rig.tick ();
                  expect (rig.info.hasEndpointInfo.get ());
                  expectEquals (rig.info.numFunctionBlocks.get (), 2);
                  expect (rig.info.findFunctionBlock (0).has_value ());
                  expect (rig.info.status () == DeviceInfo::Status::data);
              });

        test ("the app's own endpoint, discovered by the app's own conversation, shows what any Initiator sees",
              [&] ()
              {
                  StreamDescription self;
                  self.name              = "Bench Scope";
                  self.identity          = appIdentity ("2.3.4");
                  self.productInstanceId = "0123456789ABCDEF";
                  Rig rig { std::make_unique<OwnEndpointSource> (self) };
                  rig.info.wanted = true;
                  for (int i = 0; i < 6; ++i)
                      rig.tick ();

                  auto& info = rig.info;
                  expectEquals (info.name.get (), juce::String ("Bench Scope"));
                  expectEquals (info.productInstanceId.get (), juce::String ("0123456789ABCDEF"));
                  expect (info.hasDeviceIdentity.get ());
                  expectEquals (info.manufacturerId.get (), 0x000306);
                  expectEquals (info.deviceFamily.get (), 1);
                  expectEquals (info.modelNumber.get (), 1);
                  expectEquals (info.softwareRevision.get (), 0x02030400);
                  expectEquals (info.numFunctionBlocks.get (), 1);
                  auto block = info.findFunctionBlock (0);
                  expect (block.has_value ());
                  if (!block)
                      return;
                  expectEquals (block->name.get (), juce::String ("Bench Scope"));
                  expect (block->active.get ());
                  expectEquals (block->firstGroup.get (), 0);
                  expectEquals (block->numGroups.get (), 16);
                  expectEquals (block->midiCiVersion.get (), 2);
                  expect (block->hasCiReply.get (), "MIDI-CI Discovery answered");
                  expectEquals (block->ciMuid.get (), OwnEndpointSource::publishedMuid);
                  expectEquals (block->ciCategories.get (), 0);
              });

        test ("a function block that claims MIDI-CI is sent a Discovery Inquiry on its first group, once",
              [&] ()
              {
                  FakeRig rig;
                  rig.conversation.refresh ();
                  const auto streamPackets = rig.source ().sent.size ();

                  rig.source ().waiting = { { FunctionBlockInfoNotification (true, 0, 3, 0, 3, 2, 1, 2, 16), 1.0 } };
                  rig.tick ();
                  // the inquiry is 30 bytes of sysex, which is five 6-byte packets
                  expectEquals ((int) rig.source ().sent.size () - (int) streamPackets, 5);
                  expect (isSysex7 (rig.source ().sent.back ()));
                  expectEquals (rig.source ().sent.back ().group (), 2);
                  expect (rig.info.findFunctionBlock (0)->discoveryRequest ().wentOut ());

                  rig.tick ();
                  expectEquals ((int) rig.source ().sent.size () - (int) streamPackets, 5);
              });

        test ("Discovery, then a Profile Inquiry, then the profiles: a block that does Profiles is asked all the way",
              [&] ()
              {
                  FakeRig rig;
                  rig.conversation.refresh ();
                  rig.source ().waiting = { { FunctionBlockInfoNotification (true, 0, 3, 0, 3, 0, 1, 2, 16), 1.0 } };
                  rig.tick ();

                  const auto reply = CiDiscoveryReply::make (2, 0x0ABCDEF, appMuid (), CiDeviceIdentity {},
                                                             CiCategory::profileConfiguration, 512, 0, 0);
                  for (const auto& p : makeSysex7Packets (MidiGroup { 1 }, reply))
                      rig.source ().waiting.push_back ({ p, 1.2 });
                  rig.tick ();
                  expect (rig.info.findFunctionBlock (0)->profileRequest ().wentOut ());

                  const std::array<ProfileId, 1> on { ProfileId { 0x7E, 1, 2, 3, 4 } };
                  for (const auto& p : makeSysex7Packets (MidiGroup { 1 },
                                                          CiProfileInquiryReply::make (2, 0x0ABCDEF, appMuid (), on, {})))
                      rig.source ().waiting.push_back ({ p, 1.4 });
                  rig.tick ();

                  auto block = rig.info.findFunctionBlock (0);
                  expect (block->profileStatus (DeviceInfo::now ()) == FeatureStatus::data);
                  expectEquals ((int) block->profiles ().size (), 1);
                  expect (block->profiles ().front ().enabled.get ());
                  const std::vector<int> asked { CiType::discoveryInquiry, CiType::profileInquiry };
                  expect (rig.sentCiTypes () == asked);
              });

        test ("no MIDI-CI Discovery goes out while recording is paused, and does once it is not",
              [&] ()
              {
                  FakeRig rig;
                  rig.conversation.refresh ();
                  rig.paused         = true;
                  auto late          = rig.info.functionBlock (2);
                  late.hasInfo       = true;
                  late.active        = true;
                  late.midiCiVersion = 2;
                  const auto before  = rig.source ().sent.size ();
                  rig.tick ();
                  expectEquals ((int) rig.source ().sent.size (), (int) before);
                  rig.paused = false;
                  rig.tick ();
                  expect (rig.source ().sent.size () > before);
              });

        /// The device, asked and answered as far as its ResourceList, with a subscription it accepted as "s1".
        auto subscribed = [&] (Rig& rig)
        {
            rig.conversation.refresh ();
            auto block          = rig.info.functionBlock (0);
            block.hasInfo       = true;
            block.active        = true;
            block.numGroups     = 1;
            block.midiCiVersion = 2;
            block.discoveryRequest ().sent (DeviceInfo::now ());
            block.hasCiReply    = true;
            block.ciMuid        = 0x42;
            block.ciCategories  = CiCategory::propertyExchange;
            block.capabilitiesRequest ().sent (DeviceInfo::now ());
            block.hasPeReply    = true;
            block.listRequest ().sent (DeviceInfo::now (), 0);
            block.listRequest ().answered ();
            block.hasResourceList = true;
            auto r         = block.resource ("CurrentMode");
            r.canGet       = false;
            r.canSubscribe = true;
            r.requestSubscribe (true, DeviceInfo::now ());
            r.subscription ()->sent (DeviceInfo::now (), 1);
            r.subscription ()->answered (200, {}, "s1");
            return *r.subscription ();
        };

        test ("with the path closed, an ordinary send is refused and the ends of a pause go out, recorded; resuming starts them again",
              [&] ()
              {
                  FakeRig rig;
                  auto sub = subscribed (rig);
                  rig.paused = true;
                  expect (!rig.conversation.refresh (), "an ordinary send is refused");
                  rig.conversation.pause ();
                  expect (rig.sentCiTypes () == std::vector<int> { CiType::peSubscriptionInquiry }, "the end went out, recorded");
                  expect (sub.suspended.get ());
                  expect (!sub.active.get ());

                  rig.paused = false;
                  rig.conversation.resume (DeviceInfo::now ());
                  expect (sub.subscribeRequest ().isPending () && sub.isStart (), "a start to send");
                  rig.tick ();
                  expectEquals ((int) rig.sentCiTypes ().size (), 2, "the start went out");
                  expect (sub.subscribeRequest ().isOut ());
              });

        test ("closing sends an end for each subscription and forgets them, even with the path closed",
              [&] ()
              {
                  FakeRig rig;
                  subscribed (rig);
                  rig.online = false;
                  rig.conversation.close ();
                  expect (rig.sentCiTypes () == std::vector<int> { CiType::peSubscriptionInquiry });
                  expect (rig.info.subscriptions ().empty ());
              });

        test ("a MIDI 1.0 device has a block made up for it, is probed with Stream discovery and asked through its output",
              [&] ()
              {
                  PairRig rig;
                  expect (rig.conversation.refresh ());
                  expect (rig.info.queried.get ());
                  expectEquals ((int) rig.out ().sent.size (), 2, "Endpoint and Function Block discovery, in case it answers");
                  if (rig.out ().sent.size () == 2)
                  {
                      expectEquals (StreamStatusOf (rig.out ().sent[0]), (int) StreamStatus::endpointDiscovery);
                      expectEquals (StreamStatusOf (rig.out ().sent[1]), (int) StreamStatus::functionBlockDiscovery);
                  }
                  auto block = rig.info.findFunctionBlock (0);
                  expect (block.has_value ());
                  expect (block->ciAssumed.get ());
                  expectEquals (block->midi1.get (), (int) FunctionBlockInfo::midi1Unrestricted);

                  rig.tick ();
                  expect (rig.out ().sent.size () > 2);
                  expect (rig.out ().sent.size () > 2 && isSysex7 (rig.out ().sent[2]));
                  expectEquals ((int) rig.in ().sent.size (), 0, "the input never sends");
                  expect (block->ciStatus (DeviceInfo::now ()) == CiStatus::waiting);

                  const auto reply = CiDiscoveryReply::make (1, 0x0000042, appMuid (), CiDeviceIdentity {},
                                                             CiCategory::profileConfiguration, 512);
                  for (const auto& p : makeSysex7Packets (MidiGroup { 1 }, reply))
                      rig.in ().waiting.push_back ({ p, 2.0 });
                  rig.tick ();
                  expect (block->hasCiReply.get (), "what the input hears is the device's answer");
                  expectEquals (block->ciMuid.get (), 0x0000042);
                  expect (rig.info.status () == DeviceInfo::Status::data);
              });

        test ("a MIDI 1.0 device listed as one endpoint is asked with MIDI-CI only, never with Stream messages",
              [&] ()
              {
                  expect (streamSupportOf (DeviceKind::ump, false) == StreamSupport::yes);
                  expect (streamSupportOf (DeviceKind::midi1Paired, false) == StreamSupport::unknown);
                  expect (streamSupportOf (DeviceKind::midi1Single, false) == StreamSupport::no);
                  expect (streamSupportOf (DeviceKind::midi1Single, true) == StreamSupport::unknown,
                          "two ports may be the halves of a UMP Endpoint");

                  Rig rig { std::make_unique<FakeSource> (), StreamSupport::no };
                  auto& source = static_cast<FakeSource&> (*rig.heard);
                  expect (rig.conversation.refresh ());
                  expectEquals ((int) source.sent.size (), 0, "no Stream discovery");
                  auto block = rig.info.findFunctionBlock (0);
                  expect (block.has_value () && block->ciAssumed.get ());

                  rig.tick ();
                  expect (!source.sent.empty (), "MIDI-CI Discovery");
                  for (const auto& p : source.sent)
                      expect (isSysex7 (p));
                  expect (block->ciStatus (DeviceInfo::now ()) == CiStatus::waiting);
                  expect (rig.info.protocol () == DeviceInfo::Protocol::undecided, "still waiting");

                  const auto late = DeviceInfo::now () + kNoReplySeconds + 1.0;
                  expect (rig.info.protocol (late) == DeviceInfo::Protocol::midi1, "it answered nothing");

                  // MIDI-CI over a byte stream makes it a MIDI 2.0 device
                  const auto reply = CiDiscoveryReply::make (1, 0x0000042, appMuid (), CiDeviceIdentity {},
                                                             CiCategory::profileConfiguration, 512);
                  for (const auto& p : makeSysex7Packets (MidiGroup { 1 }, reply))
                      source.waiting.push_back ({ p, 2.0 });
                  rig.tick ();
                  expect (rig.info.protocol (late) == DeviceInfo::Protocol::midi2);
              });

        test ("a UMP endpoint that ignores Stream discovery is tried with MIDI-CI, and is MIDI 1.0 if it ignores that too",
              [&] ()
              {
                  FakeRig rig;
                  const double start = DeviceInfo::now ();
                  expect (rig.conversation.refresh ());
                  rig.tick (start);
                  expectEquals ((int) rig.source ().sent.size (), 2, "Stream discovery only, so far");
                  expect (rig.info.protocol (start) == DeviceInfo::Protocol::undecided);

                  const double late = DeviceInfo::now () + kNoReplySeconds + 1.0;
                  expect (rig.info.protocol (late) == DeviceInfo::Protocol::undecided, "MIDI-CI not tried yet");
                  rig.tick (late);
                  expect (rig.source ().sent.size () > 2 && isSysex7 (rig.source ().sent[2]), "MIDI-CI Discovery");
                  expect (rig.info.protocol (late) == DeviceInfo::Protocol::undecided);
                  expect (rig.info.protocol (late + kNoReplySeconds + 1.0) == DeviceInfo::Protocol::midi1);
              });

        test ("a device that has only connected is asked what it is, and for its profiles only once it is wanted",
              [&] ()
              {
                  Rig rig { std::make_unique<FakeSource> (), StreamSupport::no };
                  auto& source = static_cast<FakeSource&> (*rig.heard);
                  rig.tick ();
                  expect (source.sent.empty (), "not connected yet");
                  rig.info.identify = true;
                  rig.tick ();
                  const std::vector<int> discoveryOnly { CiType::discoveryInquiry };
                  expect (rig.sentCiTypes () == discoveryOnly);

                  const auto reply = CiDiscoveryReply::make (1, 0x0000042, appMuid (), CiDeviceIdentity {},
                                                             CiCategory::profileConfiguration, 512);
                  for (const auto& p : makeSysex7Packets (MidiGroup { 1 }, reply))
                      source.waiting.push_back ({ p, 2.0 });
                  rig.tick ();
                  rig.tick ();
                  expect (rig.info.protocol () == DeviceInfo::Protocol::midi2);
                  expect (rig.sentCiTypes () == discoveryOnly, "nothing more");

                  rig.info.wanted = true;
                  rig.tick ();
                  expectEquals ((int) rig.sentCiTypes ().size (), 2, "its profiles, without another Discovery");

                  // asked again on the next connection
                  rig.info.wanted = false;
                  rig.conversation.reconnect ();
                  rig.tick ();
                  expectEquals ((int) rig.sentCiTypes ().size (), 3);
              });

        test ("a pair that answers Stream discovery (a MIDI 2.0 endpoint listed as two halves) is learned like one",
              [&] ()
              {
                  StreamDescription self;
                  self.name              = "Bench Scope";
                  self.identity          = appIdentity ("2.3.4");
                  self.productInstanceId = "0123456789ABCDEF";
                  auto in     = std::make_unique<FakeSource> ();
                  auto out    = std::make_unique<OwnEndpointSource> (self);
                  out->answersTo = in.get ();
                  Rig rig { std::move (in), StreamSupport::unknown, std::move (out) };
                  rig.info.wanted = true;
                  for (int i = 0; i < 6; ++i)
                      rig.tick ();

                  auto& info = rig.info;
                  expect (info.hasEndpointInfo.get ());
                  expectEquals (info.name.get (), juce::String ("Bench Scope"));
                  expectEquals (info.productInstanceId.get (), juce::String ("0123456789ABCDEF"));
                  expectEquals (info.manufacturerId.get (), 0x000306);
                  auto block = info.findFunctionBlock (0);
                  expect (block.has_value ());
                  if (!block)
                      return;
                  expectEquals (block->numGroups.get (), 16, "the block it says it has, not the one made up");
                  expect (!block->ciAssumed.get ());
                  expect (block->hasCiReply.get ());
                  expectEquals (block->ciMuid.get (), OwnEndpointSource::publishedMuid);
                  expectEquals ((int) info.functionBlocks ().size (), 1);
              });

        test ("when sending runs the receive path, each request still goes out once",
              [&] ()
              {
                  PairRig rig;
                  // the device answers Discovery at once, and whatever records what came in runs the conversation
                  bool answered = false;
                  rig.onFlush   = [&]
                  {
                      auto block = rig.info.findFunctionBlock (0);
                      if (!answered && block && block->discoveryRequest ().wentOut ())
                      {
                          answered = true;
                          const auto reply = CiDiscoveryReply::make (1, 0x42, appMuid (), CiDeviceIdentity {},
                                                                     CiCategory::profileConfiguration
                                                                         | CiCategory::propertyExchange,
                                                                     512);
                          for (const auto& p : makeSysex7Packets (MidiGroup { 1 }, reply))
                              rig.in ().waiting.push_back ({ p, 2.0 });
                      }
                      rig.tick ();
                  };
                  rig.info.wanted = true;
                  for (int i = 0; i < 5; ++i)
                      rig.tick ();
                  const auto types = rig.sentCiTypes ();
                  for (const int type : { CiType::discoveryInquiry, CiType::profileInquiry, CiType::peCapabilitiesInquiry })
                      expectEquals ((int) std::count (types.begin (), types.end (), type), 1, juce::String (type));
              });

#if JUCE_DEBUG
        test ("on a Synthetic Device, the app fills in the Properties, sets a value and follows a subscription, as with hardware",
              [&] ()
              {
                  SyntheticRig rig;
                  auto& info = rig.info;
                  rig.info.wanted = true;
                  rig.ticks (60);
                  expectEquals (info.name.get (), juce::String ("Synthetic Device"));
                  auto block = info.findFunctionBlock (0);
                  expect (block.has_value () && block->hasResourceList.get ());
                  if (!block)
                      return;
                  for (const auto* name : { "DeviceInfo", "CurrentMode", "X-Settings", "X-PatchNames" })
                  {
                      auto r = block->findResource (name);
                      expect (r && r->hasReply.get () && r->status.get () == 200, name);
                  }
                  auto names = block->findResource ("X-PatchNames");
                  expect (names && names->text.get ().contains ("200 "), "the whole list, joined from its chunks");

                  auto mode = *block->findResource ("CurrentMode");
                  expect (mode.requestSet ("\"drum\"", false, "ASCII", DeviceInfo::now ()));
                  rig.ticks (10);
                  expect (mode.setStatus (DeviceInfo::now ()) != SetStatus::rejected, mode.setRequest ().failure ());
                  expect (mode.text.get ().contains ("drum"), "read again after the Set: " + mode.text.get ());

                  auto settings = *block->findResource ("X-Settings");
                  expect (settings.requestSubscribe (true, DeviceInfo::now ()));
                  rig.ticks (5);
                  expect (settings.isSubscribed ());
                  rig.ticks (static_cast<int> (SyntheticDevice::kSettingsPeriod / 0.06) + 2);
                  const auto value = juce::JSON::parse (settings.body.get ().toString ());
                  expectEquals (static_cast<int> (value.getProperty ("volume", {})), 107, "the partial update arrived");
              });
#endif
#if JUCE_DEBUG
        test ("on a Synthetic Device, the Profiles fill in, switch from their own addresses, and a rejected switch reads as one",
              [&] ()
              {
                  SyntheticRig rig;
                  auto& info      = rig.info;
                  const auto tick = [&] (int times) { rig.ticks (times); };

                  expect (rig.conversation.refresh ());
                  tick (60);
                  auto block = info.findFunctionBlock (0);
                  expect (block.has_value () && block->supportsProfiles () && block->hasProfileReply.get ());
                  if (!block)
                      return;
                  expectEquals ((int) block->profiles ().size (), 11);
                  if (block->profiles ().size () != 11)
                      return;
                  auto channel = block->profile (SyntheticDevice::kChannelProfile, 0);
                  auto onBlock = block->profile (SyntheticDevice::kBlockProfile, CiDeviceId::functionBlock);
                  auto fixed   = block->profile (SyntheticDevice::kFixedProfile, CiDeviceId::functionBlock);
                  expect (!channel.enabled.get ());
                  expect (onBlock.enabled.get ());
                  expect (!fixed.enabled.get ());

                  // switching each one that can be switched, on then off, is reported back from its own address
                  for (auto* p : { &channel, &onBlock })
                  {
                      const bool wasOn = p->enabled.get ();
                      for (const bool on : { !wasOn, wasOn })
                      {
                          expect (p->requestSwitch (on, DeviceInfo::now ()));
                          tick (5);
                          expect (p->switchStatus (DeviceInfo::now ()) == SwitchStatus::idle, requestStatus::profileSwitchLine (*p, DeviceInfo::now ()).text);
                          expect (p->enabled.get () == on);
                      }
                  }
                  expectEquals (channel.channels.get (), 1, "a channel's profile is one channel wide");

                  // the one that cannot be switched says so at once, not after the wait runs out
                  expect (fixed.requestSwitch (true, DeviceInfo::now ()));
                  tick (5);
                  expect (fixed.switchStatus (DeviceInfo::now ()) == SwitchStatus::rejected);
                  expectEquals (requestStatus::profileSwitchLine (fixed, DeviceInfo::now ()).text, juce::String ("Rejected: the device kept it off"));
                  expect (!fixed.enabled.get ());
                  expectEquals ((int) block->profiles ().size (), 11, "every report came from a profile's own address");
              });
#endif

#if JUCE_DEBUG
        test ("neither the app nor a Synthetic Device sends a spec problem, but for its X-Quirks resource",
              [&] ()
              {
                  SyntheticRig rig;
                  rig.info.wanted = true;
                  rig.ticks (60);
                  auto block = rig.info.findFunctionBlock (0);
                  expect (block.has_value () && block->supportsProfiles ());
                  if (!block)
                      return;
                  auto channel = block->profile (SyntheticDevice::kChannelProfile, 0);
                  expect (channel.requestSwitch (true, DeviceInfo::now ()));
                  rig.ticks (5);

                  int sent = 0, received = 0, headersSent = 0, headersReceived = 0;
                  // the log has what the device's traffic showed across packets; the app's is followed here
                  scope::SequenceCheck appSequence;
                  for (auto seq = rig.log.firstSequence (); seq < rig.log.endSequence (); ++seq)
                  {
                      for (const auto& problem : rig.log.specProblems (seq))
                          expect (false, "the device: " + problem.cited ());
                      if (rig.log.kind (seq) != scope::RecordKind::message)
                      {
                          if (const auto packet = rig.log.packet (seq); packet.direction == Direction::tx)
                              for (const auto& problem : appSequence.hear (packet).problems)
                                  expect (false, "the app: " + problem.cited ());
                          continue;
                      }
                      const auto message = rig.log.message (seq);
                      for (const auto& problem : scope::assembledSpecProblems (message))
                          expect (false, problem.cited ());
                      if (message.type != scope::MessageType::ci)
                          continue;
                      if (message.direction == Direction::tx)
                          for (const auto& problem : appSequence.hear (message))
                              expect (false, "the app: " + problem.cited ());
                      ++(message.direction == Direction::tx ? sent : received);
                      // a Property Exchange header is all in the first chunk
                      const scope::CiPeData chunk { message };
                      if (chunk.ciType () >= scope::CiType::peGetPropertyDataInquiry
                          && chunk.ciType () <= scope::CiType::peSubscriptionReply && chunk.chunkNumber () == 1)
                      {
                          ++(message.direction == Direction::tx ? headersSent : headersReceived);
                          const auto payload = scope::PeMessage::makePayload (chunk.headerData (), {}, 1);
                          scope::PeAddress address;
                          address.ciType = chunk.ciType ();
                          for (const auto& problem : scope::peSpecProblems (scope::PeMessage { 0, address, payload }))
                              expect (message.direction == Direction::rx
                                          && problem.what == "\"cacheTime\" is a string, not a number",
                                      juce::String (message.direction == Direction::tx ? "the app: " : "the device: ")
                                          + juce::String::fromUTF8 (
                                              reinterpret_cast<const char*> (chunk.headerData ().data ()),
                                              static_cast<int> (chunk.headerData ().size ()))
                                          + " " + problem.cited ());
                      }
                      for (const auto& problem : scope::ciSpecProblems (message))
                          expect (false, juce::String (message.direction == Direction::tx ? "the app, " : "the device, ")
                                             + "type " + juce::String::toHexString (scope::CiMessage { message }.ciType ())
                                             + ": " + problem.cited ());
                  }
                  expect (sent > 5 && received > 5, juce::String (sent) + " sent, " + juce::String (received) + " received");
                  expect (headersSent > 0 && headersReceived > 0, juce::String (headersSent) + " PE headers sent, "
                                                                       + juce::String (headersReceived) + " received");
              });
#endif

#if JUCE_DEBUG
        test ("on a Synthetic Device, X-ProgramList's links give X-Program its resIds, each read, set and subscribed to by itself",
              [&] ()
              {
                  SyntheticRig rig;
                  auto& info      = rig.info;
                  const auto tick = [&] (int times) { rig.ticks (times); };

                  rig.conversation.refresh ();
                  tick (60);
                  auto block = info.findFunctionBlock (0);
                  auto programs = block ? block->findResource ("X-Program") : std::nullopt;
                  expect (programs.has_value ());
                  if (!programs)
                      return;
                  const auto ids = programs->resIds ();
                  expectEquals ((int) ids.size (), kPePageSize, "the links on the list's first page");
                  if (ids.size () < 4)
                      return;
                  expectEquals (ids[0].resId.get (), juce::String ("p01"));
                  expectEquals (ids[1].resId.get (), juce::String ("p02"), "from \"links\"");
                  expect (ids[0].title.get ().isNotEmpty ());
                  for (auto id : ids)
                      expect (!id.getRequest ().wentOut (), "nothing read because it was found");

                  auto p03 = ids[2];
                  p03.want ();
                  tick (5);
                  expect (p03.hasReply.get () && p03.status.get () == 200);
                  expect (p03.text.get ().contains ("cutoff"), p03.text.get ());

                  auto unknown = *programs->addTypedResId ("p999");
                  unknown.want ();
                  tick (5);
                  expectEquals (unknown.status.get (), 404);

                  expect (p03.requestSet (R"({"/volume":1})", true, "ASCII", DeviceInfo::now ()));
                  tick (10);
                  expectEquals (static_cast<int> (juce::JSON::parse (p03.body.get ().toString ()).getProperty ("volume", {})), 1,
                                "read again after the Set");

                  auto p04 = ids[3];
                  p04.want ();
                  expect (p04.requestSubscribe (true, DeviceInfo::now ()));
                  tick (5);
                  expect (p04.isSubscribed ());
                  const auto before = juce::JSON::parse (p04.body.get ().toString ()).getProperty ("volume", {});
                  tick (static_cast<int> (SyntheticDevice::kProgramPeriod / 0.06) + 2);
                  const auto after = juce::JSON::parse (p04.body.get ().toString ()).getProperty ("volume", {});
                  expect (before != after, "the partial update arrived");
                  expectEquals (static_cast<int> (juce::JSON::parse (p03.body.get ().toString ()).getProperty ("volume", {})), 1,
                                "on that resId alone");
              });
#endif

#if JUCE_DEBUG
        test ("on a Synthetic Device, X-ProgramList is read a page at a time; a Refresh goes back to its first page",
              [&] ()
              {
                  SyntheticRig rig;
                  auto& info      = rig.info;
                  const auto tick = [&] (int times) { rig.ticks (times); };
                  const auto find = [&] (const char* name) { return info.findFunctionBlock (0)->findResource (name); };
                  const auto readOf = [] (ResourceInfo& r)
                  { return juce::String (r.entriesRead.get ()) + " of " + juce::String (r.totalCount.get ()); };

                  rig.conversation.refresh ();
                  tick (60);
                  auto list = find ("X-ProgramList");
                  expect (list.has_value ());
                  if (!list)
                      return;
                  expectEquals (readOf (*list), juce::String ("50 of 128"));
                  expectEquals ((int) find ("X-Program")->resIds ().size (), 50);
                  find ("X-Program")->addTypedResId ("p101");

                  expect (list->requestReadMore ());
                  tick (10);
                  expectEquals (readOf (*list), juce::String ("100 of 128"));
                  expectEquals ((int) find ("X-Program")->resIds ().size (), 101, "with p101, typed");
                  const auto value = juce::JSON::parse (list->body.get ().toString ());
                  expectEquals (value[50]["title"].toString (), value[50].hasProperty ("link")
                                                                    ? value[50]["link"][0]["title"].toString ()
                                                                    : value[50]["links"][0]["title"].toString (),
                                "entries 51 on follow the first 50, in order");

                  expect (list->requestReadMore ());
                  tick (10);
                  expectEquals (readOf (*list), juce::String ("128 of 128"));
                  expect (!list->canReadMore (), "Read more is gone");
                  auto programs = *find ("X-Program");
                  expectEquals ((int) programs.resIds ().size (), 128);

                  // a subscribed resId linked only from a later page (and p101, typed before its page was read)
                  auto p120 = *programs.findResId ("p120");
                  p120.want ();
                  expect (p120.requestSubscribe (true, DeviceInfo::now ()));
                  tick (10);
                  expect (p120.isSubscribed ());

                  rig.conversation.refresh ();
                  tick (60);
                  auto again = find ("X-ProgramList");
                  expect (again.has_value ());
                  if (!again)
                      return;
                  expectEquals (readOf (*again), juce::String ("50 of 128"), "the first page");
                  auto programsAgain = *find ("X-Program");
                  expectEquals ((int) programsAgain.resIds ().size (), 52, "the first page's links, and the two that stay");
                  expect (programsAgain.findResId ("p101").has_value ());
                  expect (programsAgain.findResId ("p120").has_value () && programsAgain.findResId ("p120")->isSubscribed ());
                  expect (!programsAgain.findResId ("p51").has_value (), "linked only from a page not read again");
              });
#endif

    }
};

static Test_CiConversationWire test_CiConversationWire;
