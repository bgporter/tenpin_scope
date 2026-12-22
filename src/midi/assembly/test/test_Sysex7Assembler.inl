// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_Sysex7Assembler : public TestSuite
{
public:
    Test_Sysex7Assembler ()
    : TestSuite ("Sysex7Assembler", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        // Feeds packets with consecutive sequence numbers; collects each emitted message with a copy of its
        // payload, since the payload is only valid during the callback.
        struct Collected
        {
            scope::Message message;
            std::vector<uint8_t> bytes;
        };
        auto run = [] (const std::vector<Packet>& packets, uint64_t firstSeq = 1)
        {
            std::vector<Collected> out;
            Sysex7Assembler assembler;
            uint64_t seq = firstSeq;
            for (auto p : packets)
            {
                p.sequence = seq++;
                assembler.process (p,
                                   [&] (const scope::Message& m)
                                   { out.push_back ({ m, { m.payload.begin (), m.payload.end () } }); });
            }
            return out;
        };
        auto sysex = [] (MidiGroup g, std::initializer_list<uint8_t> bytes)
        {
            const std::vector<uint8_t> v (bytes);
            const auto packets = makeSysex7Packets (g, v);
            return std::vector<Packet> (packets.begin (), packets.end ());
        };

        test ("a complete packet is one message",
              [&] ()
              {
                  const auto out = run (sysex (2_gr, { 0x7E, 0x7F, 0x06, 0x01 }));
                  expectEquals ((int) out.size (), 1);
                  expect (out[0].message.type == MessageType::sysex7);
                  expectEquals (out[0].message.userGroup (), 2);
                  expect (out[0].bytes == std::vector<uint8_t> { 0x7E, 0x7F, 0x06, 0x01 });
                  expect (!out[0].message.incomplete);
              });

        test ("start / continue / end are joined, and the packet range is recorded",
              [&] ()
              {
                  std::vector<uint8_t> expected;
                  for (uint8_t i = 1; i <= 15; ++i)
                      expected.push_back (i);
                  const auto packets = makeSysex7Packets (1_gr, expected);
                  expectEquals ((int) packets.size (), 3);
                  const auto out = run (std::vector<Packet> (packets.begin (), packets.end ()), 10);
                  expectEquals ((int) out.size (), 1);
                  expect (out[0].bytes == expected);
                  expectEquals ((int) out[0].message.firstPacket, 10);
                  expectEquals ((int) out[0].message.packetCount, 3);
              });

        test ("record info comes from the final packet",
              [&] ()
              {
                  auto packets = sysex (1_gr, { 1, 2, 3, 4, 5, 6, 7 });
                  packets.back ().timestamp     = 2.5;
                  packets.back ().endpointIndex = 3;
                  packets.back ().direction     = Direction::tx;
                  const auto out                = run (packets);
                  expectEquals (out[0].message.timestamp, 2.5);
                  expectEquals (out[0].message.endpointIndex, 3);
                  expect (out[0].message.direction == Direction::tx);
              });

        test ("other packets are ignored",
              [&] ()
              {
                  expect (run ({ Midi1NoteOn (1_gr, 1_ch, 60, 100), TimingClock (1_gr) }).empty ());
              });

        test ("groups are assembled independently",
              [&] ()
              {
                  auto a = sysex (1_gr, { 1, 2, 3, 4, 5, 6, 7 });
                  auto b = sysex (2_gr, { 9, 9, 9, 9, 9, 9, 8 });
                  const auto out = run ({ a[0], b[0], a[1], b[1] });
                  expectEquals ((int) out.size (), 2);
                  expect (out[0].bytes == std::vector<uint8_t> { 1, 2, 3, 4, 5, 6, 7 });
                  expect (out[1].bytes == std::vector<uint8_t> { 9, 9, 9, 9, 9, 9, 8 });
              });

        test ("a new start emits the unfinished message as incomplete",
              [&] ()
              {
                  auto first  = sysex (1_gr, { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13 });
                  auto second = sysex (1_gr, { 0x7E, 0x00 });
                  const auto out = run ({ first[0], first[1], second[0] });
                  expectEquals ((int) out.size (), 2);
                  expect (out[0].message.incomplete);
                  expect (out[0].bytes == std::vector<uint8_t> { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 });
                  expectEquals ((int) out[0].message.packetCount, 2);
                  expect (!out[1].message.incomplete);
                  expect (out[1].bytes == std::vector<uint8_t> { 0x7E, 0x00 });
              });

        test ("continue or end without a start is ignored",
              [&] ()
              {
                  auto packets = sysex (1_gr, { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13 });
                  expect (run ({ packets[1], packets[2] }).empty ());
              });

        test ("reset drops messages in progress",
              [&] ()
              {
                  auto packets = sysex (1_gr, { 1, 2, 3, 4, 5, 6, 7 });
                  Sysex7Assembler assembler;
                  int count = 0;
                  assembler.process (packets[0], [&] (const scope::Message&) { ++count; });
                  assembler.reset ();
                  assembler.process (packets[1], [&] (const scope::Message&) { ++count; });
                  expectEquals (count, 0);
              });
    }
};

static Test_Sysex7Assembler testSysex7Assembler;
