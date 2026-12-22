// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/ci/profile.h"
#include "midi/ci/test/ciTestHelpers.h"
#include "midi/profile/profileTracker.h"
#include "midi/ump/channelVoice1.h"
#include "midi/ump/channelVoice2.h"

// Expected words come from General MIDI 2 v1.2a (Appendix A and B, section titles), M2-118 and M2-119.
class Test_Gm2Interpreter : public TestSuite
{
public:
    Test_Gm2Interpreter ()
    : TestSuite ("Gm2Interpreter", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        const ProfileId block { 0x7E, 0x00, 0x00, 0x01, 0x01 };
        const ProfileId single { 0x7E, 0x20, 0x02, 0x01, 0x01 };

        const auto hear = [] (ProfileTracker& t, const std::vector<uint8_t>& bytes, int group = 0)
        {
            scope::Message m { MessageType::ci, group, bytes };
            m.endpointIndex = 0;
            t.hear (m);
        };
        const auto onBlock = [&] (ProfileTracker& t)
        { hear (t, CiProfileEnabled::make (2, 0x100, block, 0, CiDeviceId::functionBlock)); };
        // channels are numbered from 1, as the specs do
        const auto onChannel = [&] (ProfileTracker& t, int channel)
        { hear (t, CiProfileEnabled::make (2, 0x100, single, 1, channel - 1)); };

        const auto says = [] (ProfileTracker& t, Packet packet) -> juce::String
        {
            packet.endpointIndex = 0;
            const auto i = t.interpret (packet);
            return i ? juce::String { t.profileRegistry ().describe (*i) } : juce::String {};
        };
        const auto ch = [] (int channel) { return static_cast<MidiChannel> (channel); };
        const auto g  = static_cast<MidiGroup> (1);

        const juce::String gm2 { "General MIDI 2 Profile: " };
        const juce::String gm2One { "GM2 Single Channel Profile: " };

        // programs are numbered from 1, as Appendix A does
        const auto programWithBank = [&] (ProfileTracker& t, int channel, int msb, int lsb, int program)
        {
            return says (t, Midi2ProgramChange (g, ch (channel), static_cast<MidiWord> (msb << 7 | lsb),
                                                MidiByte { program - 1 }));
        };
        const auto program = [&] (ProfileTracker& t, int channel, int number)
        { return says (t, Midi2ProgramChange (g, ch (channel), MidiByte { number - 1 })); };
        const auto cc = [&] (ProfileTracker& t, int channel, int number, int value)
        { return says (t, Midi1ControlChange (g, ch (channel), MidiByte { number }, MidiByte { value })); };
        const auto noteOn = [&] (ProfileTracker& t, int channel, int note, int group = 1)
        {
            return says (t, Midi2NoteOn (static_cast<MidiGroup> (group), ch (channel), MidiByte { note },
                                         uint16_t { 0x8000 }));
        };

        test ("a Program Change names the timbre, in every program group of Appendix A",
              [&] ()
              {
                  ProfileTracker t;
                  onBlock (t);
                  const std::pair<int, const char*> spots[] {
                      { 1, "Acoustic Grand Piano" }, { 9, "Celesta" }, { 17, "Drawbar Organ" },
                      { 25, "Acoustic Guitar (nylon)" }, { 33, "Acoustic Bass" }, { 41, "Violin" },
                      { 49, "String Ensembles 1" }, { 57, "Trumpet" }, { 65, "Soprano Sax" }, { 73, "Piccolo" },
                      { 81, "Lead 1 (square)" }, { 89, "Pad 1 (new age)" }, { 97, "FX 1 (rain)" },
                      { 105, "Sitar" }, { 113, "Tinkle Bell" }, { 121, "Guitar Fret Noise" }, { 128, "Gunshot" },
                  };
                  for (const auto& [number, name] : spots)
                      expectEquals (program (t, 1, number), gm2 + name);
              });

        test ("the bank selects the variation, and an undefined one falls back to 79H/00H and says so",
              [&] ()
              {
                  ProfileTracker t;
                  onBlock (t);
                  expectEquals (cc (t, 1, 0, 0x79), gm2 + "Bank Select: melody bank, at the next Program Change");
                  expectEquals (cc (t, 1, 32, 1),
                                gm2 + "Bank Select: melody bank 79H/01H, at the next Program Change");
                  expectEquals (program (t, 1, 81), gm2 + "Lead 1a (square 2)");
                  expectEquals (programWithBank (t, 1, 0x79, 9, 123), gm2 + "Seashore (bank 79H/09H undefined: 79H/00H)");
                  expectEquals (programWithBank (t, 1, 0x79, 5, 123), gm2 + "Bubble");
                  expectEquals (programWithBank (t, 1, 0x79, 9, 126), gm2 + "Burst Noise");
                  // the bank a Program Change brought is the channel's from then on
                  expectEquals (program (t, 1, 81), gm2 + "Lead 1 (square) (bank 79H/09H undefined: 79H/00H)");
              });

        test ("Bank Select changes nothing until the next Program Change",
              [&] ()
              {
                  ProfileTracker t;
                  onBlock (t);
                  cc (t, 1, 0, 0x78);
                  expectEquals (noteOn (t, 1, 36), juce::String {});
                  program (t, 1, 1);
                  expectEquals (noteOn (t, 1, 36), gm2 + "Bass Drum 1");
              });

        test ("channel 10 starts as Rhythm; 78H makes another channel Rhythm, and 79H makes 10 Melody",
              [&] ()
              {
                  ProfileTracker t;
                  onBlock (t);
                  expectEquals (noteOn (t, 10, 36), gm2 + "Bass Drum 1");
                  expectEquals (noteOn (t, 11, 36), juce::String {});
                  for (const int channel : { 11, 3 })
                  {
                      cc (t, channel, 0, 0x78);
                      expectEquals (cc (t, channel, 32, 0),
                                    gm2 + "Bank Select: rhythm bank 78H/00H, at the next Program Change");
                      expectEquals (program (t, channel, 1), gm2 + "Standard Set");
                      expectEquals (noteOn (t, channel, 36), gm2 + "Bass Drum 1");
                  }
                  cc (t, 10, 0, 0x79);
                  cc (t, 10, 32, 0);
                  expectEquals (program (t, 10, 1), gm2 + "Acoustic Grand Piano");
                  expectEquals (noteOn (t, 10, 36), juce::String {});
              });

        test ("each of the nine drum sets names its notes, '@' as the Standard Set does",
              [&] ()
              {
                  struct Spot
                  {
                      int set;
                      const char* name;
                      std::vector<std::pair<int, const char*>> notes;
                  };
                  const Spot spots[] {
                      { 1, "Standard Set", { { 27, "High Q" }, { 42, "Closed Hi-hat" }, { 87, "Open Surdo" }, { 88, "no sound" } } },
                      { 9, "Room Set", { { 41, "Room Low Tom 2" }, { 36, "Bass Drum 1" } } },
                      { 17, "Power Set", { { 38, "Power Snare Drum" }, { 39, "Hand Clap" } } },
                      { 25, "Electronic Set", { { 52, "Reverse Cymbal" }, { 37, "Side Stick" } } },
                      { 26, "Analog Set", { { 46, "Analog OHH" }, { 75, "Analog Claves" }, { 35, "Acoustic Bass Drum" } } },
                      { 33, "Jazz Set", { { 35, "Jazz Kick 2" }, { 38, "Acoustic Snare" } } },
                      { 41, "Brush Set", { { 40, "Brush Swirl" }, { 36, "Jazz Kick 1" } } },
                      { 49, "Orchestra Set", { { 41, "Timpani F" }, { 53, "Timpani f" }, { 88, "Applause" }, { 60, "High Bongo" } } },
                      { 57, "SFX Set", { { 39, "High Q" }, { 84, "Bubble" }, { 27, "no sound" }, { 85, "no sound" } } },
                  };
                  ProfileTracker t;
                  onBlock (t);
                  for (const auto& spot : spots)
                  {
                      expectEquals (program (t, 10, spot.set), gm2 + spot.name);
                      for (const auto& [note, name] : spot.notes)
                          expectEquals (noteOn (t, 10, note), gm2 + name);
                  }
                  expectEquals (noteOn (t, 10, 26), juce::String {});
                  expectEquals (noteOn (t, 10, 89), juce::String {});
                  expectEquals (says (t, Midi2NoteOff (g, ch (10), 39, 0)), gm2 + "High Q");
                  expectEquals (says (t, Midi1NoteOn (g, ch (10), 39, 100)), gm2 + "High Q");
                  expectEquals (says (t, Midi1NoteOff (g, ch (10), 39, 0)), gm2 + "High Q");
                  expectEquals (program (t, 10, 2), gm2 + "Standard Set (drum set 2 undefined: program 1)");
                  expectEquals (noteOn (t, 10, 36), gm2 + "Bass Drum 1");
              });

        test ("each group of a function block has GM2's channels to itself",
              [&] ()
              {
                  ProfileTracker t;
                  t.setFunctionBlockGroups ([] (int, int) { return std::pair { 0, 2 }; });
                  onBlock (t);
                  program (t, 10, 17);
                  expectEquals (noteOn (t, 10, 36, 1), gm2 + "Power Kick Drum");
                  expectEquals (noteOn (t, 10, 36, 2), gm2 + "Bass Drum 1");
                  expectEquals (noteOn (t, 10, 36, 3), juce::String {});
              });

        test ("Single Channel is Melody only: no percussion, on channel 10 or by a rhythm bank",
              [&] ()
              {
                  ProfileTracker t;
                  onChannel (t, 10);
                  expectEquals (noteOn (t, 10, 36), juce::String {});
                  expectEquals (program (t, 10, 1), gm2One + "Acoustic Grand Piano");
                  expectEquals (cc (t, 10, 0, 0x78), juce::String {});
                  expectEquals (cc (t, 10, 32, 0), juce::String {});
                  expectEquals (program (t, 10, 1), juce::String {});
                  expectEquals (noteOn (t, 10, 36), juce::String {});
                  expectEquals (programWithBank (t, 10, 0x78, 0, 1), juce::String {});
                  expectEquals (programWithBank (t, 10, 0x79, 1, 81), gm2One + "Lead 1a (square 2)");
                  expectEquals (program (t, 9, 1), juce::String {});
              });

        test ("controllers, modes, bend and pressure take the specification's names",
              [&] ()
              {
                  ProfileTracker t;
                  onBlock (t);
                  const std::pair<int, const char*> named[] {
                      { 1, "Modulation Depth" }, { 5, "Portamento Time" }, { 7, "Channel Volume" }, { 10, "Pan" },
                      { 11, "Expression" }, { 64, "Hold1 (Damper)" }, { 65, "Portamento ON/OFF" }, { 66, "Sostenuto" },
                      { 67, "Soft" }, { 71, "Filter Resonance (Timbre/Harmonic Intensity)" }, { 72, "Release Time" },
                      { 73, "Attack Time" }, { 74, "Brightness" }, { 75, "Decay Time" }, { 76, "Vibrato Rate" },
                      { 77, "Vibrato Depth" }, { 78, "Vibrato Delay" }, { 91, "Reverb Send Level" },
                      { 93, "Chorus Send Level" }, { 120, "All Sound Off" }, { 121, "Reset All Controllers" },
                      { 123, "All Notes Off" }, { 124, "Omni Mode Off" }, { 125, "Omni Mode On" },
                      { 126, "Mono Mode On (Poly Mode Off)" }, { 127, "Poly Mode On (Mono Mode Off)" },
                  };
                  for (const auto& [number, name] : named)
                  {
                      expectEquals (cc (t, 1, number, 0), gm2 + name);
                      expectEquals (says (t, Midi2ControlChange (g, ch (1), MidiByte { number }, 0u)), gm2 + name);
                  }
                  for (const int number : { 2, 4, 8, 16, 84, 92, 98, 99, 122 })
                      expectEquals (cc (t, 1, number, 0), juce::String {});
                  expectEquals (says (t, Midi2PitchBend (g, ch (1), 0)), gm2 + "Pitch Bend");
                  expectEquals (says (t, Midi1ChannelPressure (g, ch (1), 1)), gm2 + "Channel Pressure");
                  expectEquals (says (t, Midi2PolyPressure (g, ch (1), 60, 0u)), juce::String {});
                  expectEquals (says (t, Midi2PerNotePitchBend (g, ch (1), 60, 0)), juce::String {});
                  expectEquals (noteOn (t, 1, 60), juce::String {});
              });

        test ("RPNs are named, selected by CC 101 and 100 or as Registered Controllers",
              [&] ()
              {
                  ProfileTracker t;
                  onBlock (t);
                  const std::pair<int, const char*> named[] {
                      { 0, "Pitch Bend Sensitivity" }, { 1, "Channel Fine Tuning" }, { 2, "Channel Coarse Tuning" },
                      { 5, "Modulation Depth Range (Vibrato Depth Range)" },
                  };
                  for (const auto& [index, name] : named)
                  {
                      cc (t, 1, 101, 0);
                      cc (t, 1, 100, index);
                      expectEquals (cc (t, 1, 6, 2), gm2 + name);
                      expectEquals (cc (t, 1, 38, 0), gm2 + name);
                      expectEquals (says (t, Midi2RegisteredController (g, ch (1), 0, static_cast<uint8_t> (index), 0u)),
                                    gm2 + name);
                  }
                  expectEquals (cc (t, 1, 101, 0x7F), gm2 + "RPN MSB");
                  expectEquals (cc (t, 1, 100, 0x7F), gm2 + "RPN NULL");
                  expectEquals (cc (t, 1, 6, 2), juce::String {});
                  cc (t, 1, 101, 0);
                  cc (t, 1, 100, 3);
                  expectEquals (cc (t, 1, 6, 2), juce::String {});
                  expectEquals (says (t, Midi2RegisteredController (g, ch (1), 0, uint8_t { 3 }, 0u)), juce::String {});
                  expectEquals (says (t, Midi2AssignableController (g, ch (1), 0, uint8_t { 0 }, 0u)), juce::String {});
              });

        test ("nothing is added on an uncovered channel or once the profile is off",
              [&] ()
              {
                  ProfileTracker t;
                  onChannel (t, 2);
                  expectEquals (program (t, 3, 1), juce::String {});
                  expectEquals (cc (t, 3, 7, 1), juce::String {});
                  hear (t, CiProfileDisabled::make (2, 0x100, single, 1, 1));
                  expectEquals (program (t, 2, 1), juce::String {});
              });

        test ("a profile found already on says the bank is unknown until it is sent",
              [&] ()
              {
                  ProfileTracker t;
                  const std::vector<ProfileId> on { block };
                  hear (t, CiProfileInquiryReply::make (2, 0x100, 0x200, on, {}, CiDeviceId::functionBlock));
                  expectEquals (program (t, 1, 81), gm2 + "program 81, bank unknown");
                  expectEquals (noteOn (t, 10, 36), gm2 + "bank unknown");
                  expectEquals (cc (t, 1, 32, 1), gm2 + "Bank Select: variation 01H, bank unknown, at the next Program Change");
                  expectEquals (program (t, 1, 81), gm2 + "program 81, bank unknown");
                  cc (t, 1, 0, 0x79);
                  expectEquals (program (t, 1, 81), gm2 + "Lead 1a (square 2)");
                  expectEquals (noteOn (t, 1, 60), juce::String {});
                  expectEquals (programWithBank (t, 10, 0x78, 0, 9), gm2 + "Room Set");
                  expectEquals (noteOn (t, 10, 41), gm2 + "Room Low Tom 2");
                  // a report of what is already on does not reset what is known, or unknown
                  onBlock (t);
                  expectEquals (noteOn (t, 11, 36), gm2 + "bank unknown");
              });

        test ("switched off and on again, the channels are back to their defaults",
              [&] ()
              {
                  ProfileTracker t;
                  onBlock (t);
                  program (t, 10, 17);
                  hear (t, CiProfileDisabled::make (2, 0x100, block, 0, CiDeviceId::functionBlock));
                  onBlock (t);
                  expectEquals (noteOn (t, 10, 36), gm2 + "Bass Drum 1");
              });
    }
};

static Test_Gm2Interpreter testGm2Interpreter;
