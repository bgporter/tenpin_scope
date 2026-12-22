// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_ScopePacketName : public TestSuite
{
public:
    Test_ScopePacketName ()
    : TestSuite ("Packet names", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        auto expectName = [this] (const Packet& p, const char* expected)
        { expectEquals (juce::String (packetName (p)), juce::String (expected)); };

        test ("one name per message type and status",
              [&] ()
              {
                  expectName (NoOp (), "Utility: NoOp");
                  expectName (JrTimestamp (1), "Utility: JR Timestamp");
                  expectName (DeltaTicksSinceLast (1), "Utility: Delta Ticks Since Last Event");
                  expectName (SongSelect (1_gr, 1), "System Common: Song Select");
                  expectName (TimingClock (1_gr), "System Common: Timing Clock");
                  expectName (Midi1NoteOn (1_gr, 1_ch, 60, 100), "MIDI 1 Note On");
                  expectName (Midi1PitchBend (1_gr, 1_ch, MidiWord (0)), "MIDI 1 Pitch Bend");
                  expectName (Midi2NoteOff (1_gr, 1_ch, 60, (uint16_t) 0), "MIDI 2 Note Off");
                  expectName (Midi2RelativeAssignableController (1_gr, 1_ch, 0, 0, (int32_t) 0),
                              "MIDI 2 Relative Assignable Controller");
                  expectName (Midi2PerNoteManagement (1_gr, 1_ch, 60, true, false), "MIDI 2 Per Note Management");
                  expectName (Sysex7 (1_gr, SysexStatus::complete, 0), "SysEx 7");
                  expectName (Sysex8 (1_gr, 0, Sysex8EndType::valid), "SysEx 8");
                  expectName (MixedDataSetHeader (1_gr, 0, 0, 0, 0, 0, 0, 0, 0), "MDS Header");
                  expectName (SetTempo (1_gr, 120.0), "Flex Data: Set Tempo");
                  expectName (EndpointDiscovery (1, 1, true, false, false, false, false), "Stream: Endpoint Discovery");
                  expectName (makeStreamTextPackets (StreamStatus::productInstanceId, 0, "x")[0],
                              "Stream: Product Instance Id");
              });

        test ("unassigned statuses fall back to the family name",
              [&] ()
              {
                  expectName (Packet { { 0x20000000u, 0, 0, 0 } }, "MIDI 1 Channel Voice");
                  expectName (Packet { { 0x40700000u, 0, 0, 0 } }, "MIDI 2 Channel Voice");
                  expectName (Packet { { 0x10F40000u, 0, 0, 0 } }, "System Common");
                  expectName (Packet { { 0x00900000u, 0, 0, 0 } }, "Utility");
                  expectName (Packet { { 0x60000000u, 0, 0, 0 } }, "Unknown Packet");
              });
    }
};

static Test_ScopePacketName testScopePacketName;
