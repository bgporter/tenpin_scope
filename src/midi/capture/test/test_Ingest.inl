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

        test ("MIDI-CI sysex is recorded as a CI message",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const auto bytes = CiInvalidateMuid::make (1, 0x100, 0x200);
                  for (const auto& p : packetsFor (bytes, 0))
                      ingest.receive (p);
                  const auto m = log.message (log.endSequence () - 1);
                  expect (m.type == MessageType::ci);
                  expectEquals (CiInvalidateMuid (m).targetMuid (), 0x200);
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

        test ("records are counted per endpoint and direction",
              [&] ()
              {
                  CaptureLog log;
                  Ingest ingest { log };
                  const std::vector<uint8_t> bytes { 1, 2, 3 };
                  for (const auto& p : packetsFor (bytes, 1))
                      ingest.receive (p);
                  ingest.transmit (packetsFor (bytes, 1)[0]);
                  expectEquals ((int) ingest.counts (1).received, 2); // the packet and its message
                  expectEquals ((int) ingest.counts (1).transmitted, 1);
                  expectEquals ((int) ingest.counts (0).received, 0);
                  expectEquals ((int) ingest.totalCount (), 3);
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
