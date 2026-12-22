// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/test/midiTestHelpers.h"

class Test_ScopeStream : public TestSuite
{
public:
    Test_ScopeStream ()
    : TestSuite ("Packet Stream", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;
        test ("EndpointDiscovery: construction",
              [&] ()
              {
                  EndpointDiscovery e (1, 1, true, true, false, false, false);
                  expect (e.messageType () == MessageTypes::stream);
                  expect (e.format () == StreamFormat::complete);
                  expect (e.status () == StreamStatus::endpointDiscovery);
                  expect (e.umpVersionMajor () == 1);
                  expect (e.umpVersionMinor () == 1);
                  expect (e.requestEndpointInfo () == true);
                  expect (e.requestDeviceIdentity () == true);
                  expect (e.requestEndpointName () == false);
                  expect (e.requestProductInstanceId () == false);
                  expect (e.requestStreamConfig () == false);
              });

        test ("EndpointDiscovery: all flags",
              [&] ()
              {
                  EndpointDiscovery e (1, 1, true, true, true, true, true);
                  expect (e.requestEndpointInfo () == true);
                  expect (e.requestDeviceIdentity () == true);
                  expect (e.requestEndpointName () == true);
                  expect (e.requestProductInstanceId () == true);
                  expect (e.requestStreamConfig () == true);
              });

        test ("EndpointDiscovery: roundtrip via words",
              [&] ()
              {
                  EndpointDiscovery src (1, 1, true, false, true, false, true);
                  EndpointDiscovery e2 (Packet { src.words () });
                  expect (e2.messageType () == MessageTypes::stream);
                  expect (e2.status () == StreamStatus::endpointDiscovery);
                  expect (e2.umpVersionMajor () == 1);
                  expect (e2.umpVersionMinor () == 1);
                  expect (e2.requestEndpointInfo () == true);
                  expect (e2.requestDeviceIdentity () == false);
                  expect (e2.requestEndpointName () == true);
                  expect (e2.requestProductInstanceId () == false);
                  expect (e2.requestStreamConfig () == true);
              });

        test ("EndpointInfoNotification: construction",
              [&] ()
              {
                  EndpointInfoNotification e (1, 1, true, 3, true, true, false, true);
                  expect (e.messageType () == MessageTypes::stream);
                  expect (e.status () == StreamStatus::endpointInfoNotification);
                  expect (e.umpVersionMajor () == 1);
                  expect (e.umpVersionMinor () == 1);
                  expect (e.staticFunctionBlocks () == true);
                  expect (e.numFunctionBlocks () == 3);
                  expect (e.midi2Protocol () == true);
                  expect (e.midi1Protocol () == true);
                  expect (e.rxJrTimestamp () == false);
                  expect (e.txJrTimestamp () == true);
              });

        test ("EndpointInfoNotification: roundtrip via words",
              [&] ()
              {
                  EndpointInfoNotification src (1, 0, false, 5, true, false, true, false);
                  EndpointInfoNotification e2 (Packet { src.words () });
                  expect (e2.staticFunctionBlocks () == false);
                  expect (e2.numFunctionBlocks () == 5);
                  expect (e2.midi2Protocol () == true);
                  expect (e2.midi1Protocol () == false);
                  expect (e2.rxJrTimestamp () == true);
                  expect (e2.txJrTimestamp () == false);
              });

        test ("DeviceIdentityNotification: construction",
              [&] ()
              {
                  DeviceIdentityNotification e (0x00, 0x21, 0x09,
                                                     MidiWord (5), MidiWord (42),
                                                     1, 2, 3, 4);
                  expect (e.messageType () == MessageTypes::stream);
                  expect (e.status () == StreamStatus::deviceIdentityNotification);
                  expect (e.mfrId1 () == 0x00);
                  expect (e.mfrId2 () == 0x21);
                  expect (e.mfrId3 () == 0x09);
                  expect (e.deviceFamily () == 5);
                  expect (e.modelNumber () == 42);
                  expect (e.swRev1 () == 1);
                  expect (e.swRev2 () == 2);
                  expect (e.swRev3 () == 3);
                  expect (e.swRev4 () == 4);
              });

        test ("DeviceIdentityNotification: family/model LSB-MSB packing",
              [&] ()
              {
                  // 300 = 0b10_0101100 → LSB = 0x2C (44), MSB = 0x02
                  DeviceIdentityNotification e (0, 0, 0, MidiWord (300), MidiWord (300), 0, 0, 0, 0);
                  expect (e.deviceFamily () == 300);
                  expect (e.modelNumber () == 300);
              });

        test ("DeviceIdentityNotification: roundtrip via words",
              [&] ()
              {
                  DeviceIdentityNotification src (0x00, 0x41, 0x13,
                                                       MidiWord (7), MidiWord (99),
                                                       5, 6, 7, 8);
                  DeviceIdentityNotification e2 (Packet { src.words () });
                  expect (e2.mfrId1 () == 0x00);
                  expect (e2.mfrId2 () == 0x41);
                  expect (e2.mfrId3 () == 0x13);
                  expect (e2.deviceFamily () == 7);
                  expect (e2.modelNumber () == 99);
                  expect (e2.swRev1 () == 5);
                  expect (e2.swRev2 () == 6);
                  expect (e2.swRev3 () == 7);
                  expect (e2.swRev4 () == 8);
              });

        test ("StreamConfigurationRequest: MIDI 2.0 with JR timestamps",
              [&] ()
              {
                  StreamConfigurationRequest e (2, true, true);
                  expect (e.messageType () == MessageTypes::stream);
                  expect (e.status () == StreamStatus::streamConfigRequest);
                  expect (e.protocol () == 2);
                  expect (e.rxJrTimestamp () == true);
                  expect (e.txJrTimestamp () == true);
              });

        test ("StreamConfigurationRequest: MIDI 1.0 without JR timestamps",
              [&] ()
              {
                  StreamConfigurationRequest e (1, false, false);
                  expect (e.protocol () == 1);
                  expect (e.rxJrTimestamp () == false);
                  expect (e.txJrTimestamp () == false);
              });

        test ("StreamConfigurationRequest: roundtrip via words",
              [&] ()
              {
                  StreamConfigurationRequest src (2, true, false);
                  StreamConfigurationRequest e2 (Packet { src.words () });
                  expect (e2.status () == StreamStatus::streamConfigRequest);
                  expect (e2.protocol () == 2);
                  expect (e2.rxJrTimestamp () == true);
                  expect (e2.txJrTimestamp () == false);
              });

        test ("StreamConfigurationNotification: construction",
              [&] ()
              {
                  StreamConfigurationNotification e (2, false, true);
                  expect (e.messageType () == MessageTypes::stream);
                  expect (e.status () == StreamStatus::streamConfigNotification);
                  expect (e.protocol () == 2);
                  expect (e.rxJrTimestamp () == false);
                  expect (e.txJrTimestamp () == true);
              });

        test ("FunctionBlockDiscovery: request both",
              [&] ()
              {
                  FunctionBlockDiscovery e (0, true, true);
                  expect (e.messageType () == MessageTypes::stream);
                  expect (e.status () == StreamStatus::functionBlockDiscovery);
                  expect (e.functionBlockNumber () == 0);
                  expect (e.requestInfo () == true);
                  expect (e.requestName () == true);
              });

        test ("FunctionBlockDiscovery: all blocks, info only",
              [&] ()
              {
                  FunctionBlockDiscovery e (0xFF, true, false);
                  expect (e.functionBlockNumber () == 0xFF);
                  expect (e.requestInfo () == true);
                  expect (e.requestName () == false);
              });

        test ("FunctionBlockInfoNotification: construction",
              [&] ()
              {
                  FunctionBlockInfoNotification e (true, 2, 1, 0, 3, 0, 4, 2, 16);
                  expect (e.messageType () == MessageTypes::stream);
                  expect (e.status () == StreamStatus::functionBlockInfoNotification);
                  expect (e.active () == true);
                  expect (e.functionBlockNumber () == 2);
                  expect (e.uiHint () == 1);
                  expect (e.midi1 () == 0);
                  expect (e.direction () == 3);
                  expect (e.firstGroup () == 0);
                  expect (e.numGroups () == 4);
                  expect (e.midiCiVersion () == 2);
                  expect (e.maxSysex8Streams () == 16);
              });

        test ("StartOfClip: construction",
              [&] ()
              {
                  StartOfClip e;
                  expect (e.messageType () == MessageTypes::stream);
                  expect (e.status () == StreamStatus::startOfClip);
                  expect (e.format () == StreamFormat::complete);
                  expect (juce::String (packetName (e)) == juce::String ("Stream: Start of Clip"));
              });

        test ("EndOfClip: construction",
              [&] ()
              {
                  EndOfClip e;
                  expect (e.messageType () == MessageTypes::stream);
                  expect (e.status () == StreamStatus::endOfClip);
                  expect (juce::String (packetName (e)) == juce::String ("Stream: End of Clip"));
              });

        test ("endpoint name: text starts in word 0, 14 bytes per packet (UMP 1.1, 7.1.6)",
              [&] ()
              {
                  const auto packets = makeStreamTextPackets (StreamStatus::endpointNameNotification, 0, "MyDevice");
                  expectEquals ((int) packets.size (), 1);
                  expectEquals (hexWord (packets[0].word (0)), hexWord (0xF0034D79u)); // 'M' 'y'
                  expectEquals (hexWord (packets[0].word (1)), hexWord (0x44657669u)); // 'D' 'e' 'v' 'i'
                  expectEquals (hexWord (packets[0].word (2)), hexWord (0x63650000u)); // 'c' 'e'
                  expectEquals (hexWord (packets[0].word (3)), hexWord (0x00000000u));
                  expectEquals (packets[0].textSize (), 14);
                  expect (packets[0][0] == 'M');
                  expect (packets[0][2] == 'D');
              });

        test ("endpoint name: 25 characters split as 14 + 11",
              [&] ()
              {
                  const auto packets =
                      makeStreamTextPackets (StreamStatus::endpointNameNotification, 0, "My Very Long Device Name!");
                  expectEquals ((int) packets.size (), 2);
                  expect (packets[0].format () == StreamFormat::start);
                  expect (packets[1].format () == StreamFormat::end);
                  expectEquals (hexWord (packets[0].word (3)), hexWord (0x6E672044u)); // "ng D"
                  expectEquals (hexWord (packets[1].word (0)), hexWord (0xFC036576u)); // end, 'e' 'v'
              });

        test ("product instance ID uses the endpoint name layout",
              [&] ()
              {
                  const auto packets = makeStreamTextPackets (StreamStatus::productInstanceId, 0, "SN12345");
                  expectEquals ((int) packets.size (), 1);
                  expectEquals (hexWord (packets[0].word (0)), hexWord (0xF004534Eu)); // 'S' 'N'
                  expectEquals (hexWord (packets[0].word (1)), hexWord (0x31323334u)); // "1234"
                  expectEquals (hexWord (packets[0].word (2)), hexWord (0x35000000u)); // "5"
              });

        test ("function block name: block number in byte 2, 13 text bytes per packet (UMP 1.1, 7.1.10)",
              [&] ()
              {
                  const auto packets = makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 3, "Keys");
                  expectEquals ((int) packets.size (), 1);
                  expectEquals (hexWord (packets[0].word (0)), hexWord (0xF012034Bu)); // fb 3, 'K'
                  expectEquals (hexWord (packets[0].word (1)), hexWord (0x65797300u)); // 'e' 'y' 's'
                  expectEquals (packets[0].functionBlockNumber (), 3);
                  expectEquals (packets[0].textSize (), 13);
                  expect (packets[0][0] == 'K');
                  expect (packets[0][4] == 0);

                  // 26 characters fit in two packets, 27 need three
                  expectEquals ((int) makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 0,
                                                             std::string (26, 'x'))
                                    .size (),
                                2);
                  expectEquals ((int) makeStreamTextPackets (StreamStatus::functionBlockNameNotification, 0,
                                                             std::string (27, 'x'))
                                    .size (),
                                3);
              });

        test ("endpoint name and product ID have no function block number",
              [&] ()
              {
                  const StreamText name { Packet { { 0xF0034D79u, 0, 0, 0 } } };
                  expectEquals (name.functionBlockNumber (), 0);
              });

        test ("wire layout",
              [&] ()
              {
                  EndpointDiscovery d (1, 1, true, true, true, true, true);
                  expectEquals (hexWord (d.word (0)), hexWord (0xF0000101u));
                  expectEquals (hexWord (d.word (1)), hexWord (0x0000001Fu));
                  // UMP 1.1 figure 22: active, FB#, 2 reserved bits, UI hint, MIDI 1.0, direction; then first group,
                  // groups spanned, MIDI-CI version, max Sysex8 streams
                  FunctionBlockInfoNotification fb (true, 2, 3, 1, 2, 0, 4, 2, 5);
                  expectEquals (hexWord (fb.word (0)), hexWord (0xF0118236u));
                  expectEquals (hexWord (fb.word (1)), hexWord (0x00040205u));
                  expectEquals (fb.size (), 4);
              });
    }

private:
    // !!! test class member vars here...
};

static Test_ScopeStream testScopeStream;
