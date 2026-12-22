// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midiTestHelpers.h"

class Test_Packet : public TestSuite
{
public:
    Test_Packet ()
    : TestSuite ("Packet", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;

        test ("reads message type and group from word 0",
              [&] ()
              {
                  // MIDI 2 note on, group 3 (zero-based 2), channel 5
                  Packet p { { 0x42940000u, 0x80000000u, 0, 0 } };
                  expectEquals (p.messageType (), MessageTypes::midi2ChannelVoice);
                  expectEquals (p.group (), 2);
                  expectEquals (p.userGroup (), 3);
              });

        test ("size follows the message type",
              [&] ()
              {
                  // per UMP 1.1 table 4: 32-, 64-, 96- and 128-bit message types
                  const int expected[16] { 1, 1, 1, 2, 2, 4, 1, 1, 2, 2, 2, 3, 3, 4, 4, 4 };
                  for (uint32_t mt = 0; mt < 16; ++mt)
                  {
                      Packet p { { mt << 28, 0, 0, 0 } };
                      expectEquals (p.size (), expected[mt], "message type " + juce::String (mt));
                  }
              });

        test ("constructs from a word pointer, ignoring words past the packet size",
              [&] ()
              {
                  const uint32_t data[4] { 0x20903C64u, 0x11111111u, 0x22222222u, 0x33333333u };
                  Packet p { data, 1 };
                  expectEquals (hexWord (p.word (0)), hexWord (0x20903C64u));
                  expectEquals (hexWord (p.word (1)), hexWord (0u));
                  expectEquals (p.size (), 1);
              });

        test ("setting the group changes only those bits",
              [&] ()
              {
                  Packet p { { 0x42940000u, 0x80000000u, 0, 0 } };
                  p.userGroup (16);
                  expectEquals (hexWord (p.word (0)), hexWord (0x4F940000u));
                  expectEquals (p.group (), 15);
              });

        test ("record info defaults to an untimed RX record",
              [&] ()
              {
                  Packet p;
                  expectEquals (p.timestamp, 0.0);
                  expect (p.direction == Direction::rx);
                  expectEquals (p.endpointIndex, -1);
              });
    }
};

static Test_Packet testPacket;
