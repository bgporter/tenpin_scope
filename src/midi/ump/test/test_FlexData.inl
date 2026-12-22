// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/test/midiTestHelpers.h"

class Test_ScopeFlexData : public TestSuite
{
public:
    Test_ScopeFlexData ()
    : TestSuite ("Packet FlexData", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        test ("bpmToTenNs: 120 BPM", [&] () { expect (bpmToTenNs (120.0) == 50'000'000u); });

        test ("bpmToTenNs: 60 BPM", [&] () { expect (bpmToTenNs (60.0) == 100'000'000u); });

        test ("tenNsToBpm: roundtrip 120 BPM",
              [&] ()
              {
                  const double result = tenNsToBpm (bpmToTenNs (120.0));
                  expect (std::abs (result - 120.0) < 0.001);
              });

        test ("tenNsToBpm: roundtrip 93.5 BPM",
              [&] ()
              {
                  const double result = tenNsToBpm (bpmToTenNs (93.5));
                  expect (std::abs (result - 93.5) < 0.01);
              });

        test ("SetTempo construction at 120 BPM",
              [&] ()
              {
                  SetTempo e (2_gr, 120.0);
                  expect (e.userGroup () == 2);
                  expect (e.format () == FlexDataFormat::complete);
                  expect (e.address () == FlexDataAddress::group);
                  expect (e.channel () == 0);
                  expect (e.statusBank () == FlexDataStatusBank::setupAndPerformance);
                  expect (e.status () == static_cast<int> (SetupAndPerformanceStatus::setTempo));
                  expect (e.tenNsPerQuarterNote () == 50'000'000u);
              });

        test ("SetTempo construction at 60 BPM",
              [&] ()
              {
                  SetTempo e (1_gr, 60.0);
                  expect (e.tenNsPerQuarterNote () == 100'000'000u);
              });

        test ("SetTempo messageType is flexData",
              [&] ()
              {
                  SetTempo e (1_gr, 120.0);
                  expect (e.messageType () == MessageTypes::flexData);
              });

        test ("SetTempo roundtrip via words",
              [&] ()
              {
                  SetTempo e (3_gr, 120.0);
                  SetTempo e2 (Packet { e.words () });
                  expect (e2.userGroup () == 3);
                  expect (e2.format () == FlexDataFormat::complete);
                  expect (e2.address () == FlexDataAddress::group);
                  expect (e2.statusBank () == FlexDataStatusBank::setupAndPerformance);
                  expect (e2.status () == static_cast<int> (SetupAndPerformanceStatus::setTempo));
                  expect (e2.tenNsPerQuarterNote () == 50'000'000u);
              });

        test ("FlexData base: Word 0 fields parse correctly",
              [&] ()
              {
                  SetTempo src (1_gr, 120.0);
                  FlexData e (Packet { src.words () });
                  expect (e.userGroup () == 1);
                  expect (e.format () == FlexDataFormat::complete);
                  expect (e.address () == FlexDataAddress::group);
                  expect (e.channel () == 0);
                  expect (e.statusBank () == FlexDataStatusBank::setupAndPerformance);
                  expect (e.status () == static_cast<int> (SetupAndPerformanceStatus::setTempo));
              });

        test ("SetTimeSignature construction",
              [&] ()
              {
                  SetTimeSignature e (2_gr, 4, 2, 8);
                  expect (e.userGroup () == 2);
                  expect (e.format () == FlexDataFormat::complete);
                  expect (e.address () == FlexDataAddress::group);
                  expect (e.statusBank () == FlexDataStatusBank::setupAndPerformance);
                  expect (e.status () == static_cast<int> (SetupAndPerformanceStatus::setTimeSignature));
                  expect (e.numerator () == 4);
                  expect (e.denominatorPower () == 2);
                  expect (e.num32ndNotes () == 8);
              });

        test ("SetTimeSignature: 6/8",
              [&] ()
              {
                  SetTimeSignature e (1_gr, 6, 3, 8);
                  expect (e.numerator () == 6);
                  expect (e.denominatorPower () == 3);
                  expect (e.num32ndNotes () == 8);
              });

        test ("SetTimeSignature roundtrip via words",
              [&] ()
              {
                  SetTimeSignature e (1_gr, 4, 2, 8);
                  SetTimeSignature e2 (Packet { e.words () });
                  expect (e2.userGroup () == 1);
                  expect (e2.numerator () == 4);
                  expect (e2.denominatorPower () == 2);
                  expect (e2.num32ndNotes () == 8);
                  expect (e2.status () == static_cast<int> (SetupAndPerformanceStatus::setTimeSignature));
              });

        test ("SetMetronome construction",
              [&] ()
              {
                  SetMetronome e (1_gr, 24, 4, 0, 0, 2, 0);
                  expect (e.userGroup () == 1);
                  expect (e.format () == FlexDataFormat::complete);
                  expect (e.address () == FlexDataAddress::group);
                  expect (e.statusBank () == FlexDataStatusBank::setupAndPerformance);
                  expect (e.status () == static_cast<int> (SetupAndPerformanceStatus::setMetronome));
                  expect (e.numClocksPerPrimaryClick () == 24);
                  expect (e.barAccentPart1 () == 4);
                  expect (e.barAccentPart2 () == 0);
                  expect (e.barAccentPart3 () == 0);
                  expect (e.numSubdivisionClicks1 () == 2);
                  expect (e.numSubdivisionClicks2 () == 0);
              });

        test ("SetMetronome: 5/4 (3+2) with subdivisions",
              [&] ()
              {
                  SetMetronome e (1_gr, 12, 3, 2, 0, 3, 2);
                  expect (e.numClocksPerPrimaryClick () == 12);
                  expect (e.barAccentPart1 () == 3);
                  expect (e.barAccentPart2 () == 2);
                  expect (e.barAccentPart3 () == 0);
                  expect (e.numSubdivisionClicks1 () == 3);
                  expect (e.numSubdivisionClicks2 () == 2);
              });

        test ("SetKeySignature: sharpsFlats sign extension",
              [&] ()
              {
                  // Verify the computed member sign-extends the raw 4-bit value correctly.
                  // We test by constructing events with known signed values and reading back.
                  expect (SetKeySignature (1_gr, 0, TonicNote::c).sharpsFlats () == 0);
                  expect (SetKeySignature (1_gr, 7, TonicNote::g).sharpsFlats () == 7);
                  expect (SetKeySignature (1_gr, -1, TonicNote::f).sharpsFlats () == -1);
                  expect (SetKeySignature (1_gr, -7, TonicNote::a).sharpsFlats () == -7);
                  expect (SetKeySignature (1_gr, -8, TonicNote::unknown).sharpsFlats () == -8);
              });

        test ("SetKeySignature construction: C major",
              [&] ()
              {
                  SetKeySignature e (2_gr, 0, TonicNote::c);
                  expect (e.userGroup () == 2);
                  expect (e.format () == FlexDataFormat::complete);
                  expect (e.address () == FlexDataAddress::group);
                  expect (e.statusBank () == FlexDataStatusBank::setupAndPerformance);
                  expect (e.status () == static_cast<int> (SetupAndPerformanceStatus::setKeySignature));
                  expect (e.sharpsFlats () == 0);
                  expect (e.tonicNote () == TonicNote::c);
              });

        test ("SetKeySignature construction: G major (1 sharp)",
              [&] ()
              {
                  SetKeySignature e (1_gr, 1, TonicNote::g);
                  expect (e.sharpsFlats () == 1);
                  expect (e.tonicNote () == TonicNote::g);
              });

        test ("SetKeySignature construction: Bb major (2 flats)",
              [&] ()
              {
                  SetKeySignature e (1_gr, -2, TonicNote::b);
                  expect (e.sharpsFlats () == -2);
                  expect (e.tonicNote () == TonicNote::b);
              });

        test ("SetKeySignature construction: unknown key",
              [&] ()
              {
                  SetKeySignature e (1_gr, -8, TonicNote::unknown);
                  expect (e.sharpsFlats () == -8);
                  expect (e.tonicNote () == TonicNote::unknown);
              });

        test ("SetKeySignature roundtrip via words",
              [&] ()
              {
                  SetKeySignature e (3_gr, -3, TonicNote::e);
                  SetKeySignature e2 (Packet { e.words () });
                  expect (e2.userGroup () == 3);
                  expect (e2.sharpsFlats () == -3);
                  expect (e2.tonicNote () == TonicNote::e);
                  expect (e2.statusBank () == FlexDataStatusBank::setupAndPerformance);
                  expect (e2.status () == static_cast<int> (SetupAndPerformanceStatus::setKeySignature));
              });

        test ("SetMetronome roundtrip via words",
              [&] ()
              {
                  SetMetronome e (2_gr, 12, 3, 2, 0, 3, 2);
                  SetMetronome e2 (Packet { e.words () });
                  expect (e2.userGroup () == 2);
                  expect (e2.numClocksPerPrimaryClick () == 12);
                  expect (e2.barAccentPart1 () == 3);
                  expect (e2.barAccentPart2 () == 2);
                  expect (e2.barAccentPart3 () == 0);
                  expect (e2.numSubdivisionClicks1 () == 3);
                  expect (e2.numSubdivisionClicks2 () == 2);
              });

        test ("SetChord: no chord",
              [&] ()
              {
                  SetChord e (1_gr, 0, TonicNote::unknown, ChordType::noChord);
                  expect (e.chordType () == ChordType::noChord);
                  expect (e.chordTonic () == TonicNote::unknown);
                  expect (e.messageType () == MessageTypes::flexData);
              });

        test ("SetChord: BbMin construction",
              [&] ()
              {
                  SetChord e (1_gr, -1, TonicNote::b, ChordType::minor);
                  expect (e.chordSharpsFlats () == -1);
                  expect (e.chordTonic () == TonicNote::b);
                  expect (e.chordType () == ChordType::minor);
                  expect (e.statusBank () == FlexDataStatusBank::setupAndPerformance);
                  expect (e.status () == static_cast<int> (SetupAndPerformanceStatus::setChord));
                  expect (e.messageType () == MessageTypes::flexData);
              });

        test ("SetChord: chordSharpsFlats sign extension",
              [&] ()
              {
                  expect (SetChord (1_gr, 0, TonicNote::c, ChordType::major).chordSharpsFlats () == 0);
                  expect (SetChord (1_gr, 2, TonicNote::c, ChordType::major).chordSharpsFlats () == 2);
                  expect (SetChord (1_gr, -1, TonicNote::b, ChordType::minor).chordSharpsFlats () == -1);
                  expect (SetChord (1_gr, -2, TonicNote::b, ChordType::minor).chordSharpsFlats () == -2);
              });

        test ("SetChord: bassSharpsFlats sentinel and sign extension",
              [&] ()
              {
                  SetChord e (1_gr, 0, TonicNote::c, ChordType::major);
                  expect (e.bassSharpsFlats () == -8); // default: same as chord tonic

                  e.bassSharpsFlats (1);
                  expect (e.bassSharpsFlats () == 1);

                  e.bassSharpsFlats (-2);
                  expect (e.bassSharpsFlats () == -2);
              });

        test ("SetChord: alterations",
              [&] ()
              {
                  SetChord e (1_gr, 0, TonicNote::c, ChordType::major7th);
                  e.alter1Type (AlterationType::raise);
                  e.alter1Degree (11);
                  expect (e.alter1Type () == AlterationType::raise);
                  expect (e.alter1Degree () == 11);
                  expect (e.alter2Type () == AlterationType::none);
              });

        test ("SetChord: bass fields",
              [&] ()
              {
                  SetChord e (1_gr, 0, TonicNote::d, ChordType::major);
                  e.bassSharpsFlats (1);
                  e.bassNote (TonicNote::f);
                  expect (e.bassSharpsFlats () == 1);
                  expect (e.bassNote () == TonicNote::f);
                  expect (e.bassChordType () == ChordType::noChord);
              });

        test ("makeFlexDataTextPackets: complete packet for short text",
              [&] ()
              {
                  std::vector<FlexDataText> packets;
                  packets = makeFlexDataTextPackets (1_gr, FlexDataStatusBank::metadataText, static_cast<int> (MetadataTextStatus::composerName), "Bach");
                  expect (packets.size () == 1u);
                  expect (packets[0].format () == FlexDataFormat::complete);
              });

        test ("FlexDataText: byte access",
              [&] ()
              {
                  std::vector<FlexDataText> packets;
                  packets = makeFlexDataTextPackets (1_gr, FlexDataStatusBank::metadataText, static_cast<int> (MetadataTextStatus::composerName), "Hello");
                  const auto& e = packets[0];
                  expect (e[0] == 'H');
                  expect (e[1] == 'e');
                  expect (e[2] == 'l');
                  expect (e[3] == 'l');
                  expect (e[4] == 'o');
                  expect (e[5] == 0);
              });

        test ("FlexDataText: event name from status",
              [&] ()
              {
                  std::vector<FlexDataText> packets;
                  packets = makeFlexDataTextPackets (1_gr, FlexDataStatusBank::metadataText, static_cast<int> (MetadataTextStatus::arrangerName), "x");
                  expect (juce::String (packetName (packets[0])) == juce::String ("Flex Data: Arranger Name"));

                  packets.clear ();
                  packets = makeFlexDataTextPackets (1_gr, FlexDataStatusBank::performanceText, static_cast<int> (PerformanceTextStatus::lyrics), "x");
                  expect (juce::String (packetName (packets[0])) == juce::String ("Flex Data: Lyrics"));
              });

        test ("makeFlexDataTextPackets: multi-packet for long text",
              [&] ()
              {
                  std::vector<FlexDataText> packets;
                                    // 25 chars -> ceil(25/12) = 3 packets
                  packets = makeFlexDataTextPackets (1_gr, FlexDataStatusBank::metadataText, static_cast<int> (MetadataTextStatus::compositionName), "Brandenburg Concerto No 3");
                  expect (packets.size () == 3u);

                  expect (packets[0].format () == FlexDataFormat::start);
                  expect (packets[1].format () == FlexDataFormat::continue_);
                  expect (packets[2].format () == FlexDataFormat::end);
                  // First char of each packet
                  expect (packets[0][0] == 'B');
                  expect (packets[1][0] == 'C'); // byte 12 of "Brandenburg Concerto No 3"
                  expect (packets[2][0] == '3'); // byte 24 = last char
              });

        test ("FlexDataText: roundtrip via words",
              [&] ()
              {
                  std::vector<FlexDataText> packets;
                  packets = makeFlexDataTextPackets (1_gr, FlexDataStatusBank::performanceText, static_cast<int> (PerformanceTextStatus::lyrics), "Twinkle");
                  const auto& src    = packets[0];
                  FlexDataText e2 (Packet { src.words () });
                  expect (e2.format () == FlexDataFormat::complete);
                  expect (juce::String (packetName (e2)) == juce::String ("Flex Data: Lyrics"));
                  for (int i = 0; i < 7; ++i)
                      expect (e2[i] == src[i]);
                  expect (e2[7] == 0);
              });

        test ("SetChord: roundtrip via words (DMaj/F#)",
              [&] ()
              {
                  SetChord src (1_gr, 0, TonicNote::d, ChordType::major);
                  src.bassSharpsFlats (1);
                  src.bassNote (TonicNote::f);
                  SetChord e2 (Packet { src.words () });
                  expect (e2.chordSharpsFlats () == 0);
                  expect (e2.chordTonic () == TonicNote::d);
                  expect (e2.chordType () == ChordType::major);
                  expect (e2.bassSharpsFlats () == 1);
                  expect (e2.bassNote () == TonicNote::f);
                  expect (e2.bassChordType () == ChordType::noChord);
                  expect (e2.alter1Type () == AlterationType::none);
              });

        test ("wire layout",
              [&] ()
              {
                  SetTempo tempo (1_gr, 120.0);
                  expectEquals (hexWord (tempo.word (0)), hexWord (0xD0100000u));
                  expectEquals (hexWord (tempo.word (1)), hexWord (0x02FAF080u));
                  SetKeySignature key (1_gr, -2, TonicNote::b);
                  expectEquals (hexWord (key.word (0)), hexWord (0xD0100005u));
                  expectEquals (hexWord (key.word (1)), hexWord (0xE2000000u));
                  expectEquals (key.size (), 4);
              });
    }
};

static Test_ScopeFlexData testScopeFlexData;
