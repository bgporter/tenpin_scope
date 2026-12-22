// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "assemblyTestHelpers.h"

class Test_TextAssembler : public TestSuite
{
public:
    Test_TextAssembler ()
    : TestSuite ("TextAssembler", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        const auto composer = static_cast<int> (MetadataTextStatus::composerName);
        const auto lyrics   = static_cast<int> (PerformanceTextStatus::lyrics);

        test ("flex data text in one packet",
              [&] ()
              {
                  const auto out = assemble<TextAssembler> (
                      asPackets (makeFlexDataTextPackets (2_gr, FlexDataStatusBank::metadataText, composer, "Bach")));
                  expectEquals ((int) out.size (), 1);
                  const TextMessage m { out[0].message };
                  expect (m.isFlexData ());
                  expectEquals (m.userGroup (), 2);
                  expectEquals (m.statusBank (), static_cast<int> (FlexDataStatusBank::metadataText));
                  expectEquals (m.status (), composer);
                  expect (out[0].bytes == bytesFrom ("Bach"));
              });

        test ("flex data text across packets",
              [&] ()
              {
                  const std::string text = "Brandenburg Concerto No 3";
                  const auto out         = assemble<TextAssembler> (
                      asPackets (makeFlexDataTextPackets (1_gr, FlexDataStatusBank::metadataText, composer, text)));
                  expectEquals ((int) out.size (), 1);
                  expect (out[0].bytes == bytesFrom (text));
                  expectEquals ((int) out[0].message.packetCount, 3);
              });

        test ("flex data texts with different statuses are assembled independently",
              [&] ()
              {
                  const auto a = makeFlexDataTextPackets (1_gr, FlexDataStatusBank::metadataText, composer,
                                                          "Johann Sebastian Bach");
                  const auto b = makeFlexDataTextPackets (1_gr, FlexDataStatusBank::performanceText, lyrics,
                                                          "Twinkle twinkle little star");
                  const auto out = assemble<TextAssembler> ({ a[0], b[0], a[1], b[1], b[2] });
                  expectEquals ((int) out.size (), 2);
                  expect (out[0].bytes == bytesFrom ("Johann Sebastian Bach"));
                  expect (out[1].bytes == bytesFrom ("Twinkle twinkle little star"));
              });

        test ("an end packet with no start is ignored",
              [&] ()
              {
                  const auto a = makeFlexDataTextPackets (1_gr, FlexDataStatusBank::metadataText, composer,
                                                          "Johann Sebastian Bach");
                  expect (assemble<TextAssembler> ({ a[1] }).empty ());
              });

        test ("a new start discards the unfinished text",
              [&] ()
              {
                  const auto a = makeFlexDataTextPackets (1_gr, FlexDataStatusBank::metadataText, composer,
                                                          "Johann Sebastian Bach");
                  const auto b = makeFlexDataTextPackets (1_gr, FlexDataStatusBank::metadataText, composer, "Bach");
                  const auto out = assemble<TextAssembler> ({ a[0], b[0] });
                  expectEquals ((int) out.size (), 1);
                  expect (out[0].bytes == bytesFrom ("Bach"));
              });

        test ("stream text: endpoint name",
              [&] ()
              {
                  const auto out = assemble<TextAssembler> (
                      asPackets (makeStreamTextPackets (StreamStatus::endpointNameNotification, 0, "MyDevice")));
                  expectEquals ((int) out.size (), 1);
                  const TextMessage m { out[0].message };
                  expect (m.type == MessageType::streamText);
                  expectEquals (m.status (), StreamStatus::endpointNameNotification);
                  expect (out[0].bytes == bytesFrom ("MyDevice"));
              });

        test ("stream text: two function block names at once",
              [&] ()
              {
                  const auto a = makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 1,
                                                        "Keyboard Controller");
                  const auto b = makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 2,
                                                        "Drum Pad Section");
                  const auto out = assemble<TextAssembler> ({ a[0], b[0], a[1], b[1] });
                  expectEquals ((int) out.size (), 2);
                  expectEquals (TextMessage (out[0].message).functionBlockNumber (), 1);
                  expect (out[0].bytes == bytesFrom ("Keyboard Controller"));
                  expectEquals (TextMessage (out[1].message).functionBlockNumber (), 2);
                  expect (out[1].bytes == bytesFrom ("Drum Pad Section"));
              });

        test ("stream text: endpoint name read from the wire layout",
              [&] ()
              {
                  // "Synth A" + "rp 2600" as start / end packets, text from byte 2 of word 0 (UMP 1.1, 7.1.6)
                  const Packet start { { 0xF4035379u, 0x6E746820u, 0x41000000u, 0 } };
                  const Packet end { { 0xFC037270u, 0x20323630u, 0x30000000u, 0 } };
                  const auto out = assemble<TextAssembler> ({ start, end });
                  expectEquals ((int) out.size (), 1);
                  expect (out[0].bytes == bytesFrom ("Synth Arp 2600"));
              });

        test ("stream text: function block name read from the wire layout",
              [&] ()
              {
                  // fb 5, "Pads" (UMP 1.1, 7.1.10)
                  const Packet complete { { 0xF0120550u, 0x61647300u, 0, 0 } };
                  const auto out = assemble<TextAssembler> ({ complete });
                  expectEquals ((int) out.size (), 1);
                  expectEquals (TextMessage (out[0].message).functionBlockNumber (), 5);
                  expect (out[0].bytes == bytesFrom ("Pads"));
              });

        test ("non-text flex data and stream packets are ignored",
              [&] ()
              {
                  expect (assemble<TextAssembler> ({ SetTempo (1_gr, 120.0), StartOfClip () }).empty ());
              });
    }
};

static Test_TextAssembler testTextAssembler;
