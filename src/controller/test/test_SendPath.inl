// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_SendPath : public TestSuite
{
public:
    Test_SendPath ()
    : TestSuite ("SendPath", "controller")
    {
    }

    /// A send path on endpoint 2 whose output, pause state, flush and clock the test controls.
    struct Rig
    {
        scope::CaptureLog log;
        scope::Ingest ingest { log };
        CaptureClock clock;
        std::vector<scope::Packet> sent;
        bool accept { true };
        bool paused { false };
        bool viewing { false };
        double now { 100.0 };
        std::function<void ()> onFlush;
        SendPath path { ingest, clock, 2,
                        { [this] (std::span<const scope::Packet> packets)
                          {
                              if (!accept)
                                  return false;
                              sent.insert (sent.end (), packets.begin (), packets.end ());
                              return true;
                          },
                          [this] { return paused; },
                          [this]
                          {
                              if (onFlush)
                                  onFlush ();
                          },
                          [this] { return now; }, [this] { return viewing; } } };

        std::string kinds () const
        {
            std::string s;
            for (auto seq = log.firstSequence (); seq < log.endSequence (); ++seq)
                s += log.kind (seq) == scope::RecordKind::packet ? 'p' : 'm';
            return s;
        }
    };

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        test ("a sysex7 message goes out as sysex7 packets, recorded as the message then its packets",
              [&] ()
              {
                  Rig rig;
                  const std::vector<uint8_t> bytes { 1, 2, 3, 4, 5, 6, 7, 8 };
                  expect (rig.path.send (Sysex7Message { 3, bytes }));

                  expectEquals ((int) rig.sent.size (), 2);
                  expect (rig.sent[0].words () == makeSysex7Packets (4_gr, bytes)[0].words ());
                  expect (rig.sent[1].words () == makeSysex7Packets (4_gr, bytes)[1].words ());

                  expect (rig.kinds () == "mpp");
                  const auto m = rig.log.message (1);
                  expect (m.type == MessageType::sysex7);
                  expect (m.direction == Direction::tx);
                  expectEquals (m.endpointIndex, 2);
                  expectEquals ((int) m.firstPacket, 2);
                  expectEquals ((int) m.packetCount, 2);
                  expect (std::vector<uint8_t> (m.payload.begin (), m.payload.end ()) == bytes);
                  for (uint64_t seq : { 2ull, 3ull })
                  {
                      const auto p = rig.log.packet (seq);
                      expect (p.direction == Direction::tx);
                      expectEquals (p.endpointIndex, 2);
                      expect (p.words () == rig.sent[seq - 2].words ());
                  }
                  expectEquals ((int) rig.ingest.counts (2).transmitted, 2); // its packets, not the message
              });

        auto wordsOf = [] (const auto& packets)
        {
            std::vector<Packet::Words> out;
            for (const auto& p : packets)
                out.push_back (p.words ());
            return out;
        };

        test ("a MIDI-CI message goes out as sysex7 on its group and is recorded as SysEx 7, then as CI",
              [&] ()
              {
                  Rig rig;
                  const auto bytes = CiInvalidateMuid::make (1, 0x100, 0x200);
                  expect (rig.path.send (scope::Message { MessageType::ci, 5, bytes }));
                  expect (wordsOf (rig.sent) == wordsOf (makeSysex7Packets (6_gr, bytes)));
                  expect (rig.log.message (1).type == MessageType::sysex7);
                  const auto m = rig.log.message (2);
                  expect (m.type == MessageType::ci);
                  expectEquals ((int) m.packetCount, (int) rig.sent.size ());
                  expectEquals (CiInvalidateMuid (m).targetMuid (), 0x200);
              });

        test ("a sysex8 message goes out as sysex8 packets on its stream",
              [&] ()
              {
                  Rig rig;
                  std::vector<uint8_t> bytes (30);
                  for (size_t i = 0; i < bytes.size (); ++i)
                      bytes[i] = static_cast<uint8_t> (i);
                  expect (rig.path.send (Sysex8Message { 1, 7, bytes }));
                  expect (wordsOf (rig.sent) == wordsOf (makeSysex8Packets (2_gr, 7, bytes)));
                  expectEquals ((int) rig.sent.size (), 3);
                  expect (rig.kinds () == "mppp");
              });

        test ("a mixed data set goes out as a header and payload packets",
              [&] ()
              {
                  Rig rig;
                  std::vector<uint8_t> bytes (20, 0x55);
                  expect (rig.path.send (MixedDataSetMessage { 0, 3, 0x1234, 0x0101, 0x0A, 0x0B, 2, bytes }));
                  expect (wordsOf (rig.sent)
                          == wordsOf (makeMixedDataSetPackets (1_gr, 3, 0x1234, 0x0101, 0x0A, 0x0B, bytes)));
                  expectEquals ((int) rig.sent.size (), 3);
              });

        test ("flex data text goes out on its channel and address",
              [&] ()
              {
                  Rig rig;
                  const std::string text { "a project name longer than one packet" };
                  const std::span<const uint8_t> utf8 { reinterpret_cast<const uint8_t*> (text.data ()),
                                                        text.size () };
                  expect (rig.path.send (TextMessage { 2, 9, (int) FlexDataAddress::channel,
                                                       (int) FlexDataStatusBank::metadataText,
                                                       (int) MetadataTextStatus::projectName, utf8 }));
                  auto expected = makeFlexDataTextPackets (3_gr, FlexDataStatusBank::metadataText,
                                                           (int) MetadataTextStatus::projectName, text);
                  expectEquals ((int) rig.sent.size (), (int) expected.size ());
                  for (size_t i = 0; i < rig.sent.size (); ++i)
                  {
                      const FlexDataText sent { rig.sent[i] };
                      expect (sent.address () == FlexDataAddress::channel);
                      expectEquals (sent.channel (), 9);
                      expectEquals (sent.userGroup (), 3);
                      expect (sent.format () == expected[i].format ());
                      for (int b = 0; b < FlexDataText::maxBytes; ++b)
                          expect (sent[b] == expected[i][b]);
                  }
              });

        test ("stream text goes out as stream text packets",
              [&] ()
              {
                  Rig rig;
                  const std::string text { "A rather long function block name" };
                  const std::span<const uint8_t> utf8 { reinterpret_cast<const uint8_t*> (text.data ()),
                                                        text.size () };
                  expect (rig.path.send (TextMessage { StreamStatus::functionBlockNameNotification, 4, utf8 }));
                  expect (wordsOf (rig.sent)
                          == wordsOf (makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 4, text)));
                  expect (rig.kinds () == "mppp");
              });

        const std::vector<uint8_t> eightBytes { 1, 2, 3, 4, 5, 6, 7, 8 };

        test ("a raw send goes out unchanged and is recorded as packets only",
              [&] ()
              {
                  Rig rig;
                  // a sysex7 continue with no start: broken on purpose
                  const auto broken = makeSysex7Packets (1_gr, std::vector<uint8_t> (20, 0x11));
                  const std::vector<Packet> packets { broken[1], Packet { { 0x10F80000u, 0, 0, 0 } } };
                  expect (rig.path.send (std::span<const Packet> { packets }));
                  expect (wordsOf (rig.sent) == wordsOf (packets));
                  expect (rig.kinds () == "pp");
                  for (uint64_t seq : { 1ull, 2ull })
                  {
                      expect (rig.log.packet (seq).direction == Direction::tx);
                      expectEquals (rig.log.packet (seq).endpointIndex, 2);
                  }
                  expectEquals ((int) rig.ingest.counts (2).transmitted, 2);
              });

        test ("sent records are timed on the capture clock received packets use",
              [&] ()
              {
                  Rig rig;
                  rig.clock.elapsed (99.0); // a packet received at 99 s started the capture
                  rig.now = 100.5;
                  expect (rig.path.send (Sysex7Message { 0, eightBytes }));
                  for (uint64_t seq : { 1ull, 2ull, 3ull })
                      expectEquals (rig.log.kind (seq) == RecordKind::packet ? rig.log.packet (seq).timestamp
                                                                              : rig.log.message (seq).timestamp,
                                    1.5);
              });

        test ("nothing is recorded when the output refuses the packets",
              [&] ()
              {
                  Rig rig;
                  rig.accept = false;
                  expect (!rig.path.send (Sysex7Message { 0, eightBytes }));
                  const std::vector<Packet> raw { Packet { { 0x10F80000u, 0, 0, 0 } } };
                  expect (!rig.path.send (std::span<const Packet> { raw }));
                  expect (rig.log.empty ());
                  expectEquals ((int) rig.ingest.counts (2).transmitted, 0);
              });

        test ("while paused, sends still go out but are not recorded",
              [&] ()
              {
                  Rig rig;
                  rig.paused = true;
                  expect (rig.path.send (Sysex7Message { 0, eightBytes }));
                  const std::vector<Packet> raw { Packet { { 0x10F80000u, 0, 0, 0 } } };
                  expect (rig.path.send (std::span<const Packet> { raw }));
                  expectEquals ((int) rig.sent.size (), 3);
                  expect (rig.log.empty ());
              });

        test ("a closing send goes out and is recorded even while paused",
              [&] ()
              {
                  Rig rig;
                  rig.paused = true;
                  expect (rig.path.sendClosing (Sysex7Message { 0, eightBytes }));
                  expectEquals ((int) rig.sent.size (), 2);
                  expect (rig.kinds () == "mpp", "recorded as the message, then its packets");
                  rig.accept = false;
                  expect (!rig.path.sendClosing (Sysex7Message { 0, eightBytes }), "unless the output refuses it");
              });

        test ("while a saved capture is viewed, not even a closing send is recorded",
              [&] ()
              {
                  Rig rig;
                  rig.viewing = true;
                  expect (rig.path.send (Sysex7Message { 3, eightBytes }));
                  expect (rig.path.sendClosing (Sysex7Message { 3, eightBytes }));
                  expectEquals ((int) rig.sent.size (), 4);
                  expect (rig.log.empty ());
              });

        test ("an incomplete message cannot be sent",
              [&] ()
              {
                  Rig rig;
                  Sysex7Message m { 0, eightBytes };
                  m.incomplete = true;
                  expect (!rig.path.send (m));
                  expect (rig.sent.empty ());
                  expect (rig.log.empty ());
              });

        test ("waiting received packets are recorded before the send",
              [&] ()
              {
                  Rig rig;
                  rig.onFlush = [&rig]
                  {
                      Packet clock { { 0x10F80000u, 0, 0, 0 } };
                      clock.endpointIndex = 0;
                      rig.ingest.receive (clock);
                  };
                  expect (rig.path.send (Sysex7Message { 0, eightBytes }));
                  expect (rig.kinds () == "pmpp");
                  expect (rig.log.packet (1).direction == Direction::rx);
                  expect (rig.log.message (2).direction == Direction::tx);
                  expectEquals ((int) rig.log.message (2).firstPacket, 3);
              });

        test ("a PE message is recorded first, then each chunk's SysEx 7 and CI messages and its packets",
              [&] ()
              {
                  Rig rig;
                  const PeAddress address { CiType::peGetPropertyDataReply, 2, CiDeviceId::functionBlock, 0x100,
                                            0x200, 3 };
                  const auto payload = PeMessage::make (R"({"status":200})", "0123456789");
                  expect (rig.path.send (PeMessage { 1, address, payload }, 4));

                  // 3 chunks (4 + 4 + 2 bytes); each CI message is small enough for 4 sysex7 packets or fewer
                  std::vector<Packet::Words> expected;
                  std::string kinds { "m" };
                  const auto chunks = splitPeChunks (PeMessage { 1, address, payload }, 4);
                  expectEquals ((int) chunks.size (), 3);
                  for (const auto& chunk : chunks)
                  {
                      kinds += "mm";
                      for (const auto& p : makeSysex7Packets (2_gr, chunk))
                      {
                          expected.push_back (p.words ());
                          kinds += 'p';
                      }
                  }
                  expect (wordsOf (rig.sent) == expected);
                  expect (rig.kinds () == kinds);

                  const PeMessage pe { rig.log.message (1) };
                  expect (pe.type == MessageType::propertyExchange);
                  expect (pe.direction == Direction::tx);
                  expectEquals (pe.endpointIndex, 2);
                  expectEquals (pe.chunkCount (), 3);
                  expectEquals (pe.requestId (), 3);
                  expect (std::string (pe.headerText ()) == R"({"status":200})");
                  expectEquals ((int) pe.firstPacket, 4);
                  expectEquals ((int) (pe.firstPacket + pe.packetCount), (int) rig.log.endSequence ());

                  expect (rig.log.message (2).type == MessageType::sysex7);
                  expectEquals ((int) rig.log.message (2).firstPacket, 4);
                  const auto ci = rig.log.message (3);
                  expect (ci.type == MessageType::ci);
                  expectEquals (CiPeGetPropertyDataReply (ci).chunkNumber (), 1);
                  expectEquals ((int) ci.firstPacket, 4);
              });

        test ("a PE message that does not go out is not recorded",
              [&] ()
              {
                  Rig rig;
                  rig.accept         = false;
                  const auto payload = PeMessage::make ("{}", "");
                  expect (!rig.path.send (PeMessage { 0, {}, payload }, 100));
                  expect (rig.log.empty ());
              });
    }
};

static Test_SendPath testSendPath;
