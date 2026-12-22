// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/ci/profile.h"
#include "midi/ci/test/ciTestHelpers.h"
#include "midi/profile/profileTracker.h"
#include "midi/ump/channelVoice1.h"
#include "midi/ump/channelVoice2.h"

// Expected words come from M2-120 v2.0.3, not from the interpreter's own mapping.
class Test_MpeInterpreter : public TestSuite
{
public:
    Test_MpeInterpreter ()
    : TestSuite ("MpeInterpreter", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        const ProfileId mpe { 0x7E, 0x31, 0x00, 0x01, 0x01 };

        // the device reports MPE on, its Manager Channel zero-based
        const auto enable = [&] (ProfileTracker& t, int manager, int count)
        {
            const auto bytes = CiProfileEnabled::make (2, 0x100, mpe, count, manager);
            scope::Message m { MessageType::ci, 0, bytes };
            m.endpointIndex = 0;
            t.hear (m);
        };
        // the words for a packet, empty if it has no interpretation
        const auto says = [] (ProfileTracker& t, Packet packet) -> juce::String
        {
            packet.endpointIndex = 0;
            const auto i = t.interpret (packet);
            return i ? juce::String { t.profileRegistry ().describe (*i) } : juce::String {};
        };
        // channels are numbered from 1, as the spec does
        const auto ch = [] (int channel) { return static_cast<MidiChannel> (channel); };
        const auto g  = static_cast<MidiGroup> (1);

        const auto program = [&] (int channel) -> Packet { return Midi2ProgramChange (g, ch (channel), 1); };

        test ("enabled on channel 1 with 8 channels, 1 is Manager, 2 to 8 Members, 9 uncovered",
              [&] ()
              {
                  ProfileTracker t;
                  enable (t, 0, 8);
                  expectEquals (says (t, program (1)), juce::String { "MPE Profile: Manager" });
                  for (int c = 2; c <= 8; ++c)
                      expectEquals (says (t, program (c)), juce::String { "MPE Profile: Member" });
                  expectEquals (says (t, program (9)), juce::String {});
              });

        test ("two zones interpret their own channels only",
              [&] ()
              {
                  ProfileTracker t;
                  enable (t, 0, 4);
                  enable (t, 8, 3);
                  expectEquals (says (t, program (1)), juce::String { "MPE Profile: Manager" });
                  expectEquals (says (t, program (4)), juce::String { "MPE Profile: Member" });
                  expectEquals (says (t, program (5)), juce::String {});
                  expectEquals (says (t, program (8)), juce::String {});
                  expectEquals (says (t, program (9)), juce::String { "MPE Profile: Manager" });
                  expectEquals (says (t, program (11)), juce::String { "MPE Profile: Member" });
                  expectEquals (says (t, program (12)), juce::String {});
              });

        test ("with no channel count only the Manager Channel is covered",
              [&] ()
              {
                  ProfileTracker t;
                  const auto bytes = CiProfileEnabled::make (1, 0x100, mpe, 0, 0);
                  scope::Message format1 { MessageType::ci, 0, bytes };
                  format1.endpointIndex = 0;
                  t.hear (format1);
                  expectEquals (says (t, program (1)), juce::String { "MPE Profile: Manager" });
                  expectEquals (says (t, program (2)), juce::String {});
              });

        test ("Pitch Bend, Channel Pressure and Control Change 74 are per note on a Member, zone-wide on the Manager",
              [&] ()
              {
                  ProfileTracker t;
                  enable (t, 0, 8);
                  const std::vector<std::pair<Packet, juce::String>> perKind[] {
                      { { Midi2PitchBend (g, ch (1), 0), "Manager, zone-wide pitch bend" },
                        { Midi1PitchBend (g, ch (1), 0x2000), "Manager, zone-wide pitch bend" },
                        { Midi2ChannelPressure (g, ch (1), 0u), "Manager, zone-wide pressure" },
                        { Midi1ChannelPressure (g, ch (1), 1), "Manager, zone-wide pressure" },
                        { Midi2ControlChange (g, ch (1), 74, 0u), "Manager, zone-wide third dimension" },
                        { Midi1ControlChange (g, ch (1), 74, 1), "Manager, zone-wide third dimension" } },
                      { { Midi2PitchBend (g, ch (2), 0), "Member, per-note pitch bend" },
                        { Midi1PitchBend (g, ch (2), 0x2000), "Member, per-note pitch bend" },
                        { Midi2ChannelPressure (g, ch (2), 0u), "Member, per-note pressure" },
                        { Midi1ChannelPressure (g, ch (2), 1), "Member, per-note pressure" },
                        { Midi2ControlChange (g, ch (2), 74, 0u), "Member, per-note third dimension" },
                        { Midi1ControlChange (g, ch (2), 74, 1), "Member, per-note third dimension" } } };
                  for (const auto& kind : perKind)
                      for (const auto& [packet, words] : kind)
                          expectEquals (says (t, packet), "MPE Profile: " + words);
              });

        test ("Note On and Off are Member only; Poly Key Pressure and Per Note Controllers mean nothing",
              [&] ()
              {
                  ProfileTracker t;
                  enable (t, 0, 8);
                  const juce::String none, member { "MPE Profile: Member" };
                  expectEquals (says (t, Midi2NoteOn (g, ch (1), 60, 0x8000)), none);
                  expectEquals (says (t, Midi2NoteOff (g, ch (1), 60, 0)), none);
                  expectEquals (says (t, Midi1NoteOn (g, ch (1), 60, 100)), none);
                  expectEquals (says (t, Midi1NoteOff (g, ch (1), 60, 0)), none);
                  expectEquals (says (t, Midi2NoteOn (g, ch (2), 60, 0x8000)), member);
                  expectEquals (says (t, Midi1NoteOff (g, ch (2), 60, 0)), member);
                  for (int c = 1; c <= 2; ++c)
                  {
                      expectEquals (says (t, Midi2PolyPressure (g, ch (c), 60, 0u)), none);
                      expectEquals (says (t, Midi1PolyPressure (g, ch (c), 60, 1)), none);
                      expectEquals (says (t, Midi2RegisteredPerNoteController (g, ch (c), 60, 74, 0u)), none);
                      expectEquals (says (t, Midi2AssignablePerNoteController (g, ch (c), 60, 1, 0u)), none);
                      expectEquals (says (t, Midi2PerNotePitchBend (g, ch (c), 60, 0)), none);
                      expectEquals (says (t, Midi2PerNoteManagement (g, ch (c), 60, true, false)), none);
                  }
              });

        // RPN select and Data Entry, as a MIDI 1.0 Protocol sender gives a 14-bit value
        const auto rpn = [&] (ProfileTracker& t, int channel, int msb, int lsb)
        {
            says (t, Midi1ControlChange (g, ch (channel), 101, msb));
            says (t, Midi1ControlChange (g, ch (channel), 100, lsb));
        };
        const auto entry = [&] (ProfileTracker& t, int channel, int controller, int value)
        { return says (t, Midi1ControlChange (g, ch (channel), controller, value)); };

        test ("bipolar Registered Controllers read from their centre, 0x80000000",
              [&] ()
              {
                  ProfileTracker t;
                  enable (t, 0, 8);
                  const auto rc = [&] (int channel, int index, uint32_t value)
                  {
                      const auto controller = static_cast<uint8_t> (index);
                      return says (t, Midi2RegisteredController (g, ch (channel), 0x20, controller, value));
                  };
                  expectEquals (rc (2, 0x20, 0x80000000u),
                                juce::String { "MPE Profile: Member, per-note bipolar pressure 0%" });
                  expectEquals (rc (1, 0x20, 0xFFFFFFFFu),
                                juce::String { "MPE Profile: Manager, zone-wide bipolar pressure +100.0%" });
                  expectEquals (rc (2, 0x21, 0u),
                                juce::String { "MPE Profile: Member, per-note bipolar third dimension -100.0%" });
                  expectEquals (rc (1, 0x21, 0xC0000000u),
                                juce::String { "MPE Profile: Manager, zone-wide bipolar third dimension +50.0%" });
                  expectEquals (says (t, Midi2RelativeRegisteredController (g, ch (2), 0x20, 0x20, 1)),
                                juce::String { "MPE Profile: Member, per-note bipolar pressure" });
                  expectEquals (says (t, Midi2AssignableController (g, ch (2), 0x20, 0x20, 0u)),
                                juce::String { "MPE Profile: Member" });
              });

        test ("bipolar RPNs are read once both halves of the data have arrived, centred at 0x2000",
              [&] ()
              {
                  ProfileTracker t;
                  enable (t, 0, 8);
                  const juce::String member { "MPE Profile: Member" };
                  const juce::String pressure { "MPE Profile: Member, per-note bipolar pressure" };
                  rpn (t, 2, 0x20, 0x20);
                  expectEquals (entry (t, 2, 6, 0x40), pressure);
                  expectEquals (entry (t, 2, 38, 0), pressure + " 0%");
                  entry (t, 2, 6, 0x7F);
                  expectEquals (entry (t, 2, 38, 0x7F), pressure + " +100.0%");
                  expectEquals (entry (t, 2, 96, 0), pressure);
                  rpn (t, 1, 0x20, 0x21);
                  entry (t, 1, 6, 0);
                  expectEquals (entry (t, 1, 38, 0),
                                juce::String { "MPE Profile: Manager, zone-wide bipolar third dimension -100.0%" });
                  expectEquals (entry (t, 3, 6, 0x40), member); // nothing selected on this channel
              });

        test ("each channel has its own RPN selection",
              [&] ()
              {
                  ProfileTracker t;
                  enable (t, 0, 8);
                  rpn (t, 2, 0x20, 0x20);
                  rpn (t, 3, 0x20, 0x21);
                  entry (t, 2, 6, 0x40);
                  expectEquals (entry (t, 2, 38, 0),
                                juce::String { "MPE Profile: Member, per-note bipolar pressure 0%" });
              });

        test ("Pitch Bend Sensitivity is shown in HCUs, and on the Manager Channel is for the whole zone",
              [&] ()
              {
                  ProfileTracker t;
                  enable (t, 0, 8);
                  const juce::String zone { "MPE Profile: Manager, zone-wide Pitch Bend Sensitivity" };
                  const juce::String member { "MPE Profile: Member, Pitch Bend Sensitivity" };
                  rpn (t, 1, 0, 0);
                  expectEquals (entry (t, 1, 6, 48), zone + " 48 HCUs");
                  expectEquals (entry (t, 1, 38, 0), zone + " 48 HCUs");
                  rpn (t, 2, 0, 0);
                  expectEquals (entry (t, 2, 6, 96), member + " 96 HCUs");
                  expectEquals (says (t, Midi2RegisteredController (g, ch (1), 0, 0, 12u << 25)), zone + " 12 HCUs");
                  expectEquals (says (t, Midi2RegisteredController (g, ch (2), 0, 0, 0u)), member + " 0 HCUs");
              });

        test ("Reset All Controllers is not responded to on a Member Channel, and is on the Manager Channel",
              [&] ()
              {
                  ProfileTracker t;
                  enable (t, 0, 8);
                  rpn (t, 2, 0x20, 0x20);
                  entry (t, 2, 121, 0);
                  entry (t, 2, 6, 0x40);
                  expectEquals (entry (t, 2, 38, 0),
                                juce::String { "MPE Profile: Member, per-note bipolar pressure 0%" });
                  rpn (t, 1, 0x20, 0x20);
                  entry (t, 1, 121, 0);
                  expectEquals (entry (t, 1, 6, 0x40), juce::String { "MPE Profile: Manager" });
              });
    }
};

static Test_MpeInterpreter testMpeInterpreter;
