// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/test/midiTestHelpers.h"

class Test_ScopeSysex8 : public TestSuite
{
public:
    Test_ScopeSysex8 ()
    : TestSuite ("Packet Sysex8", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        test ("span construction",
              [&] ()
              {
                  const uint8_t buf[] = { 0x41, 0x10, 0x42, 0x12 };
                  Sysex8 event (2_gr, SysexStatus::start, 0xAB, std::span (buf));
                  expect (event.userGroup () == 2);
                  expect (event.status () == SysexStatus::start);
                  expect (event.streamId () == 0xAB);
                  expect (event.numBytes () == 5); // 4 data bytes + 1 for stream ID
                  expect (event[0] == 0x41);
                  expect (event[1] == 0x10);
                  expect (event[2] == 0x42);
                  expect (event[3] == 0x12);
              });

        test ("empty span → numBytes == 1 (stream ID only)",
              [&] ()
              {
                  Sysex8 event (1_gr, SysexStatus::complete, 0x01, std::span<const uint8_t> {});
                  expect (event.numBytes () == 1);
                  expect (event.streamId () == 0x01);
              });

        test ("13-byte span → numBytes == 14",
              [&] ()
              {
                  const uint8_t buf[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13 };
                  Sysex8 event (1_gr, SysexStatus::complete, 0x00, std::span (buf));
                  expect (event.numBytes () == 14);
                  expect (event[12] == 13);
              });

        test ("span clamped to 13 bytes",
              [&] ()
              {
                  const uint8_t buf[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
                  Sysex8 event (1_gr, SysexStatus::complete, 0x00, std::span (buf));
                  expect (event.numBytes () == 14);
                  expect (event[12] == 13);
              });

        test ("full 8-bit data preserved (no 7-bit masking)",
              [&] ()
              {
                  const uint8_t buf[] = { 0xFF, 0x80, 0xC0 };
                  Sysex8 event (1_gr, SysexStatus::complete, 0x00, std::span (buf));
                  expect (event[0] == 0xFF);
                  expect (event[1] == 0x80);
                  expect (event[2] == 0xC0);
              });

        test ("all status values",
              [&] ()
              {
                  const uint8_t buf[] = { 0x01 };
                  expect (Sysex8 (1_gr, SysexStatus::complete,  0, std::span (buf)).status () == SysexStatus::complete);
                  expect (Sysex8 (1_gr, SysexStatus::start,     0, std::span (buf)).status () == SysexStatus::start);
                  expect (Sysex8 (1_gr, SysexStatus::continue_, 0, std::span (buf)).status () == SysexStatus::continue_);
                  expect (Sysex8 (1_gr, SysexStatus::end,       0, std::span (buf)).status () == SysexStatus::end);
              });

        test ("Sysex8EndType::valid → numBytes 0x1, all data zero",
              [&] ()
              {
                  Sysex8 event (1_gr, 0x42, Sysex8EndType::valid);
                  expect (event.status () == SysexStatus::end);
                  expect (event.streamId () == 0x42);
                  expect (event.numBytes () == 0x1);
                  for (int i = 0; i < 13; ++i)
                      expect (event[i] == 0);
              });

        test ("Sysex8EndType::unknown → numBytes 0xF",
              [&] ()
              {
                  Sysex8 event (1_gr, 0x42, Sysex8EndType::unknown);
                  expect (event.status () == SysexStatus::end);
                  expect (event.numBytes () == 0xF);
              });

        test ("roundtrip via words",
              [&] ()
              {
                  const uint8_t buf[] = { 0xFF, 0x80, 0x42 };
                  Sysex8 event (1_gr, SysexStatus::complete, 0xAB, std::span (buf));
                  Sysex8 event2 (Packet { event.words () });
                  expect (event2.userGroup () == 1);
                  expect (event2.status () == SysexStatus::complete);
                  expect (event2.streamId () == 0xAB);
                  expect (event2.numBytes () == 4);
                  expect (event2[0] == 0xFF);
                  expect (event2[1] == 0x80);
                  expect (event2[2] == 0x42);
              });

        test ("factory: ≤13 bytes → complete, correct numBytes",
              [&] ()
              {
                  const uint8_t buf[] = { 0x41, 0x10, 0x42 };
                  int count = 0;
                  for (const auto& e : makeSysex8Packets (1_gr, 0x01, std::span (buf)))
                  {
                    ++count;
                    expect (e.status () == SysexStatus::complete);
                    expect (e.numBytes () == 4); // 3 data + 1 stream ID
                    expect (e[0] == 0x41);
                    expect (e[2] == 0x42);
                  }
                  expect (count == 1);
              });

        test ("factory: 14-byte span → start + end",
              [&] ()
              {
                  const uint8_t buf[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14 };
                  int count = 0;
                  for (const auto& e : makeSysex8Packets (1_gr, 0x01, std::span (buf)))
                  {
                    if (count == 0)
                    {
                        expect (e.status () == SysexStatus::start);
                        expect (e.numBytes () == 14);
                    }
                    else if (count == 1)
                    {
                        expect (e.status () == SysexStatus::end);
                        expect (e.numBytes () == 2); // 1 data byte + 1 stream ID
                        expect (e[0] == 14);
                    }
                    ++count;
                  }
                  expect (count == 2);
              });

        test ("factory: 27-byte span → start + continue + end",
              [&] ()
              {
                  const uint8_t buf[] = {
                      1,  2,  3,  4,  5,  6,  7,  8,  9,  10, 11, 12, 13,
                      14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26,
                      27
                  };
                  int count = 0;
                  for (const auto& e : makeSysex8Packets (1_gr, 0x01, std::span (buf)))
                  {
                    if (count == 0)
                    {
                        expect (e.status () == SysexStatus::start);
                        expect (e.numBytes () == 14);
                    }
                    else if (count == 1)
                    {
                        expect (e.status () == SysexStatus::continue_);
                        expect (e.numBytes () == 14);
                    }
                    else if (count == 2)
                    {
                        expect (e.status () == SysexStatus::end);
                        expect (e.numBytes () == 2); // 1 data byte + 1 stream ID
                        expect (e[0] == 27);
                    }
                    ++count;
                  }
                  expect (count == 3);
              });


        test ("wire layout",
              [&] ()
              {
                  const uint8_t buf[] { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13 };
                  Sysex8 p (1_gr, SysexStatus::start, 5, std::span (buf));
                  expectEquals (hexWord (p.word (0)), hexWord (0x501E0501u));
                  expectEquals (hexWord (p.word (1)), hexWord (0x02030405u));
                  expectEquals (hexWord (p.word (2)), hexWord (0x06070809u));
                  expectEquals (hexWord (p.word (3)), hexWord (0x0A0B0C0Du));
                  expectEquals (p.size (), 4);
              });
    }
};

static Test_ScopeSysex8 testScopeSysex8;

class Test_ScopeMixedDataSet : public TestSuite
{
public:
    Test_ScopeMixedDataSet ()
    : TestSuite ("Packet MixedDataSet", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        test ("header construction",
              [&] ()
              {
                  MixedDataSetHeader e (2_gr, 3, 100, 4, 1, 0x0041, 0x0010, 0x01, 0x02);
                  expect (e.userGroup ()    == 2);
                  expect (e.mdsId ()        == 3);
                  expect (e.numValidBytes () == 100);
                  expect (e.numChunks ()    == 4);
                  expect (e.chunkNumber ()  == 1);
                  expect (e.manufacturerId () == 0x0041);
                  expect (e.deviceId ()      == 0x0010);
                  expect (e.subId1 ()        == 0x01);
                  expect (e.subId2 ()        == 0x02);
                  expect (e.status ()        == SysexStatus::mdsHeader);
              });

        test ("header roundtrip via words",
              [&] ()
              {
                  MixedDataSetHeader e (1_gr, 5, 28, 2, 1, 0x1234, 0x5678, 0xAB, 0xCD);
                  MixedDataSetHeader e2 (Packet { e.words () });
                  expect (e2.userGroup ()     == 1);
                  expect (e2.mdsId ()         == 5);
                  expect (e2.numValidBytes () == 28);
                  expect (e2.numChunks ()     == 2);
                  expect (e2.chunkNumber ()   == 1);
                  expect (e2.manufacturerId () == 0x1234);
                  expect (e2.deviceId ()      == 0x5678);
                  expect (e2.subId1 ()        == 0xAB);
                  expect (e2.subId2 ()        == 0xCD);
              });

        test ("payload span construction",
              [&] ()
              {
                  const uint8_t buf[] = { 0x01, 0x02, 0x03, 0x04 };
                  MixedDataSetPayload e (1_gr, 7, std::span (buf));
                  expect (e.userGroup () == 1);
                  expect (e.mdsId ()    == 7);
                  expect (e.status ()   == SysexStatus::mdsPayload);
                  expect (e[0] == 0x01);
                  expect (e[1] == 0x02);
                  expect (e[2] == 0x03);
                  expect (e[3] == 0x04);
                  expect (e[4] == 0);
              });

        test ("payload empty span → all data zero",
              [&] ()
              {
                  MixedDataSetPayload e (1_gr, 1, std::span<const uint8_t> {});
                  for (int i = 0; i < 14; ++i)
                      expect (e[i] == 0);
              });

        test ("payload 14-byte span fills all slots",
              [&] ()
              {
                  const uint8_t buf[] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14 };
                  MixedDataSetPayload e (1_gr, 1, std::span (buf));
                  for (int i = 0; i < 14; ++i)
                      expect (e[i] == i + 1);
              });

        test ("payload full 8-bit data preserved",
              [&] ()
              {
                  const uint8_t buf[] = { 0xFF, 0x80, 0xC0 };
                  MixedDataSetPayload e (1_gr, 1, std::span (buf));
                  expect (e[0] == 0xFF);
                  expect (e[1] == 0x80);
                  expect (e[2] == 0xC0);
              });


        // bytes 1, 2, 3... of the given length
        auto counting = [] (int n)
        {
            std::vector<uint8_t> v;
            for (int i = 0; i < n; ++i)
                v.push_back (static_cast<uint8_t> (i + 1));
            return v;
        };

        test ("factory: a chunk's valid byte count takes in its Header and every byte of its Payload UMPs",
              [&] ()
              {
                  // data bytes, valid bytes (16 for the Header, 2 more than its data for each Payload UMP), payloads
                  for (const auto& [length, validBytes, numPayloads] :
                       { std::tuple { 3, 21, 1 }, std::tuple { 14, 32, 1 }, std::tuple { 15, 35, 2 },
                         std::tuple { 30, 52, 3 } })
                  {
                      const auto data    = counting (length);
                      const auto packets = makeMixedDataSetPackets (1_gr, 2, 0x0041, 0x10, 0x01, 0x02, data);
                      expectEquals ((int) packets.size (), 1 + numPayloads);

                      const MixedDataSetHeader h { packets[0] };
                      expect (h.status () == SysexStatus::mdsHeader);
                      expectEquals ((int) h.mdsId (), 2);
                      expectEquals ((int) h.numValidBytes (), validBytes);
                      expectEquals ((int) h.numChunks (), 1);
                      expectEquals ((int) h.chunkNumber (), 1);
                      expectEquals ((int) h.manufacturerId (), 0x0041);

                      std::vector<uint8_t> sent;
                      for (size_t i = 1; i < packets.size (); ++i)
                          for (int b = 0; b < MixedDataSetPayload::maxDataBytes; ++b)
                              sent.push_back (static_cast<uint8_t> (MixedDataSetPayload (packets[i])[b]));
                      expect (std::equal (data.begin (), data.end (), sent.begin ()));
                      expect (std::all_of (sent.begin () + length, sent.end (), [] (uint8_t b) { return b == 0; }),
                              "pad bytes are zero");
                  }
              });

        test ("factory: no data is a Header alone",
              [&] ()
              {
                  const auto packets = makeMixedDataSetPackets (1_gr, 2, 0x0041, 0x10, 0x01, 0x02, {});
                  expectEquals ((int) packets.size (), 1);
                  const MixedDataSetHeader h { packets[0] };
                  expectEquals ((int) h.numValidBytes (), 16);
                  expectEquals ((int) h.numChunks (), 1);
                  expectEquals ((int) h.chunkNumber (), 1);
              });

        test ("factory: data too big for one chunk's 16 bit valid byte count is split into chunks",
              [&] ()
              {
                  // 65535 valid bytes are a Header, 4094 full Payload UMPs and one with 13 data bytes
                  constexpr int most = 4094 * 14 + 13;

                  const auto one = makeMixedDataSetPackets (1_gr, 2, 0x0041, 0x10, 0x01, 0x02, counting (most));
                  expectEquals ((int) one.size (), 1 + 4095);
                  expectEquals ((int) MixedDataSetHeader (one[0]).numValidBytes (), 0xFFFF);
                  expectEquals ((int) MixedDataSetHeader (one[0]).numChunks (), 1);

                  const auto data = counting (most + 1);
                  const auto two  = makeMixedDataSetPackets (1_gr, 2, 0x0041, 0x10, 0x01, 0x02, data);
                  expectEquals ((int) two.size (), 1 + 4095 + 2);

                  const MixedDataSetHeader first { two[0] };
                  expectEquals ((int) first.numValidBytes (), 0xFFFF);
                  expectEquals ((int) first.numChunks (), 2);
                  expectEquals ((int) first.chunkNumber (), 1);

                  const MixedDataSetHeader second { two[1 + 4095] };
                  expect (second.status () == SysexStatus::mdsHeader);
                  expectEquals ((int) second.numValidBytes (), 16 + 2 + 1);
                  expectEquals ((int) second.numChunks (), 2);
                  expectEquals ((int) second.chunkNumber (), 2);
                  expectEquals ((int) second.mdsId (), 2);
                  expectEquals ((int) second.manufacturerId (), 0x0041);
                  expectEquals ((int) second.deviceId (), 0x10);
                  expectEquals ((int) second.subId1 (), 1);
                  expectEquals ((int) second.subId2 (), 2);
                  expectEquals (MixedDataSetPayload (two.back ())[0], (int) data.back ());
              });

        test ("wire layout",
              [&] ()
              {
                  MixedDataSetHeader h (2_gr, 3, 100, 1, 1, 0x41, 0x10, 1, 2);
                  expectEquals (hexWord (h.word (0)), hexWord (0x51830064u));
                  expectEquals (hexWord (h.word (1)), hexWord (0x00010001u));
                  expectEquals (hexWord (h.word (2)), hexWord (0x00410010u));
                  expectEquals (hexWord (h.word (3)), hexWord (0x00010002u));

                  const uint8_t buf[] { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14 };
                  MixedDataSetPayload p (1_gr, 2, std::span (buf));
                  expectEquals (hexWord (p.word (0)), hexWord (0x50920102u));
                  expectEquals (hexWord (p.word (1)), hexWord (0x03040506u));
                  expectEquals (hexWord (p.word (2)), hexWord (0x0708090Au));
                  expectEquals (hexWord (p.word (3)), hexWord (0x0B0C0D0Eu));
              });
    }
};

static Test_ScopeMixedDataSet testScopeMixedDataSet;

class Test_ScopeMdsManufacturerId : public TestSuite
{
public:
    Test_ScopeMdsManufacturerId ()
    : TestSuite ("Packet MdsManufacturerId", "midi")
    {
    }

    void runTest () override
    {
        auto roundtrip = [&] (MidiByte id1, MidiByte id2, MidiByte id3)
        {
            const int mds = scope::mfrIdToMdsFormat (id1, id2, id3);
            const auto [r1, r2, r3] = scope::mdsFormatToMfrId (mds);
            expect (r1 == id1);
            expect (r2 == id2);
            expect (r3 == id3);
        };

        test ("1-byte IDs roundtrip",
              [&] ()
              {
                  roundtrip (0x01, 0, 0);   // Roland
                  roundtrip (0x07, 0, 0);   // Kurzweil
                  roundtrip (0x41, 0, 0);   // Roland (extended range)
                  roundtrip (0x7F, 0, 0);   // max 1-byte value
              });

        test ("3-byte IDs roundtrip",
              [&] ()
              {
                  roundtrip (0x00, 0x00, 0x01);  // Sequential / Dave Smith
                  roundtrip (0x00, 0x01, 0x0B);  // Korg
                  roundtrip (0x00, 0x20, 0x29);  // Focusrite
                  roundtrip (0x00, 0x7F, 0x7F);  // max 3-byte values
              });

        test ("1-byte: high bit of mds word clear",
              [&] ()
              {
                  const int mds = scope::mfrIdToMdsFormat (0x41);
                  expect ((mds & 0x8000) == 0);
                  expect (mds == 0x41);
              });

        test ("3-byte: high bit of mds word set",
              [&] ()
              {
                  const int mds = scope::mfrIdToMdsFormat (0x00, 0x20, 0x29);
                  expect ((mds & 0x8000) != 0);
              });
    }
};

static Test_ScopeMdsManufacturerId testScopeMdsManufacturerId;
