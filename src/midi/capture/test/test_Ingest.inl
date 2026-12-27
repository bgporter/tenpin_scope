// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_Ingest : public TestSuite
{
public:
    Test_Ingest ()
    : TestSuite ("Ingest", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        auto onEndpoint = [] (const auto& typed, int endpoint)
        {
            std::vector<Packet> out;
            for (const auto& t : typed)
            {
                Packet p { t };
                p.endpointIndex = endpoint;
                out.push_back (p);
            }
            return out;
        };
        auto packetsFor = [onEndpoint] (std::span<const uint8_t> bytes, int endpoint)
        { return onEndpoint (makeSysex7Packets (1_gr, bytes), endpoint); };
        auto kinds = [] (const CaptureLog& log)
        {
            std::string s;
            for (auto seq = log.firstSequence (); seq < log.endSequence (); ++seq)
                s += log.kind (seq) == RecordKind::packet ? 'p' : 'm';
            return s;
        };
        /// The bytes \c first to \c last.
        auto counted = [] (int first, int last)
        {
            std::vector<uint8_t> v;
            for (int i = first; i <= last; ++i)
                v.push_back (static_cast<uint8_t> (i));
            return v;
        };
        auto bytesOf = [] (const scope::Message& m) { return std::vector<uint8_t> (m.payload.begin (), m.payload.end ()); };
        /// The message records in the log, oldest first.
        auto messagesIn = [] (const CaptureLog& log)
        {
            std::vector<std::pair<uint64_t, scope::Message>> found;
            for (auto seq = log.firstSequence (); seq < log.endSequence (); ++seq)
                if (log.kind (seq) == RecordKind::message)
                    found.emplace_back (seq, log.message (seq));
            return found;
        };

        test ("received packets are recorded, then the message they complete",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const std::vector<uint8_t> bytes { 1, 2, 3, 4, 5, 6, 7, 8 };
                  for (const auto& p : packetsFor (bytes, 2))
                      ingest.receive (p);
                  expect (kinds (log) == "ppm");
                  expect (log.packet (1).direction == Direction::rx);
                  expectEquals (log.packet (1).endpointIndex, 2);
                  const auto m = log.message (3);
                  expect (m.type == MessageType::sysex7);
                  expectEquals ((int) m.firstPacket, 1);
                  expectEquals ((int) m.packetCount, 2);
                  expectEquals (m.endpointIndex, 2);
                  expect (std::vector<uint8_t> (m.payload.begin (), m.payload.end ()) == bytes);
              });

        test ("received MIDI-CI sysex is recorded as its SysEx 7 message, then as a CI message",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const auto bytes = CiInvalidateMuid::make (1, 0x100, 0x200);
                  const auto packets = packetsFor (bytes, 0);
                  for (const auto& p : packets)
                      ingest.receive (p);
                  expect (kinds (log) == std::string (packets.size (), 'p') + "mm");
                  const auto sysex = log.message (log.endSequence () - 2);
                  const auto ci    = log.message (log.endSequence () - 1);
                  expect (sysex.type == MessageType::sysex7);
                  expect (ci.type == MessageType::ci);
                  expectEquals (CiInvalidateMuid (ci).targetMuid (), 0x200);
                  for (const auto& m : { sysex, ci })
                  {
                      expect (std::vector<uint8_t> (m.payload.begin (), m.payload.end ()) == bytes);
                      expectEquals ((int) m.firstPacket, 1);
                      expectEquals ((int) m.packetCount, (int) packets.size ());
                  }
              });

        test ("each endpoint is assembled separately",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const std::vector<uint8_t> a { 1, 1, 1, 1, 1, 1, 1 };
                  const std::vector<uint8_t> b { 2, 2, 2, 2, 2, 2, 2 };
                  const auto pa = packetsFor (a, 0);
                  const auto pb = packetsFor (b, 1);
                  ingest.receive (pa[0]);
                  ingest.receive (pb[0]);
                  ingest.receive (pa[1]);
                  ingest.receive (pb[1]);
                  expect (kinds (log) == "pppmpm");
                  expect (log.message (4).payload[0] == 1);
                  expect (!log.message (4).incomplete);
                  expect (log.message (6).payload[0] == 2);
                  expectEquals (log.message (6).endpointIndex, 1);
              });

        test ("a sent message is recorded first, then its packets, and is not reassembled",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const std::vector<uint8_t> bytes { 1, 2, 3, 4, 5, 6, 7, 8 };
                  Sysex7Message m { 0, bytes };
                  m.endpointIndex = 3;
                  ingest.transmit (m, packetsFor (bytes, 3));
                  expect (kinds (log) == "mpp");
                  const auto back = log.message (1);
                  expect (back.direction == Direction::tx);
                  expectEquals ((int) back.firstPacket, 2);
                  expectEquals ((int) back.packetCount, 2);
                  expect (log.packet (2).direction == Direction::tx);
                  expectEquals (log.packet (3).endpointIndex, 3);
              });

        test ("the chunks of a PE message are joined after the CI message of the last chunk",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const auto c1 = CiPeGetPropertyDataReply::make (2, 0x100, 0x200, 1, "{}", 2, 1, "ab");
                  const auto c2 = CiPeGetPropertyDataReply::make (2, 0x100, 0x200, 1, "", 2, 2, "cd");
                  const auto p1 = packetsFor (c1, 1);
                  const auto p2 = packetsFor (c2, 1);
                  for (const auto& p : p1)
                      ingest.receive (p);
                  expect (kinds (log).ends_with ("pmm")); // chunk 1: its packets, its SysEx 7 and its CI message
                  for (const auto& p : p2)
                      ingest.receive (p);
                  // chunk 2's SysEx 7 and CI messages, then the PE message
                  expect (kinds (log).ends_with ("pmmm"));
                  const PeMessage pe { log.message (log.endSequence () - 1) };
                  expect (pe.type == MessageType::propertyExchange);
                  expect (log.message (log.endSequence () - 2).type == MessageType::ci);
                  const auto data = pe.propertyData ();
                  expect (std::string (data.begin (), data.end ()) == "abcd");
                  expectEquals ((int) pe.firstPacket, 1);
                  expectEquals ((int) pe.endpointIndex, 1);
                  // only packets are counted
                  expectEquals ((int) ingest.counts (1).received, (int) (p1.size () + p2.size ()));
              });

        test ("a sent message in parts is recorded first, then each part and its packets",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const std::vector<uint8_t> a { 1, 2, 3, 4, 5, 6, 7, 8 };
                  const std::vector<uint8_t> b { 9 };
                  const auto pa = packetsFor (a, 0);
                  const auto pb = packetsFor (b, 0);
                  auto onEndpoint0 = [] (scope::Message m)
                  {
                      m.endpointIndex = 0;
                      return m;
                  };
                  const std::vector<Ingest::SentPart> parts {
                      { onEndpoint0 ({ MessageType::ci, 0, a }), pa },
                      { onEndpoint0 ({ MessageType::ci, 0, b }), pb },
                  };
                  const std::vector<uint8_t> whole { 0 };
                  ingest.transmit (onEndpoint0 ({ MessageType::propertyExchange, 0, whole }), parts);
                  // the whole message; then per part its SysEx 7 message, its CI message and its packets
                  expect (kinds (log) == "mmmppmmp");
                  const auto m = log.message (1);
                  expect (m.direction == Direction::tx);
                  expectEquals ((int) m.firstPacket, 4);
                  expectEquals ((int) m.packetCount, 5);
                  expect (log.message (2).type == MessageType::sysex7);
                  expect (log.message (3).type == MessageType::ci);
                  expectEquals ((int) log.message (2).firstPacket, 4);
                  expectEquals ((int) log.message (3).firstPacket, 4);
                  expectEquals ((int) log.message (3).packetCount, 2);
                  expectEquals ((int) log.message (6).firstPacket, 8);
                  expectEquals ((int) log.message (7).firstPacket, 8);
                  expectEquals ((int) ingest.counts (0).transmitted, 3);
              });

        test ("sent MIDI-CI is recorded as its SysEx 7 message, then as a CI message, then its packets",
              [&] ()
              {
                  const auto bytes   = CiInvalidateMuid::make (1, 0x100, 0x200);
                  const auto packets = packetsFor (bytes, 0);
                  // whether the sender called it CI or plain SysEx 7
                  for (const auto type : { MessageType::ci, MessageType::sysex7 })
                  {
                      CaptureLog log;
                      Ingest ingest { log };
                      ingest.transmit (scope::Message { type, 0, bytes }, packets);
                      expect (kinds (log) == "mm" + std::string (packets.size (), 'p'));
                      expect (log.message (1).type == MessageType::sysex7);
                      expect (log.message (2).type == MessageType::ci);
                      for (const uint64_t seq : { 1ull, 2ull })
                      {
                          const auto m = log.message (seq);
                          expect (m.direction == Direction::tx);
                          expect (std::vector<uint8_t> (m.payload.begin (), m.payload.end ()) == bytes);
                          expectEquals ((int) m.firstPacket, 3);
                          expectEquals ((int) m.packetCount, (int) packets.size ());
                      }
                      expectEquals ((int) ingest.counts (0).transmitted, (int) packets.size ());
                  }
              });

        test ("a raw send is recorded as packets only",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const std::vector<uint8_t> bytes { 1, 2, 3, 4, 5, 6, 7, 8 };
                  for (const auto& p : packetsFor (bytes, 0))
                      ingest.transmit (p);
                  expect (kinds (log) == "pp");
              });

        test ("packets are counted per endpoint and direction; messages are not",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const std::vector<uint8_t> bytes { 1, 2, 3 };
                  for (const auto& p : packetsFor (bytes, 1))
                      ingest.receive (p);
                  ingest.transmit (packetsFor (bytes, 1)[0]);
                  expectEquals ((int) ingest.counts (1).received, 1); // the packet, not its message
                  expectEquals ((int) ingest.counts (1).transmitted, 1);
                  expectEquals ((int) ingest.counts (0).received, 0);
                  expectEquals ((int) ingest.totalCount (), 3);
              });

        // profile interpretation, with a made-up profile at the single-channel address of channel 1 (0)
        const ProfileId testProfile { 0x7D, 0x00, 0x01, 0x01, 0x01 };
        ProfileRegistry registry;
        registry.add (testProfile,
                      { "Test", ProfileKind::singleChannel, [] { return std::make_unique<profile_test::EchoInterpreter> (); } });
        auto noteOn = [] (int channel, int endpoint = 0, int group = 1)
        {
            Packet p = Midi2NoteOn (static_cast<MidiGroup> (group), static_cast<MidiChannel> (channel), 60, 0x8000);
            p.endpointIndex = endpoint;
            return p;
        };
        auto receiveCi = [&] (Ingest& ingest, const std::vector<uint8_t>& bytes, int endpoint = 0)
        {
            for (const auto& p : packetsFor (bytes, endpoint))
                ingest.receive (p);
        };
        auto lastPacket = [] (const CaptureLog& log) { return log.endSequence () - 1; };

        test ("a Profile Enabled report is applied to the very next covered note, with no tick in between",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log, registry };
                  ingest.receive (noteOn (1));
                  expect (!log.interpretation (lastPacket (log))); // before the report: not interpreted

                  receiveCi (ingest, CiProfileEnabled::make (2, 0x100, testProfile, 1, 0));
                  ingest.receive (noteOn (1));
                  const auto seq = lastPacket (log);
                  expect (log.interpretation (seq).has_value ());
                  expect (log.interpretation (seq)->profile == testProfile);

                  ingest.receive (noteOn (2)); // another channel
                  expect (!log.interpretation (lastPacket (log)));

                  // the note that came before the report is still not interpreted, and always will be
                  expect (!log.interpretation (1));
              });

        test ("a Profile Disabled report stops it, and does not undo what was kept",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log, registry };
                  receiveCi (ingest, CiProfileEnabled::make (2, 0x100, testProfile, 1, 0));
                  ingest.receive (noteOn (1));
                  const auto covered = lastPacket (log);
                  expect (log.interpretation (covered).has_value ());

                  receiveCi (ingest, CiProfileDisabled::make (2, 0x100, testProfile, 1, 0));
                  ingest.receive (noteOn (1));
                  expect (!log.interpretation (lastPacket (log)));
                  expect (log.interpretation (covered).has_value ());
              });

        test ("a note sent to the endpoint is interpreted too, but a report the app sends does not enable anything",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log, registry };
                  const auto sentReport = CiProfileEnabled::make (2, 0x100, testProfile, 1, 0);
                  scope::Message m { MessageType::ci, 0, sentReport };
                  const auto packets = packetsFor (sentReport, 0);
                  ingest.transmit (m, packets);
                  ingest.transmit (noteOn (1));
                  expect (!log.interpretation (lastPacket (log)));

                  receiveCi (ingest, sentReport);
                  ingest.transmit (noteOn (1));
                  expect (log.interpretation (lastPacket (log)).has_value ());
                  expect (log.packet (lastPacket (log)).direction == Direction::tx);
              });

        test ("a note in another group or on another endpoint is not covered",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log, registry };
                  receiveCi (ingest, CiProfileEnabled::make (2, 0x100, testProfile, 1, 0)); // group 1 of endpoint 0
                  ingest.receive (noteOn (1, 0, 2));
                  expect (!log.interpretation (lastPacket (log)));
                  ingest.receive (noteOn (1, 1, 1));
                  expect (!log.interpretation (lastPacket (log)));
              });

        test ("clearing the log clears its interpretations but not what devices have enabled",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log, registry };
                  receiveCi (ingest, CiProfileEnabled::make (2, 0x100, testProfile, 1, 0));
                  ingest.receive (noteOn (1));
                  const auto before = lastPacket (log);
                  ingest.clear ();
                  expect (!log.interpretation (before));
                  ingest.receive (noteOn (1));
                  expect (log.interpretation (lastPacket (log)).has_value ());
              });

        test ("after a device is forgotten a Note On is not interpreted until it reports again; records already "
              "kept are unchanged",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log, registry };
                  const auto report = CiProfileEnabled::make (2, 0x100, testProfile, 1, 0);
                  receiveCi (ingest, report);
                  ingest.receive (noteOn (1));
                  const auto before = lastPacket (log);

                  ingest.forgetProfiles (0);
                  ingest.receive (noteOn (1));
                  expect (!log.interpretation (lastPacket (log)));
                  expect (log.interpretation (before).has_value ());

                  receiveCi (ingest, report);
                  ingest.receive (noteOn (1));
                  expect (log.interpretation (lastPacket (log)).has_value ());

                  ingest.forgetProfiles (0, 1, 1); // group 2 onward: the report came on group 1
                  ingest.receive (noteOn (1));
                  expect (log.interpretation (lastPacket (log)).has_value ());
                  ingest.forgetProfiles (0, 0, 1);
                  ingest.receive (noteOn (1));
                  expect (!log.interpretation (lastPacket (log)));
              });

        test ("the profiles the app knows do not interpret anything yet",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const ProfileId piano { 0x7E, 0x20, 0x00, 0x01, 0x01 };
                  receiveCi (ingest, CiProfileEnabled::make (2, 0x100, piano, 1, 0));
                  ingest.receive (noteOn (1));
                  expect (!log.interpretation (lastPacket (log)));
              });

        test ("a SysEx 7 message cut off by missed packets is recorded as incomplete, holding what arrived before them",
              [&] ()
              {
                  // the end of another message, and the end of the same one with its middle lost
                  const auto a = packetsFor (counted (1, 18), 0);
                  const auto b = packetsFor (counted (101, 118), 0);
                  for (const auto& later : { b[2], a[2] })
                  {
                      CaptureLog log;
                      Ingest ingest { log };
                      ingest.receive (a[0]);
                      ingest.missed (0);
                      ingest.missed (0); // every packet dropped is told of
                      ingest.receive (later);
                      expect (kinds (log) == "pmp");
                      const auto m = log.message (2);
                      expect (m.type == MessageType::sysex7);
                      expect (m.incomplete);
                      expect (bytesOf (m) == counted (1, 6));
                      expectEquals ((int) m.firstPacket, 1);
                      expectEquals ((int) m.packetCount, 1);
                      for (auto seq = log.firstSequence (); seq < log.endSequence (); ++seq)
                          expect (log.specProblems (seq).empty ());
                  }
              });

        test ("a SysEx 8 message cut off by missed packets is recorded as incomplete, on its stream",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const auto a = onEndpoint (makeSysex8Packets (1_gr, 7, counted (1, 40)), 0);
                  const auto b = onEndpoint (makeSysex8Packets (1_gr, 7, counted (101, 140)), 0);
                  ingest.receive (a[0]);
                  ingest.missed (0);
                  ingest.receive (b.back ());
                  expect (kinds (log) == "pmp");
                  const auto m = log.message (2);
                  expect (m.type == MessageType::sysex8);
                  expect (m.incomplete);
                  expect (bytesOf (m) == counted (1, 13));
                  expectEquals (Sysex8Message (m).streamId (), 7);
              });

        test ("a Mixed Data Set cut off by missed packets is recorded as incomplete, with what its Header said",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const auto a = onEndpoint (makeMixedDataSetPackets (1_gr, 3, 0x41, 0x10, 1, 2, counted (1, 40)), 0);
                  const auto b = onEndpoint (makeMixedDataSetPackets (1_gr, 3, 0x41, 0x10, 1, 2, counted (101, 140)), 0);
                  ingest.receive (a[0]); // Header
                  ingest.receive (a[1]); // Payload UMP
                  ingest.missed (0);
                  ingest.receive (b[2]);
                  ingest.receive (b[3]);
                  expect (kinds (log) == "ppmpp");
                  const MixedDataSetMessage m { log.message (3) };
                  expect (m.type == MessageType::mixedDataSet);
                  expect (m.incomplete);
                  expect (bytesOf (m) == counted (1, 14));
                  expectEquals (m.mdsId (), 3);
                  expectEquals (m.manufacturerId (), 0x41);
                  expectEquals ((int) m.packetCount, 2);
                  for (auto seq = log.firstSequence (); seq < log.endSequence (); ++seq)
                      expect (log.specProblems (seq).empty ());
              });

        test ("stream text cut off by missed packets is recorded as incomplete",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const int name = StreamStatus::endpointNameNotification;
                  const auto a = onEndpoint (makeStreamTextPackets (name, 0, std::string (16, 'A')), 0);
                  const auto b = onEndpoint (makeStreamTextPackets (name, 0, std::string (16, 'B')), 0);
                  ingest.receive (a[0]);
                  ingest.missed (0);
                  ingest.receive (b[1]);
                  expect (kinds (log) == "pmp");
                  const TextMessage m { log.message (2) };
                  expect (m.type == MessageType::streamText);
                  expect (m.incomplete);
                  expect (m.text () == std::string (14, 'A'));
                  expectEquals (m.status (), name);
              });

        test ("Flex Data text cut off by missed packets is recorded as incomplete, on its group",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const auto bank = FlexDataStatusBank::metadataText;
                  const int composer = static_cast<int> (MetadataTextStatus::composerName);
                  const auto a = onEndpoint (makeFlexDataTextPackets (3_gr, bank, composer, std::string (20, 'A')), 0);
                  const auto b = onEndpoint (makeFlexDataTextPackets (3_gr, bank, composer, std::string (20, 'B')), 0);
                  ingest.receive (a[0]);
                  ingest.missed (0);
                  ingest.receive (b[1]);
                  expect (kinds (log) == "pmp");
                  const TextMessage m { log.message (2) };
                  expect (m.type == MessageType::flexDataText);
                  expect (m.incomplete);
                  expect (m.text () == std::string (12, 'A'));
                  expectEquals (m.userGroup (), 3);
                  expectEquals (m.status (), composer);
                  expectEquals (m.statusBank (), static_cast<int> (bank));
                  expectEquals (m.address (), static_cast<int> (FlexDataAddress::group));
              });

        test ("a PE message cut off by missed packets is recorded as incomplete, though the next chunk number follows",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const auto c1 = packetsFor (CiPeGetPropertyDataReply::make (2, 0x100, 0x200, 1, "{}", 2, 1, "ab"), 0);
                  const auto c2 = packetsFor (CiPeGetPropertyDataReply::make (2, 0x100, 0x200, 1, "", 2, 2, "cd"), 0);
                  for (const auto& p : c1)
                      ingest.receive (p);
                  ingest.missed (0);
                  const PeMessage pe { log.message (log.endSequence () - 1) };
                  expect (pe.type == MessageType::propertyExchange);
                  expect (pe.incomplete);
                  const auto data = pe.propertyData ();
                  expect (std::string (data.begin (), data.end ()) == "ab");
                  expectEquals ((int) pe.packetCount, (int) c1.size ());

                  for (const auto& p : c2)
                      ingest.receive (p);
                  int peMessages = 0;
                  for (const auto& [seq, m] : messagesIn (log))
                      peMessages += m.type == MessageType::propertyExchange ? 1 : 0;
                  expectEquals (peMessages, 1);
                  for (auto seq = log.firstSequence (); seq < log.endSequence (); ++seq)
                      expect (log.specProblems (seq).empty ());
              });

        test ("a gap inside a PE chunk records its SysEx 7 message and then the PE message, neither read on",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const auto c1 = packetsFor (CiPeGetPropertyDataReply::make (2, 0x100, 0x200, 1, "{}", 2, 1, "ab"), 0);
                  const auto c2 = packetsFor (CiPeGetPropertyDataReply::make (2, 0x100, 0x200, 1, "", 2, 2, "cd"), 0);
                  for (const auto& p : c1)
                      ingest.receive (p);
                  ingest.receive (c2[0]);
                  const auto before = log.endSequence ();
                  ingest.missed (0);
                  expectEquals ((int) (log.endSequence () - before), 2);
                  const auto sysex = log.message (before);
                  expect (sysex.type == MessageType::sysex7);
                  expect (sysex.incomplete);
                  const auto pe = log.message (before + 1);
                  expect (pe.type == MessageType::propertyExchange);
                  expect (pe.incomplete);
              });

        test ("missed packets cut off only their own endpoint's messages",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const auto a = packetsFor (counted (1, 18), 0);
                  const auto b = packetsFor (counted (101, 118), 1);
                  ingest.receive (a[0]);
                  ingest.receive (b[0]);
                  ingest.missed (0);
                  ingest.receive (b[1]);
                  ingest.receive (b[2]);
                  const auto messages = messagesIn (log);
                  expectEquals ((int) messages.size (), 2);
                  expect (messages[0].second.incomplete);
                  expectEquals (messages[0].second.endpointIndex, 0);
                  expect (!messages[1].second.incomplete);
                  expect (bytesOf (messages[1].second) == counted (101, 118));
              });

        test ("clear empties the log, the counts and unfinished messages",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const std::vector<uint8_t> bytes { 1, 2, 3, 4, 5, 6, 7, 8 };
                  const auto packets = packetsFor (bytes, 0);
                  ingest.receive (packets[0]);
                  ingest.clear ();
                  expect (log.empty ());
                  expectEquals ((int) ingest.counts (0).received, 0);
                  ingest.receive (packets[1]); // an end with no start
                  expect (kinds (log) == "p");
              });

        test ("a limit moves the capture's start, and the profiles enabled at it, past what it drops",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log, registry };
                  const auto enabled = CiProfileEnabled::make (2, 0x100, testProfile, 1, 0);
                  const auto packets = packetsFor (enabled, 0);
                  receiveCi (ingest, enabled);
                  ingest.limitTo (1000);
                  expect (!log.hasDropped ());
                  expect (ingest.startingProfiles ().empty (), "the report is still there to be read");

                  // the report's first packet goes, so the rest of it says nothing
                  ingest.limitTo (log.size () - 1);
                  expect (packets.size () > 1);
                  expectEquals ((int) ingest.startingProfiles ().size (), 1);
                  expect (ingest.startingProfiles ().front ().profile.id == testProfile);

                  // forgotten, and reported again
                  ingest.missed (0);
                  ingest.forgetProfiles (0);
                  ingest.receive (noteOn (1));
                  receiveCi (ingest, enabled);
                  const auto size = packets.size () + 2;
                  ingest.limitTo (size + 1); // the note and the report are left
                  expect (ingest.startingProfiles ().empty ());
                  expect (ingest.forgottenProfiles ().empty ());
                  expect (ingest.gaps ().empty ());
                  ingest.limitTo (0);
                  expectEquals ((int) ingest.startingProfiles ().size (), 1);

                  // what is enabled now, and the counts, never changed
                  ingest.receive (noteOn (1));
                  expect (log.interpretation (lastPacket (log)).has_value ());
                  expectEquals ((int) ingest.counts (0).received, 2 * (int) packets.size () + 2);
              });

        test ("a limit does not disturb a message being assembled",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const auto bytes   = counted (1, 8);
                  const auto packets = packetsFor (bytes, 0);
                  ingest.receive (packets[0]);
                  ingest.limitTo (0);
                  ingest.receive (packets[1]);
                  expect (kinds (log) == "pm");
                  expect (bytesOf (log.message (log.endSequence () - 1)) == bytes);
                  expect (!log.message (log.endSequence () - 1).incomplete);
              });
    }
};

static Test_Ingest testIngest;
