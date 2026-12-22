// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "assemblyTestHelpers.h"

class Test_Sysex8Assembler : public TestSuite
{
public:
    Test_Sysex8Assembler ()
    : TestSuite ("Sysex8Assembler", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        auto seq = [] (int n)
        {
            std::vector<uint8_t> v;
            for (int i = 0; i < n; ++i)
                v.push_back (static_cast<uint8_t> (0x80 + i));
            return v;
        };

        test ("a complete packet is one message with its stream ID",
              [&] ()
              {
                  const auto data = seq (5);
                  const auto out  = assemble<Sysex8Assembler> (asPackets (makeSysex8Packets (3_gr, 7, data)));
                  expectEquals ((int) out.size (), 1);
                  expect (out[0].message.type == MessageType::sysex8);
                  expectEquals (Sysex8Message (out[0].message).streamId (), 7);
                  expectEquals (out[0].message.userGroup (), 3);
                  expect (out[0].bytes == data);
              });

        test ("start / continue / end are joined",
              [&] ()
              {
                  const auto data = seq (30);
                  const auto out  = assemble<Sysex8Assembler> (asPackets (makeSysex8Packets (1_gr, 1, data)), 5);
                  expectEquals ((int) out.size (), 1);
                  expect (out[0].bytes == data);
                  expectEquals ((int) out[0].message.firstPacket, 5);
                  expectEquals ((int) out[0].message.packetCount, 3);
              });

        test ("streams on the same group are assembled independently",
              [&] ()
              {
                  const auto a = makeSysex8Packets (1_gr, 1, seq (20));
                  const auto b = makeSysex8Packets (1_gr, 2, seq (14));
                  const auto out = assemble<Sysex8Assembler> ({ a[0], b[0], a[1], b[1] });
                  expectEquals ((int) out.size (), 2);
                  expectEquals (Sysex8Message (out[0].message).streamId (), 1);
                  expect (out[0].bytes == seq (20));
                  expectEquals (Sysex8Message (out[1].message).streamId (), 2);
                  expect (out[1].bytes == seq (14));
              });

        test ("a new start on the same stream emits the unfinished message as incomplete",
              [&] ()
              {
                  const auto a   = makeSysex8Packets (1_gr, 1, seq (30));
                  const auto b   = makeSysex8Packets (1_gr, 1, seq (2));
                  const auto out = assemble<Sysex8Assembler> ({ a[0], b[0] });
                  expectEquals ((int) out.size (), 2);
                  expect (out[0].message.incomplete);
                  expect (out[0].bytes == seq (13));
                  expect (!out[1].message.incomplete);
              });

        test ("other packets are ignored",
              [&] ()
              {
                  const auto mds = makeMixedDataSetPackets (1_gr, 1, 0, 0, 0, 0, seq (3));
                  expect (assemble<Sysex8Assembler> (mds).empty ());
              });
    }
};

static Test_Sysex8Assembler testSysex8Assembler;
