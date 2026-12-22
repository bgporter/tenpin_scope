// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/test/midiTestHelpers.h"

class Test_ScopeSystemCommon : public TestSuite
{
public:
    Test_ScopeSystemCommon ()
    : TestSuite ("Packet SystemCommon", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        test ("MIDI Time Code - simple creation",
              [&] ()
              {
                  MidiTimeCode event (1_gr, MtcMessageType::minutesCountLsb, 11);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.messageType () == MessageTypes::systemCommon);
                  expect (event.status () == UmpValues::SystemCommon::midiTimeCode);
                  expect (event.mtcType () == MtcMessageType::minutesCountLsb);
                  expect (event.mtcData () == 11);
              });

        test ("MIDI Time Code - roundtrip",
              [&] ()
              {
                  MidiTimeCode event (1_gr, MtcMessageType::secondsCountMsb, 7);
                  MidiTimeCode event2 (Packet { event.words () });
                  expect (event2.userGroup () == 1);
                  expect (event2.group () == 0);
                  expect (event2.status () == UmpValues::SystemCommon::midiTimeCode);
                  expect (event2.mtcType () == MtcMessageType::secondsCountMsb);
                  expect (event2.mtcData () == 7);
              });

        test ("Song Position Pointer",
              [&] ()
              {
                  SongPositionPointer event (1_gr, 1024);
                  expect (event.userGroup () == 1);
                  expect (event.status () == UmpValues::SystemCommon::songPositionPointer);
                  expect (event.value () == 1024);
                  expect (event.lsb () == (1024 & 0x7F));
                  expect (event.msb () == (1024 >> 7));
              });

        test ("Song Position Pointer - roundtrip",
              [&] ()
              {
                  SongPositionPointer event (2_gr, 8192);
                  SongPositionPointer event2 (Packet { event.words () });
                  expect (event2.userGroup () == 2);
                  expect (event2.value () == 8192);
              });

        test ("Song Select",
              [&] ()
              {
                  SongSelect event (2_gr, 5);
                  expect (event.userGroup () == 2);
                  expect (event.status () == UmpValues::SystemCommon::songSelect);
                  expect (event.song () == 5);
              });

        test ("Tune Request",
              [&] ()
              {
                  TuneRequest event (1_gr);
                  expect (event.userGroup () == 1);
                  expect (event.messageType () == MessageTypes::systemCommon);
                  expect (event.status () == UmpValues::SystemCommon::tuneRequest);
              });

        test ("Timing Clock",
              [&] ()
              {
                  TimingClock event (1_gr);
                  expect (event.messageType () == MessageTypes::systemCommon);
                  expect (event.status () == UmpValues::SystemCommon::timingClock);
              });

        test ("Start",
              [&] ()
              {
                  Start event (1_gr);
                  expect (event.status () == UmpValues::SystemCommon::start);
              });

        test ("Continue",
              [&] ()
              {
                  Continue event (1_gr);
                  expect (event.status () == UmpValues::SystemCommon::continue_);
              });

        test ("Stop",
              [&] ()
              {
                  Stop event (1_gr);
                  expect (event.status () == UmpValues::SystemCommon::stop);
              });

        test ("Active Sensing",
              [&] ()
              {
                  ActiveSensing event (1_gr);
                  expect (event.status () == UmpValues::SystemCommon::activeSensing);
              });

        test ("System Reset",
              [&] ()
              {
                  SystemReset event (1_gr);
                  expect (event.status () == UmpValues::SystemCommon::systemReset);
              });

        test ("wire layout",
              [&] ()
              {
                  expectEquals (hexWord (MidiTimeCode (1_gr, MtcMessageType::minutesCountLsb, 11).word (0)),
                                hexWord (0x10F14B00u));
                  expectEquals (hexWord (SongPositionPointer (2_gr, 8192).word (0)), hexWord (0x11F20040u));
                  expectEquals (hexWord (SongSelect (1_gr, 5).word (0)), hexWord (0x10F30500u));
                  expectEquals (hexWord (TimingClock (16_gr).word (0)), hexWord (0x1FF80000u));
                  expectEquals (hexWord (SystemReset (1_gr).word (0)), hexWord (0x10FF0000u));
              });

        test ("reads fields from words",
              [&] ()
              {
                  SongPositionPointer spp { Packet { { 0x13F27F01u, 0, 0, 0 } } };
                  expectEquals (spp.userGroup (), 4);
                  expectEquals (spp.value (), (1 << 7) | 0x7F);
              });
    }

private:
    // !!! test class member vars here...
};

static Test_ScopeSystemCommon testScopeSystemCommon;
