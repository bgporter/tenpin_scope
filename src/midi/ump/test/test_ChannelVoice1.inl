// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/test/midiTestHelpers.h"

class Test_ScopeChannelVoice1 : public TestSuite
{
public:
    Test_ScopeChannelVoice1 ()
    : TestSuite ("Packet ChannelVoice1", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        test ("note off - simple creation",
              [&] ()
              {
                  Midi1NoteOff event (1_gr, 2_ch, 60, 100);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::noteOff);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.note () == 60);
                  expect (event.velocity () == 100);
              });

        test ("note on - simple creation",
              [&] ()
              {
                  Midi1NoteOn event (1_gr, 2_ch, 64, 127);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::noteOn);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.note () == 64);
                  expect (event.velocity () == 127);
              });

        test ("note off - roundtrip",
              [&] ()
              {
                  Midi1NoteOff event (1, 2, 60, 100);
                  Midi1NoteOff event2 (Packet { event.words () });
                  expect (event2.userGroup () == 1);
                  expect (event2.group () == 0);
                  expect (event2.status () == UmpValues::ChannelVoice::noteOff);
                  expect (event2.userChannel () == 2);
                  expect (event2.channel () == 1);
                  expect (event2.note () == 60);
                  expect (event2.velocity () == 100);
              });

        test ("poly pressure",
              [&] ()
              {
                  Midi1PolyPressure event (1, 2, 60, 64);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::polyPressure);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.note () == 60);
                  expect (event.pressure () == 64);
              });

        test ("control change",
              [&] ()
              {
                  Midi1ControlChange event (1, 2, 7, 100);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::controlChange);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.controller () == 7);
                  expect (event.value () == 100);
              });

        test ("program change",
              [&] ()
              {
                  Midi1ProgramChange event (1, 2, 42);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::programChange);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.program () == 42);
              });

        test ("channel pressure",
              [&] ()
              {
                  Midi1ChannelPressure event (1, 2, 90);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::channelPressure);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.pressure () == 90);
              });

        test ("pitch bend",
              [&] ()
              {
                  Midi1PitchBend event (1, 2, MidiWord (8192));
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::pitchBend);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.lsb () == 0);
                  expect (event.msb () == 64);
                  expect (event.value () == 8192);

                  Midi1PitchBend event2 (1, 2, MidiWord (0));
                  expect (event2.lsb () == 0);
                  expect (event2.msb () == 0);
                  expect (event2.value () == 0);

                  Midi1PitchBend event3 (1, 2, MidiWord (16383));
                  expect (event3.lsb () == 127);
                  expect (event3.msb () == 127);
                  expect (event3.value () == 16383);
              });

        test ("wire layout",
              [&] ()
              {
                  expectEquals (hexWord (Midi1NoteOn (1_gr, 2_ch, 64, 127).word (0)), hexWord (0x2091407Fu));
                  expectEquals (hexWord (Midi1NoteOff (1_gr, 2_ch, 60, 0).word (0)), hexWord (0x20813C00u));
                  expectEquals (hexWord (Midi1ControlChange (3_gr, 16_ch, 7, 100).word (0)), hexWord (0x22BF0764u));
                  expectEquals (hexWord (Midi1ProgramChange (1_gr, 2_ch, 42).word (0)), hexWord (0x20C12A00u));
                  expectEquals (hexWord (Midi1ChannelPressure (1_gr, 2_ch, 90).word (0)), hexWord (0x20D15A00u));
                  expectEquals (hexWord (Midi1PolyPressure (1_gr, 1_ch, 60, 64).word (0)), hexWord (0x20A03C40u));
                  expectEquals (hexWord (Midi1PitchBend (1_gr, 1_ch, MidiWord (8192)).word (0)), hexWord (0x20E00040u));
              });

        test ("reads fields from words",
              [&] ()
              {
                  Midi1NoteOn n { Packet { { 0x2391407Fu, 0, 0, 0 } } };
                  expectEquals (n.userGroup (), 4);
                  expectEquals (n.userChannel (), 2);
                  expectEquals (n.note (), 0x40);
                  expectEquals (n.velocity (), 0x7F);
              });

        test ("pitch bend user value and float",
              [&] ()
              {
                  Midi1PitchBend pb (1_gr, 1_ch, MidiWord (8192));
                  expectEquals (pb.userValue (), 0);
                  pb.userFloat (-1.0f);
                  expectEquals (pb.value (), 0);
                  pb.userValue (10000);
                  expectEquals (pb.value (), 16383);
              });
    }

private:
    // !!! test class member vars here...
};

static Test_ScopeChannelVoice1 testScopeChannelVoice1;
