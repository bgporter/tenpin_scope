// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/test/midiTestHelpers.h"

class Test_ScopeChannelVoice2 : public TestSuite
{
public:
    Test_ScopeChannelVoice2 ()
    : TestSuite ("Packet ChannelVoice2", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;
        /*
          To create a test, call `test("testName", testLambda);`
          To (temporarily) skip a test, call `skipTest("testName", testLambda);`
          To define setup for a block of tests, call `setup(setupLambda);`
          To define cleanup for a block of tests, call `tearDown(tearDownLambda);`

          Setup and TearDown lambdas will be called before/after each test that
          is executed, and remain in effect until explicitly replaced.

          All the functionality of the JUCE `UnitTest` class is available from
          within these tests.
        */
        test ("note off - simple creation",
              [&] ()
              {
                  Midi2NoteOff noteOffEvent (1_gr, 2_ch, 60, (uint16_t) 100);
                  expect (noteOffEvent.userGroup () == 1);
                  expect (noteOffEvent.group () == 0);
                  expect (noteOffEvent.status () == UmpValues::ChannelVoice::noteOff);
                  expect (noteOffEvent.userChannel () == 2);
                  expect (noteOffEvent.channel () == 1);
                  expect (noteOffEvent.note () == 60);
                  expect (noteOffEvent.velocity () == 100);
                  expect (noteOffEvent.attributeType () == 0);
                  expect (noteOffEvent.attributeValue () == 0);
                  noteOffEvent.attributeType (1);
                  noteOffEvent.attributeValue (100);
                  expect (noteOffEvent.attributeType () == 1);
                  expect (noteOffEvent.attributeValue () == 100);

                  noteOffEvent.userGroup (16);
                  expect (noteOffEvent.group () == 15);
                  expect (noteOffEvent.userGroup () == 16);
              });
        test ("note off - roundtrip",
              [&] ()
              {
                  Midi2NoteOff noteOffEvent (1, 2, 60, (uint16_t) 100);
                  Midi2NoteOff noteOffEvent2 (Packet { noteOffEvent.words () });
                  expect (noteOffEvent2.userGroup () == 1);
                  expect (noteOffEvent2.group () == 0);
                  expect (noteOffEvent2.status () == UmpValues::ChannelVoice::noteOff);
                  expect (noteOffEvent2.userChannel () == 2);
                  expect (noteOffEvent2.channel () == 1);
                  expect (noteOffEvent2.note () == 60);
                  expect (noteOffEvent2.velocity () == 100);
                  expect (noteOffEvent2.attributeType () == 0);
                  expect (noteOffEvent2.attributeValue () == 0);
              });

        test ("note off -- velocity conversion",
              [&] ()
              {
                  Midi2NoteOff noteOffEvent (1, 2, 60, (uint16_t) 100);
                  expectWithinAbsoluteError (noteOffEvent.velocityFloat (), 100.0f / 65535.0f, 0.0001f);
                  noteOffEvent.velocityFloat (0.5f);
                  expect (noteOffEvent.velocity () == 32768);
                  expectWithinAbsoluteError (noteOffEvent.velocityFloat (), 0.5f, 0.0001f);
              });

        test ("note off - float velocity",
              [&] ()
              {
                  Midi2NoteOff noteOffEvent (1, 2, 60, MidiUnipolarFloat (0.5f));
                  expect (noteOffEvent.velocity () == 32768);

                  // create a note off event with the velocity as an int and verify that the values
                  // match between the two, and that the underlying value trees are the same
                  Midi2NoteOff noteOffEvent2 (1, 2, 60, (uint16_t) 32768);
                                    expect (noteOffEvent.words () == noteOffEvent2.words ());
              });

        test ("assignable per-note controller",
              [&] ()
              {
                  Midi2AssignablePerNoteController event (1_gr, 2_ch, 60, 5, 0x12345678);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::assignablePerNoteController);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.note () == 60);
                  expect (event.controller () == 5);
                  expect (event.value () == 0x12345678);

                  Midi2AssignablePerNoteController event2 (1, 2, 60, 5, MidiUnipolarFloat (0.5f));
                  expect (event2.value () == 0x80000000);
                  expectWithinAbsoluteError (event2.valueFloat (), 0.5f, 0.0001f);
              });

        test ("registered controller",
              [&] ()
              {
                  Midi2RegisteredController event (1, 2, 0, 1, 0x12345678);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::registeredController);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.bank () == 0);
                  expect (event.controller () == 1);
                  expect (event.value () == 0x12345678);
              });

        test ("assignable controller",
              [&] ()
              {
                  Midi2AssignableController event (1, 2, 127, 2, 0x80000000);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::assignableController);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.bank () == 127);
                  expect (event.controller () == 2);
                  expect (event.value () == 0x80000000);
              });

        test ("relative registered controller",
              [&] ()
              {
                  Midi2RelativeRegisteredController event (1, 2, 0, 1, (int32_t) -100);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::relativeRegisteredController);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.bank () == 0);
                  expect (event.controller () == 1);
                  expect (event.value () == -100);

                  Midi2RelativeRegisteredController event2 (1, 2, 0, 1, MidiBipolarFloat (-1.0f));
                  expect (event2.value () == -2147483648);
                  expectWithinAbsoluteError (event2.valueFloat (), -1.0f, 0.0001f);
              });

        test ("relative assignable controller",
              [&] ()
              {
                  Midi2RelativeAssignableController event (1, 2, 127, 2, (int32_t) 100);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::relativeAssignableController);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.bank () == 127);
                  expect (event.controller () == 2);
                  expect (event.value () == 100);

                  Midi2RelativeAssignableController event2 (1, 2, 127, 2, MidiBipolarFloat (1.0f));
                  expect (event2.value () == 2147483647);
                  expectWithinAbsoluteError (event2.valueFloat (), 1.0f, 0.0001f);
              });

        test ("per-note pitch bend",
              [&] ()
              {
                  Midi2PerNotePitchBend event (1, 2, 60, (int32_t) -100);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::perNotePitchBend);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.note () == 60);
                  expect (event.value () == -100);

                  Midi2PerNotePitchBend event2 (1, 2, 60, MidiBipolarFloat (1.0f));
                  expect (event2.value () == 2147483647);
                  expectWithinAbsoluteError (event2.valueFloat (), 1.0f, 0.0001f);
              });

        test ("control change",
              [&] ()
              {
                  Midi2ControlChange event (1_gr, 2_ch, 7, 0x12345678);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::controlChange);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.controller () == 7);
                  expect (event.value () == 0x12345678);

                  Midi2ControlChange event2 (1, 2, 7, MidiUnipolarFloat (1.0f));
                  expect (event2.value () == 0xFFFFFFFF);
                  expectWithinAbsoluteError (event2.valueFloat (), 1.0f, 0.0001f);
              });

        test ("program change",
              [&] ()
              {
                  Midi2ProgramChange event (1, 2, MidiWord (0x1234), 10);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::programChange);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.bankValid () == true);
                  expect (event.bank () == 0x1234);
                  expect (event.program () == 10);

                  Midi2ProgramChange event2 (1, 2, 20);
                  expect (event2.bankValid () == false);
                  expect (event2.bank () == 0);
                  expect (event2.program () == 20);
              });

        test ("per-note management",
              [&] ()
              {
                  Midi2PerNoteManagement event (1, 2, 60, true, false);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::perNoteManagement);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.note () == 60);
                  expect (event.detach () == true);
                  expect (event.reset () == false);

                  Midi2PerNoteManagement event2 (1, 2, 60, false, true);
                  expect (event2.detach () == false);
                  expect (event2.reset () == true);
              });

        test ("poly pressure",
              [&] ()
              {
                  Midi2PolyPressure event (1, 2, 60, 0x12345678);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::polyPressure);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.note () == 60);
                  expect (event.value () == 0x12345678);

                  Midi2PolyPressure event2 (1, 2, 60, MidiUnipolarFloat (1.0f));
                  expect (event2.value () == 0xFFFFFFFF);
                  expectWithinAbsoluteError (event2.valueFloat (), 1.0f, 0.0001f);
              });

        test ("channel pressure",
              [&] ()
              {
                  Midi2ChannelPressure event (1, 2, 0x12345678);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::channelPressure);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.value () == 0x12345678);

                  Midi2ChannelPressure event2 (1, 2, MidiUnipolarFloat (1.0f));
                  expect (event2.value () == 0xFFFFFFFF);
                  expectWithinAbsoluteError (event2.valueFloat (), 1.0f, 0.0001f);
              });

        test ("pitch bend",
              [&] ()
              {
                  Midi2PitchBend event (1, 2, (int32_t) -100);
                  expect (event.userGroup () == 1);
                  expect (event.group () == 0);
                  expect (event.status () == UmpValues::ChannelVoice::pitchBend);
                  expect (event.userChannel () == 2);
                  expect (event.channel () == 1);
                  expect (event.value () == -100);

                  Midi2PitchBend event2 (1, 2, MidiBipolarFloat (1.0f));
                  expect (event2.value () == 2147483647);
                  expectWithinAbsoluteError (event2.valueFloat (), 1.0f, 0.0001f);
              });

        test ("wire layout",
              [&] ()
              {
                  auto expectWords = [this] (const Packet& p, uint32_t w0, uint32_t w1)
                  {
                      expectEquals (hexWord (p.word (0)), hexWord (w0));
                      expectEquals (hexWord (p.word (1)), hexWord (w1));
                      expectEquals (p.size (), 2);
                  };
                  expectWords (Midi2NoteOn (1_gr, 2_ch, 60, (uint16_t) 0x8000), 0x40913C00u, 0x80000000u);
                  expectWords (Midi2NoteOff (16_gr, 16_ch, 127, (uint16_t) 0xFFFF), 0x4F8F7F00u, 0xFFFF0000u);
                  expectWords (Midi2ControlChange (1_gr, 1_ch, 7, 0x12345678u), 0x40B00700u, 0x12345678u);
                  expectWords (Midi2ProgramChange (1_gr, 1_ch, MidiWord ((3 << 7) | 5), 10), 0x40C00001u, 0x0A000305u);
                  expectWords (Midi2ProgramChange (1_gr, 1_ch, 10), 0x40C00000u, 0x0A000000u);
                  expectWords (Midi2PitchBend (1_gr, 1_ch, (int32_t) -1), 0x40E00000u, 0xFFFFFFFFu);
                  expectWords (Midi2PerNoteManagement (1_gr, 1_ch, 60, true, false), 0x40F03C02u, 0u);
                  expectWords (Midi2RegisteredController (1_gr, 1_ch, 1, 2, 0xCAFEBABEu), 0x40200102u, 0xCAFEBABEu);
                  expectWords (Midi2AssignablePerNoteController (2_gr, 3_ch, 60, 5, 1u), 0x41123C05u, 0x00000001u);
                  expectWords (Midi2ChannelPressure (1_gr, 1_ch, 0x80000000u), 0x40D00000u, 0x80000000u);
              });

        test ("reads fields from words",
              [&] ()
              {
                  Midi2NoteOn n { Packet { { 0x42953C03u, 0x12345678u, 0, 0 } } };
                  expectEquals (n.userGroup (), 3);
                  expectEquals (n.userChannel (), 6);
                  expectEquals (n.note (), 60);
                  expectEquals (n.attributeType (), 3);
                  expectEquals (n.velocity (), 0x1234);
                  expectEquals (n.attributeValue (), 0x5678);
              });
    }

private:
    // !!! test class member vars here...
};

static Test_ScopeChannelVoice2 testScopeChannelVoice2;
