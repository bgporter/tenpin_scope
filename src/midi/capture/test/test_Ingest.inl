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

        auto packetsFor = [] (std::span<const uint8_t> bytes, int endpoint)
        {
            std::vector<Packet> out;
            for (const auto& s : makeSysex7Packets (1_gr, bytes))
            {
                Packet p { s };
                p.endpointIndex = endpoint;
                out.push_back (p);
            }
            return out;
        };
        auto kinds = [] (const CaptureLog& log)
        {
            std::string s;
            for (auto seq = log.firstSequence (); seq < log.endSequence (); ++seq)
                s += log.kind (seq) == RecordKind::packet ? 'p' : 'm';
            return s;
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

                  ingest.profileTracker ().forget (0);
                  ingest.receive (noteOn (1));
                  expect (!log.interpretation (lastPacket (log)));
                  expect (log.interpretation (before).has_value ());

                  receiveCi (ingest, report);
                  ingest.receive (noteOn (1));
                  expect (log.interpretation (lastPacket (log)).has_value ());

                  ingest.profileTracker ().forget (0, 1, 1); // group 2 onward: the report came on group 1
                  ingest.receive (noteOn (1));
                  expect (log.interpretation (lastPacket (log)).has_value ());
                  ingest.profileTracker ().forget (0, 0, 1);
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
    }
};

static Test_Ingest testIngest;
