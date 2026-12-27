// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "midi/capture/ingest.h"
#include "midi/ci/profile.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/sysex7.h"

class Test_OwnDiscovery : public TestSuite
{
public:
    Test_OwnDiscovery ()
    : TestSuite ("OwnDiscovery", "controller")
    {
    }

    static constexpr int app { 0x123456 };
    static constexpr int device { 0x42 };

    /// A capture with a UMP endpoint (1) and a MIDI 1.0 pair (2 hears it, 3 asks it).
    struct Rig
    {
        scope::CaptureLog log;
        scope::Ingest ingest { log };
        OwnDiscovery own { [] (int endpoint) { return endpoint == 3 ? 2 : endpoint; } };

        bool other (uint64_t from = 0) { return own.hasOtherPacketFrom (log, from); }
        static scope::Packet at (scope::Packet p, int endpoint, double time)
        {
            p.endpointIndex = static_cast<int16_t> (endpoint);
            p.timestamp     = time;
            return p;
        }
        void askStream (int endpoint, double time)
        {
            ingest.transmit (at (scope::EndpointDiscovery (1, 1, true, true, true, true, true), endpoint, time));
            ingest.transmit (at (scope::FunctionBlockDiscovery (0xFF, true, true), endpoint, time));
        }
        void notify (int endpoint, double time)
        {
            ingest.receive (at (scope::DeviceIdentityNotification (0, 3, 6, 1, 1, 0, 0, 1, 0), endpoint, time));
        }
        void note (int endpoint, double time)
        {
            using namespace midi_literals;
            ingest.receive (at (scope::Midi2NoteOn (1_gr, 1_ch, 60, 0x8000), endpoint, time));
        }
        void sendCi (const std::vector<uint8_t>& bytes, int endpoint)
        {
            scope::Message m { scope::MessageType::ci, 0, bytes };
            m.endpointIndex    = static_cast<int16_t> (endpoint);
            const auto typed   = scope::makeSysex7Packets (MidiGroup { 1 }, bytes);
            std::vector<scope::Packet> packets;
            for (const auto& p : typed)
                packets.push_back (at (p, endpoint, 1.0));
            ingest.transmit (m, packets);
        }
        /// Every packet of it, or all but the last.
        void hearCi (const std::vector<uint8_t>& bytes, int endpoint, bool whole = true)
        {
            const auto packets = scope::makeSysex7Packets (MidiGroup { 1 }, bytes);
            const size_t count = packets.size () - (whole ? 0 : 1);
            for (size_t i = 0; i < count; ++i)
                ingest.receive (at (packets[i], endpoint, 1.1));
        }
        static std::vector<uint8_t> inquiry (int from)
        {
            return scope::CiDiscoveryInquiry::make (2, from, {}, 0, 512);
        }
        static std::vector<uint8_t> reply (int to) { return scope::CiDiscoveryReply::make (2, device, to, {}, 0, 512); }
    };

    void runTest () override
    {
        test ("the app's Stream discovery and its answers are its own, on a pair's other port too",
              [&] ()
              {
                  Rig rig;
                  expect (!rig.other ());
                  rig.askStream (1, 1.0);
                  rig.askStream (3, 1.0);
                  rig.notify (1, 1.1);
                  rig.notify (2, 1.2);
                  expect (!rig.other ());
              });

        test ("a Stream notification nobody asked for, or long after, is something else",
              [&] ()
              {
                  Rig rig;
                  rig.notify (1, 0.5);
                  expect (rig.other ());

                  Rig late;
                  late.askStream (1, 1.0);
                  late.notify (1, 1.0 + kNoReplySeconds + 1.0);
                  expect (late.other ());

                  Rig another;
                  another.askStream (1, 1.0);
                  another.notify (2, 1.1);
                  expect (another.other (), "from a device that was not asked");
              });

        test ("the app's MIDI-CI Discovery and the Reply or NAK to it are its own",
              [&] ()
              {
                  Rig rig;
                  rig.sendCi (Rig::inquiry (app), 3);
                  expect (!rig.other ());
                  rig.hearCi (Rig::reply (app), 2);
                  expect (!rig.other ());
                  rig.hearCi (scope::CiNak::make (2, device, app, scope::CiType::discoveryInquiry, 0, 0, {}, "no"), 2);
                  expect (!rig.other ());
              });

        test ("other MIDI-CI counts: a device's own Discovery, a Reply to someone else, and what the app asks next",
              [&] ()
              {
                  Rig discovery;
                  discovery.sendCi (Rig::inquiry (app), 1);
                  discovery.hearCi (Rig::inquiry (device), 1);
                  expect (discovery.other ());

                  Rig toOther;
                  toOther.sendCi (Rig::inquiry (app), 1);
                  toOther.hearCi (Rig::reply (app + 1), 1);
                  expect (toOther.other ());

                  Rig next;
                  next.sendCi (Rig::inquiry (app), 1);
                  next.sendCi (scope::CiProfileInquiry::make (2, app, device), 1);
                  expect (next.other ());
              });

        test ("a note counts, and stays counted whatever discovery follows",
              [&] ()
              {
                  Rig rig;
                  rig.askStream (1, 1.0);
                  rig.note (1, 1.1);
                  expect (rig.other ());
                  rig.notify (1, 1.2);
                  rig.sendCi (Rig::inquiry (app), 1);
                  expect (rig.other ());
                  expect (!rig.other (rig.log.endSequence ()), "but not once saved");
                  rig.hearCi (Rig::reply (app), 1);
                  expect (rig.other (), "read after the reply as well");
              });

        test ("a SysEx message that has not ended counts until it turns out to be a Reply",
              [&] ()
              {
                  Rig rig;
                  rig.sendCi (Rig::inquiry (app), 1);
                  rig.hearCi (Rig::reply (app), 1, false);
                  expect (rig.other ());
                  const auto packets = scope::makeSysex7Packets (MidiGroup { 1 }, Rig::reply (app));
                  rig.ingest.receive (Rig::at (packets.back (), 1, 1.2));
                  expect (!rig.other ());
              });

        test ("a note between the packets of a Reply counts",
              [&] ()
              {
                  Rig rig;
                  rig.sendCi (Rig::inquiry (app), 1);
                  rig.hearCi (Rig::reply (app), 1, false);
                  rig.note (2, 1.15);
                  const auto packets = scope::makeSysex7Packets (MidiGroup { 1 }, Rig::reply (app));
                  rig.ingest.receive (Rig::at (packets.back (), 1, 1.2));
                  expect (rig.other ());
              });

        test ("nothing is left over after a clear",
              [&] ()
              {
                  Rig rig;
                  rig.note (1, 1.0);
                  expect (rig.other ());
                  rig.ingest.clear ();
                  expect (!rig.other ());
                  rig.askStream (1, 2.0);
                  expect (!rig.other ());
              });
    }
};

static Test_OwnDiscovery test_OwnDiscovery;
