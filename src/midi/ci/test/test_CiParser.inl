// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/assembly/test/assemblyTestHelpers.h"
#include "ciTestHelpers.h"

class Test_CiParser : public TestSuite
{
public:
    Test_CiParser ()
    : TestSuite ("CI Parser", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        test ("a MIDI-CI sysex is classified, keeping its record info and packet range",
              [&] ()
              {
                  const auto bytes = CiInvalidateMuid::make (1, 0x123, 0x456);
                  const auto out   = assemble<Sysex7Assembler> (asPackets (makeSysex7Packets (3_gr, bytes)), 40);
                  expectEquals ((int) out.size (), 1);
                  auto sysex = out[0].message;
                  sysex.payload = out[0].bytes;
                  sysex.timestamp = 1.5;

                  const auto ci = classifyCi (sysex);
                  expect (ci.has_value ());
                  expect (ci->type == MessageType::ci);
                  expectEquals (ci->userGroup (), 3);
                  expectEquals (ci->timestamp, 1.5);
                  expectEquals ((int) ci->firstPacket, 40);
                  expectEquals ((int) ci->packetCount, (int) out[0].message.packetCount);
                  expect (ci->payload.data () == sysex.payload.data ());
                  expectEquals (CiInvalidateMuid (*ci).targetMuid (), 0x456);
              });

        test ("other sysex is not CI",
              [&] ()
              {
                  const std::vector<uint8_t> identityRequest { 0x7E, 0x7F, 0x06, 0x01 };
                  expect (!classifyCi (Sysex7Message (0, identityRequest)).has_value ());
                  std::vector<uint8_t> notUniversal = CiProfileInquiry::make (1, 1, 2);
                  notUniversal[0]                    = 0x41;
                  expect (!classifyCi (Sysex7Message (0, notUniversal)).has_value ());
              });

        test ("a CI header cut short is not CI",
              [&] ()
              {
                  auto bytes = CiProfileInquiry::make (1, 1, 2);
                  bytes.resize (12);
                  expect (!classifyCi (Sysex7Message (0, bytes)).has_value ());
              });

        test ("incomplete sysex is not classified",
              [&] ()
              {
                  const auto bytes = CiProfileInquiry::make (1, 1, 2);
                  Sysex7Message m { 0, bytes };
                  m.incomplete = true;
                  expect (!classifyCi (m).has_value ());
              });

        test ("only sysex7 messages are classified",
              [&] ()
              {
                  const auto bytes = CiProfileInquiry::make (1, 1, 2);
                  expect (!classifyCi (Sysex8Message (0, 0, bytes)).has_value ());
              });
    }
};

static Test_CiParser testCiParser;
