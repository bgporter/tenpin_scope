// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/ci/management.h"
#include "midi/ci/profile.h"
#include "midi/ci/propertyExchange.h"
#include "midi/midiTypes.h"
#include "midi/profile/test/profileTestHelpers.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex7.h"
#include "midi/ump/sysex8.h"

class Test_Replay : public TestSuite
{
public:
    Test_Replay ()
    : TestSuite ("Replay", "midi")
    {
    }

    /// A capture recorded live, through ingest, with times that move on by a little at every record.
    struct Live
    {
        explicit Live (const scope::ProfileRegistry& registry = scope::ProfileRegistry::standard ())
        : capture { registry }
        {
        }

        scope::Capture capture;
        static constexpr double step { 0.01234 };
        double time { 0.0 };

        template <typename Packets> std::vector<scope::Packet> stamped (const Packets& packets, int endpoint)
        {
            time += step;
            std::vector<scope::Packet> out (packets.begin (), packets.end ());
            for (auto& p : out)
            {
                p.endpointIndex = endpoint;
                p.timestamp     = time;
            }
            return out;
        }
        template <typename Packets> void receive (const Packets& packets, int endpoint = 0)
        {
            for (const auto& p : stamped (packets, endpoint))
                capture.ingest.receive (p);
        }
        void receiveOne (const scope::Packet& packet, int endpoint = 0)
        {
            receive (std::vector<scope::Packet> { packet }, endpoint);
        }
        template <typename Packets> void sendRaw (const Packets& packets, int endpoint = 0)
        {
            for (const auto& p : stamped (packets, endpoint))
                capture.ingest.transmit (p);
        }
        template <typename Packets> void send (scope::Message message, const Packets& packets, int endpoint = 0)
        {
            const auto sent       = stamped (packets, endpoint);
            message.endpointIndex = endpoint;
            message.timestamp     = time;
            capture.ingest.transmit (message, std::span<const scope::Packet> { sent });
        }
        void sendCi (const std::vector<uint8_t>& bytes, int endpoint = 0, int group = 0)
        {
            send (scope::Message { scope::MessageType::ci, group, bytes },
                  scope::makeSysex7Packets (MidiGroup { group + 1 }, bytes), endpoint);
        }
        /// As SendPath records one.
        void sendPe (int ciType, std::string_view data, int maxChunkBytes, int endpoint = 0)
        {
            using namespace scope;
            const PeAddress address { ciType, 2, CiDeviceId::functionBlock, 0x100, 0x200, 3 };
            const auto unsplit = PeMessage::make (R"({"resource":"X-Test"})", data);
            const auto chunks  = splitPeChunks (PeMessage { 0, address, unsplit }, maxChunkBytes);
            const PeMessage whole { 0, address, unsplit };
            const auto payload = PeMessage::makePayload (whole.headerData (), whole.propertyData (),
                                                         static_cast<int> (chunks.size ()));
            std::vector<std::vector<Packet>> packets;
            packets.reserve (chunks.size ());
            std::vector<Ingest::SentPart> parts;
            for (const auto& chunk : chunks)
            {
                scope::Message ci { MessageType::ci, 0, chunk };
                // all sent at once, so all at one time
                if (!packets.empty ())
                    time = parts.front ().message.timestamp - step;
                packets.push_back (stamped (makeSysex7Packets (MidiGroup { 1 }, chunk), endpoint));
                ci.endpointIndex = endpoint;
                ci.timestamp     = time;
                parts.push_back ({ ci, packets.back () });
            }
            PeMessage sent { 0, address, payload };
            sent.endpointIndex = endpoint;
            sent.timestamp     = packets.front ().front ().timestamp;
            capture.ingest.transmit (sent, parts);
        }
    };

    /// The capture saved to disk, read and replayed into \c into.
    void reopen (const scope::Capture& capture, scope::CaptureLog& log, const scope::ProfileRegistry& registry,
                 scope::ProfileTracker::FunctionBlockGroups groups = {})
    {
        juce::ValueTree endpoints { "Endpoints" };
        for (int i = 0; i < 4; ++i)
            endpoints.appendChild (juce::ValueTree { "MidiEndpointProperties", { { "endpointIndex", i } } }, nullptr);
        const juce::TemporaryFile file { ".10-pin" };
        expect (scope::write (scope::snapshotOf (capture, endpoints), file.getFile ()).wasOk ());
        scope::SavedCapture saved;
        const auto result = scope::read (file.getFile (), saved);
        expect (result.wasOk (), result.getErrorMessage ());
        scope::Ingest ingest { log, registry };
        ingest.profileTracker ().setFunctionBlockGroups (std::move (groups));
        scope::replay (saved, ingest);
    }

    /// Every record the same, but for where the log's numbering starts and the rounding of times to a tick.
    void expectSame (const scope::CaptureLog& now, const scope::CaptureLog& was)
    {
        using namespace scope;
        expectEquals ((int) now.size (), (int) was.size ());
        const auto zero = was.empty () ? 0.0 : infoOf (was, was.firstSequence ()).timestamp;
        const auto from = now.empty () ? 0.0 : infoOf (now, now.firstSequence ()).timestamp;
        for (size_t i = 0; i < std::min (now.size (), was.size ()); ++i)
        {
            const auto a    = now.firstSequence () + i;
            const auto b    = was.firstSequence () + i;
            const auto name = "record " + juce::String (i);
            expect (now.kind (a) == was.kind (b), name + " is of another kind");
            if (now.kind (a) != was.kind (b))
                return;
            const auto aInfo = infoOf (now, a);
            const auto bInfo = infoOf (was, b);
            expectEquals (aInfo.endpointIndex, bInfo.endpointIndex, name);
            expect (aInfo.direction == bInfo.direction, name + " has another direction");
            expectWithinAbsoluteError (aInfo.timestamp - from, bInfo.timestamp - zero, 0.0001001, name);
            expect (now.interpretation (a) == was.interpretation (b), name + " is interpreted differently");
            expectEquals (problemsOf (now, a), problemsOf (was, b), name);
            if (now.kind (a) == RecordKind::packet)
            {
                expect (now.packet (a).words () == was.packet (b).words (), name + " has other words");
                continue;
            }
            const auto m = now.message (a);
            const auto n = was.message (b);
            expect (m.type == n.type, name + " is of another type");
            expectEquals (m.group, n.group, name);
            expect (m.incomplete == n.incomplete, name + " is not as complete");
            expect (m.meta == n.meta, name + " has another header");
            expect (std::equal (m.payload.begin (), m.payload.end (), n.payload.begin (), n.payload.end ()),
                    name + " has another payload");
            expectEquals ((int) (m.firstPacket - now.firstSequence ()), (int) (n.firstPacket - was.firstSequence ()), name);
            expectEquals ((int) m.packetCount, (int) n.packetCount, name);
        }
    }
    void expectSameReopened (const Live& live,
                             const scope::ProfileRegistry& registry = scope::ProfileRegistry::standard ())
    {
        scope::CaptureLog log;
        reopen (live.capture, log, registry);
        expectSame (log, live.capture.log);
    }

    static scope::RecordInfo infoOf (const scope::CaptureLog& log, uint64_t seq)
    {
        if (log.kind (seq) == scope::RecordKind::packet)
            return log.packet (seq);
        return log.message (seq);
    }
    static juce::String problemsOf (const scope::CaptureLog& log, uint64_t seq)
    {
        juce::StringArray all;
        for (const auto& problem : log.specProblems (seq))
            all.add (problem.cited ());
        return all.joinIntoString (", ");
    }
    static std::string kinds (const scope::CaptureLog& log)
    {
        std::string s;
        for (auto seq = log.firstSequence (); seq < log.endSequence (); ++seq)
            s += log.kind (seq) == scope::RecordKind::packet ? 'p' : 'm';
        return s;
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        const std::vector<uint8_t> longBytes { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
        const std::string longData (300, 'x');
        const auto note = [] (int channel = 1)
        { return Packet { Midi2NoteOn (1_gr, static_cast<MidiChannel> (channel), 60, 0x8000) }; };
        const auto toPackets = [] (const auto& typed) { return std::vector<Packet> (typed.begin (), typed.end ()); };

        test ("SysEx, MIDI-CI and Property Exchange, received and sent, make the same records",
              [&] ()
              {
                  Live live;
                  live.receiveOne (note ());
                  live.receive (makeSysex7Packets (2_gr, longBytes));
                  live.receive (makeSysex7Packets (1_gr, CiInvalidateMuid::make (2, 0x100, 0x200)));
                  live.send (scope::Message { MessageType::sysex7, 1, longBytes }, makeSysex7Packets (2_gr, longBytes));
                  live.sendCi (CiInvalidateMuid::make (2, 0x100, 0x200));
                  live.sendPe (CiType::peSetPropertyDataInquiry, longData, 100);
                  live.sendPe (CiType::peSetPropertyDataInquiry, "short", 100);
                  live.sendPe (CiType::peGetPropertyDataReply, longData, 100, 1);

                  const auto reply =
                      splitPeChunks (PeMessage { 0, { CiType::peGetPropertyDataReply, 2, CiDeviceId::functionBlock, 1, 2, 3 },
                                                 PeMessage::make (R"({"status":200})", longData) },
                                     100);
                  expect (reply.size () == 3);
                  for (const auto& chunk : reply)
                  {
                      live.receive (makeSysex7Packets (1_gr, chunk), 1);
                      live.receiveOne (note (), 2);
                  }
                  expectSameReopened (live);
              });

        test ("a Property Exchange message sent as MIDI-CI, as a Get is, has no record of its own",
              [&] ()
              {
                  Live live;
                  const PeAddress address { CiType::peGetPropertyDataInquiry, 2, CiDeviceId::functionBlock, 1, 2, 3 };
                  live.sendCi (splitPeChunks (PeMessage { 0, address, PeMessage::make (R"({"resource":"A"})", "") }, 100)[0]);
                  expect (kinds (live.capture.log).substr (0, 3) == "mmp");
                  expectSameReopened (live);
              });

        test ("SysEx 8, Mixed Data Set and text messages make the same records",
              [&] ()
              {
                  Live live;
                  std::vector<uint8_t> bytes (40, 0x55);
                  const auto sysex8 = toPackets (makeSysex8Packets (2_gr, 7, bytes));
                  const auto mds    = makeMixedDataSetPackets (1_gr, 3, 0x1234, 0x0101, 0x0A, 0x0B, bytes);
                  const std::string text { "a project name longer than one packet" };
                  const std::span<const uint8_t> utf8 { reinterpret_cast<const uint8_t*> (text.data ()), text.size () };
                  auto flex = makeFlexDataTextPackets (3_gr, FlexDataStatusBank::metadataText,
                                                       (int) MetadataTextStatus::projectName, text);
                  for (auto& p : flex)
                  {
                      p.address (FlexDataAddress::channel);
                      p.channel (9);
                  }
                  const auto name = makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 4, text);

                  live.send (Sysex8Message { 1, 7, bytes }, sysex8);
                  live.send (MixedDataSetMessage { 0, 3, 0x1234, 0x0101, 0x0A, 0x0B, 1, bytes }, mds);
                  live.send (TextMessage { 2, 9, (int) FlexDataAddress::channel, (int) FlexDataStatusBank::metadataText,
                                           (int) MetadataTextStatus::projectName, utf8 },
                             flex);
                  live.send (TextMessage { StreamStatus::functionBlockNameNotification, 4, utf8 }, name);
                  live.receive (sysex8);
                  live.receive (mds);
                  live.receive (flex);
                  live.receive (name);
                  expectSameReopened (live);
              });

        test ("a message cut off by a pause stays incomplete, and isn't joined to what came after",
              [&] ()
              {
                  Live live;
                  const auto packets = makeSysex7Packets (1_gr, longBytes);
                  live.receiveOne (packets[0]);
                  live.capture.ingest.missed (0);
                  live.receiveOne (packets[1], 0);
                  live.receiveOne (packets[2], 0);
                  live.receive (packets);
                  expect (kinds (live.capture.log) == "pmpppppm");
                  expect (live.capture.log.message (2).incomplete);
                  expectSameReopened (live);
              });

        test ("a request and its reply at the same time keep their order",
              [&] ()
              {
                  Live live;
                  for (int i = 0; i < 3; ++i)
                  {
                      live.sendCi (CiInvalidateMuid::make (2, 0x100, i));
                      live.time -= Live::step;
                      live.receive (makeSysex7Packets (1_gr, CiInvalidateMuid::make (2, 0x300, i)));
                  }
                  expectSameReopened (live);
              });

        test ("raw packets: a message only if they follow each other, never one that is cut or shared",
              [&] ()
              {
                  Live live;
                  const auto packets = toPackets (makeSysex7Packets (1_gr, longBytes));
                  // something in the middle of it, another endpoint's or received
                  live.sendRaw (std::vector { packets[0] });
                  live.sendRaw (std::vector { note () }, 1);
                  live.sendRaw (std::vector { packets[1], packets[2] });
                  // never ended
                  live.sendRaw (std::vector { packets[0] }, 2);
                  expect (kinds (live.capture.log) == "ppppp");
                  expectSameReopened (live);

                  // the known difference: nothing in the file says it was not a message
                  live.sendRaw (packets);
                  CaptureLog log;
                  reopen (live.capture, log, ProfileRegistry::standard ());
                  expect (kinds (log) == "pppppmppp");
              });

        const ProfileId testProfile { 0x7D, 0x00, 0x01, 0x01, 0x01 };
        ProfileRegistry registry;
        registry.add (testProfile, { "Test", ProfileKind::singleChannel,
                                     [] { return std::make_unique<profile_test::EchoInterpreter> (); } });
        const ProfileId blockProfile { 0x7D, 0x00, 0x02, 0x01, 0x01 };
        registry.add (blockProfile, { "Block", ProfileKind::functionBlock,
                                      [] { return std::make_unique<profile_test::EchoInterpreter> (); } });
        const auto report = [&] (Live& live, int endpoint = 0)
        { live.receive (makeSysex7Packets (1_gr, CiProfileEnabled::make (2, 0x100, testProfile, 1, 0)), endpoint); };

        test ("notes are interpreted by a profile enabled before the last clear, until it is forgotten",
              [&] ()
              {
                  Live live { registry };
                  report (live);
                  live.capture.ingest.clear ();
                  live.receiveOne (note (1));
                  expect (live.capture.log.interpretation (live.capture.log.endSequence () - 1).has_value ());
                  live.receiveOne (note (2));
                  live.sendRaw (std::vector { note (1) });
                  live.capture.ingest.missed (0);
                  live.capture.ingest.forgetProfiles (0);
                  live.receiveOne (note (1));
                  expect (!live.capture.log.interpretation (live.capture.log.endSequence () - 1).has_value ());
                  report (live);
                  live.receiveOne (note (1));
                  expect (live.capture.log.interpretation (live.capture.log.endSequence () - 1).has_value ());
                  live.capture.ingest.forgetProfiles (0);
                  expectSameReopened (live, registry);
              });

        test ("a function block's profile covers the groups the saved layout gives it",
              [&] ()
              {
                  const auto groups = [] (int, int) { return std::pair { 0, 4 }; };
                  Live live { registry };
                  live.capture.ingest.profileTracker ().setFunctionBlockGroups (groups);
                  live.receive (makeSysex7Packets (
                      1_gr, CiProfileEnabled::make (2, 0x100, blockProfile, 1, CiDeviceId::functionBlock)));
                  live.capture.ingest.clear ();
                  live.receiveOne (Midi2NoteOn (4_gr, 1_ch, 60, 0x8000));
                  live.receiveOne (Midi2NoteOn (5_gr, 1_ch, 60, 0x8000));
                  expect (live.capture.log.interpretation (live.capture.log.firstSequence ()).has_value ());
                  CaptureLog log;
                  reopen (live.capture, log, registry, groups);
                  expectSame (log, live.capture.log);
              });

        test ("a message under way at the last clear isn't blamed on the device; a broken one after it is",
              [&] ()
              {
                  Live live;
                  const auto packets = makeSysex7Packets (1_gr, longBytes);
                  live.receiveOne (packets[0]);
                  live.capture.ingest.clear ();
                  live.receiveOne (packets[1]);
                  live.receiveOne (packets[2]);
                  live.receiveOne (packets[2]); // an End with no Start
                  expect (problemsOf (live.capture.log, live.capture.log.endSequence () - 1).isNotEmpty ());
                  expectSameReopened (live);
              });

        test ("a replay takes the place of what was recorded",
              [&] ()
              {
                  Live live;
                  live.receiveOne (note ());
                  CaptureLog log;
                  log.append (note ());
                  reopen (live.capture, log, ProfileRegistry::standard ());
                  expectEquals ((int) log.size (), 1);
              });
    }
};

static Test_Replay testReplay;
