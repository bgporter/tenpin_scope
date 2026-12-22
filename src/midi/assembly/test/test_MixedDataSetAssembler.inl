// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "assemblyTestHelpers.h"

class Test_MixedDataSetAssembler : public TestSuite
{
public:
    Test_MixedDataSetAssembler ()
    : TestSuite ("MixedDataSetAssembler", "midi")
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
                v.push_back (static_cast<uint8_t> (i + 1));
            return v;
        };

        // one chunk, built as M2-104 7.9 lays it out rather than by the app's own builder: a Header, then the
        // Payload UMPs that carry its data, 14 bytes to each. Each test writes out the valid byte count.
        auto chunk = [] (int validBytes, int numChunks, int number, const std::vector<uint8_t>& data, int mdsId = 1)
        {
            std::vector<Packet> packets { MixedDataSetHeader (1_gr, mdsId, validBytes, numChunks, number, 0x0041, 0x10,
                                                              0x01, 0x02) };
            for (size_t i = 0; i < data.size (); i += 14)
                packets.push_back (MixedDataSetPayload (
                    1_gr, mdsId, std::span (data).subspan (i, std::min<size_t> (14, data.size () - i))));
            return packets;
        };

        test ("a chunk's data is its valid byte count less 16 for the Header and 2 for each Payload UMP",
              [&] ()
              {
                  const auto out = assemble<MixedDataSetAssembler> (chunk (52, 1, 1, seq (30)));
                  expectEquals ((int) out.size (), 1);
                  expect (!out[0].message.incomplete);
                  expect (out[0].bytes == seq (30));
                  expectEquals ((int) out[0].message.packetCount, 4);
              });

        auto slice = [&seq] (int from, int count)
        {
            const auto all = seq (from + count);
            return std::vector<uint8_t> (all.begin () + from, all.end ());
        };
        auto join = [] (std::initializer_list<std::vector<Packet>> chunks)
        {
            std::vector<Packet> packets;
            for (const auto& c : chunks)
                packets.insert (packets.end (), c.begin (), c.end ());
            return packets;
        };

        test ("the chunks of a data set are joined into one message",
              [&] ()
              {
                  const auto out = assemble<MixedDataSetAssembler> (join (
                      { chunk (52, 3, 1, slice (0, 30)), chunk (32, 3, 2, slice (30, 14)),
                        chunk (21, 3, 3, slice (44, 3)) }));
                  expectEquals ((int) out.size (), 1);
                  expect (!out[0].message.incomplete);
                  expect (out[0].bytes == seq (47));
                  expectEquals (MixedDataSetMessage (out[0].message).numChunks (), 3);
                  expectEquals ((int) out[0].message.packetCount, 8);
              });

        test ("a data set of unknown length stays open until a chunk says how many there are",
              [&] ()
              {
                  MixedDataSetAssembler assembler;
                  expect (assemble (assembler, join ({ chunk (32, 0, 1, slice (0, 14)),
                                                       chunk (32, 0, 2, slice (14, 14)) }))
                              .empty ());
                  const auto out = assemble (assembler, chunk (21, 3, 3, slice (28, 3)));
                  expectEquals ((int) out.size (), 1);
                  expect (!out[0].message.incomplete);
                  expect (out[0].bytes == seq (31));
                  expectEquals (MixedDataSetMessage (out[0].message).numChunks (), 3);
              });

        test ("a Header alone can be the last chunk",
              [&] ()
              {
                  const auto out = assemble<MixedDataSetAssembler> (
                      join ({ chunk (32, 0, 1, seq (14)), chunk (16, 2, 2, {}) }));
                  expectEquals ((int) out.size (), 1);
                  expect (!out[0].message.incomplete);
                  expect (out[0].bytes == seq (14));
              });

        test ("a chunk numbered 0 ends the data set as incomplete, keeping what it carries",
              [&] ()
              {
                  for (const int numChunks : { 0, 3 })
                  {
                      const auto out = assemble<MixedDataSetAssembler> (join (
                          { chunk (32, numChunks, 1, slice (0, 14)), chunk (21, numChunks, 0, slice (14, 3)) }));
                      expectEquals ((int) out.size (), 1);
                      expect (out[0].message.incomplete);
                      expect (out[0].bytes == seq (17));
                  }
              });

        test ("a valid byte count too small to take in the Header ends the data set as incomplete",
              [&] ()
              {
                  for (const int validBytes : { 0, 14, 15 })
                  {
                      const auto out = assemble<MixedDataSetAssembler> (chunk (validBytes, 1, 1, seq (14)));
                      expectEquals ((int) out.size (), 1);
                      expect (out[0].message.incomplete);
                      expect (out[0].bytes.empty ());
                  }
              });

        test ("a chunk numbered past the number of chunks ends the data set as incomplete, keeping what it carries",
              [&] ()
              {
                  const auto out = assemble<MixedDataSetAssembler> (
                      join ({ chunk (32, 3, 1, slice (0, 14)), chunk (32, 1, 2, slice (14, 14)) }));
                  expectEquals ((int) out.size (), 1);
                  expect (out[0].message.incomplete);
                  expect (out[0].bytes == seq (28));
              });

        test ("the chunk count of a data set is of the chunks joined, whatever its Headers declared",
              [&] ()
              {
                  // the third of four is missing; then a count never known, ended by a chunk numbered 0
                  for (const auto& packets :
                       { join ({ chunk (32, 4, 1, seq (14)), chunk (32, 4, 2, seq (14)), chunk (32, 4, 4, seq (14)) }),
                         join ({ chunk (32, 0, 1, seq (14)), chunk (16, 0, 0, {}) }) })
                  {
                      const auto out = assemble<MixedDataSetAssembler> (packets);
                      expectEquals ((int) out.size (), 1);
                      expectEquals (MixedDataSetMessage (out[0].message).numChunks (), 2);
                  }
              });

        test ("a missing chunk ends the data set as incomplete, and what follows is ignored",
              [&] ()
              {
                  const auto out = assemble<MixedDataSetAssembler> (join (
                      { chunk (32, 4, 1, slice (0, 14)), chunk (32, 4, 3, slice (28, 14)),
                        chunk (32, 4, 4, slice (42, 14)) }));
                  expectEquals ((int) out.size (), 1);
                  expect (out[0].message.incomplete);
                  expect (out[0].bytes == seq (14));
              });

        test ("a Header before the last chunk has all its Payload UMPs ends the data set as incomplete",
              [&] ()
              {
                  auto first = chunk (52, 2, 1, seq (30));
                  first.pop_back ();
                  const auto out = assemble<MixedDataSetAssembler> (join ({ first, chunk (32, 2, 2, seq (14)) }));
                  expectEquals ((int) out.size (), 1);
                  expect (out[0].message.incomplete);
                  expect (out[0].bytes == seq (28));
              });

        test ("a later chunk with no data set in progress is ignored",
              [&] ()
              {
                  expect (assemble<MixedDataSetAssembler> (
                              join ({ chunk (32, 2, 2, seq (14)), chunk (16, 2, 0, {}) }))
                              .empty ());
              });

        test ("a Payload UMP that no chunk calls for is ignored",
              [&] ()
              {
                  const auto stray = chunk (32, 2, 1, seq (14))[1];
                  const auto out   = assemble<MixedDataSetAssembler> (
                      join ({ chunk (32, 2, 1, slice (0, 14)), { stray }, chunk (21, 2, 2, slice (14, 3)) }));
                  expectEquals ((int) out.size (), 1);
                  expect (out[0].bytes == seq (17));
                  expectEquals ((int) out[0].message.packetCount, 4);
              });

        test ("a single-chunk message keeps its header fields",
              [&] ()
              {
                  const auto out = assemble<MixedDataSetAssembler> (
                      makeMixedDataSetPackets (2_gr, 3, 0x0041, 0x10, 0x01, 0x02, seq (5)));
                  expectEquals ((int) out.size (), 1);
                  const MixedDataSetMessage m { out[0].message };
                  expect (m.type == MessageType::mixedDataSet);
                  expectEquals (m.userGroup (), 2);
                  expectEquals (m.mdsId (), 3);
                  expectEquals (m.manufacturerId (), 0x0041);
                  expectEquals (m.deviceId (), 0x10);
                  expectEquals (m.subId1 (), 1);
                  expectEquals (m.subId2 (), 2);
                  expectEquals (m.numChunks (), 1);
                  expect (out[0].bytes == seq (5));
                  expectEquals ((int) m.packetCount, 2);
              });

        test ("a payload with no header is ignored",
              [&] ()
              {
                  const auto packets = makeMixedDataSetPackets (1_gr, 1, 0, 0, 0, 0, seq (5));
                  expect (assemble<MixedDataSetAssembler> ({ packets[1] }).empty ());
              });

        test ("MDS IDs on the same group are assembled independently",
              [&] ()
              {
                  const auto a   = makeMixedDataSetPackets (1_gr, 1, 0, 0, 0, 0, seq (20));
                  const auto b   = makeMixedDataSetPackets (1_gr, 2, 0, 0, 0, 0, seq (3));
                  const auto out = assemble<MixedDataSetAssembler> ({ a[0], b[0], a[1], b[1], a[2] });
                  expectEquals ((int) out.size (), 2);
                  expectEquals (MixedDataSetMessage (out[0].message).mdsId (), 2);
                  expectEquals (MixedDataSetMessage (out[1].message).mdsId (), 1);
                  expect (out[1].bytes == seq (20));
              });

        test ("a new header emits the unfinished message as incomplete",
              [&] ()
              {
                  const auto a   = makeMixedDataSetPackets (1_gr, 1, 0, 0, 0, 0, seq (20));
                  const auto b   = makeMixedDataSetPackets (1_gr, 1, 0, 0, 0, 0, seq (3));
                  const auto out = assemble<MixedDataSetAssembler> ({ a[0], a[1], b[0], b[1] });
                  expectEquals ((int) out.size (), 2);
                  expect (out[0].message.incomplete);
                  expect (out[0].bytes == seq (14));
                  expect (!out[1].message.incomplete);
                  expect (out[1].bytes == seq (3));
              });

        test ("data the app's builder splits into chunks is joined back",
              [&] ()
              {
                  const auto data = seq (200000);
                  const auto out  = assemble<MixedDataSetAssembler> (
                      makeMixedDataSetPackets (1_gr, 1, 0, 0, 0, 0, data));
                  expectEquals ((int) out.size (), 1);
                  expect (!out[0].message.incomplete);
                  expect (out[0].bytes == data);
                  expectEquals (MixedDataSetMessage (out[0].message).numChunks (), 4);
              });

        test ("sysex8 packets are ignored",
              [&] ()
              {
                  const std::vector<uint8_t> data { 1, 2, 3 };
                  expect (assemble<MixedDataSetAssembler> (asPackets (makeSysex8Packets (1_gr, 0, data))).empty ());
              });
    }
};

static Test_MixedDataSetAssembler testMixedDataSetAssembler;
