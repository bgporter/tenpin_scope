// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/ci/profile.h"
#include "midi/ci/test/ciTestHelpers.h"
#include "midi/profile/profileTracker.h"
#include "midi/ump/channelVoice1.h"
#include "midi/ump/channelVoice2.h"

class Test_ControllerInterpreter : public TestSuite
{
public:
    Test_ControllerInterpreter ()
    : TestSuite ("ControllerInterpreter", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;
        const auto& registry = ProfileRegistry::standard ();

        const auto cc = [] (int controller, uint32_t value)
        { return Packet { Midi2ControlChange { 1_gr, 1_ch, controller, value } }; };
        const auto rc = [] (int bank, int index, uint32_t value)
        { return Packet { Midi2RegisteredController { 1_gr, 1_ch, bank, static_cast<uint8_t> (index), value } }; };

        const auto cc1 = [] (int controller, int value)
        { return Packet { Midi1ControlChange { 1_gr, 1_ch, controller, value } }; };

        // the words one interpreter of this profile has for each packet in turn, empty for none
        const auto interpreterOf = [&registry] (const ProfileId& id)
        {
            std::shared_ptr<ProfileInterpreter> interpreter = registry.makeInterpreter (id);
            return [&registry, interpreter, id] (const Packet& packet) -> std::string
            {
                if (interpreter == nullptr)
                    return "(no interpreter)";
                const auto made = interpreter->interpret (packet, EnabledProfile { id });
                return made ? registry.describe (*made) : std::string {};
            };
        };

        // M2-121 section 4.1: 7E 20 01 01, level 1 meets the minimum, 2 and 7F add optional features
        const ProfileId organ1 { 0x7E, 0x20, 0x01, 0x01, 0x01 };
        const ProfileId organ2 { 0x7E, 0x20, 0x01, 0x01, 0x02 };

        test ("drawbar organ: the nine drawbars are Registered Controllers 40 30 to 40 38",
              [&] ()
              {
                  auto words = interpreterOf (organ1);
                  const char* const feet[] { "16'", "5-1/3'", "8'", "4'", "2-2/3'", "2'", "1-3/5'", "1-1/3'", "1'" };
                  for (int i = 0; i < 9; ++i)
                      expectEquals (words (rc (0x40, 0x30 + i, 0u)),
                                    std::string ("Drawbar Organ Profile: ") + feet[i] + " Drawbar 0 (off)");
              });

        test ("drawbar organ: a drawbar's setting follows the ranges of Table 6",
              [&] ()
              {
                  auto words = interpreterOf (organ1);
                  const std::pair<uint32_t, uint32_t> ranges[] {
                      { 0x00000000, 0x1C71C71B }, { 0x1C71C71C, 0x38E38E37 }, { 0x38E38E38, 0x55555554 },
                      { 0x55555555, 0x71C71C70 }, { 0x71C71C71, 0x8E38E38C }, { 0x8E38E38D, 0xAAAAAAA9 },
                      { 0xAAAAAAAA, 0xC71C71C5 }, { 0xC71C71C6, 0xE38E38E1 }, { 0xE38E38E2, 0xFFFFFFFF }
                  };
                  const char* const settings[] { "0 (off)", "1", "2", "3", "4", "5", "6", "7", "8 (full)" };
                  for (int i = 0; i < 9; ++i)
                  {
                      const auto expected = std::string ("Drawbar Organ Profile: 8' Drawbar ") + settings[i];
                      expectEquals (words (rc (0x40, 0x32, ranges[i].first)), expected);
                      expectEquals (words (rc (0x40, 0x32, ranges[i].second)), expected);
                  }
              });

        test ("drawbar organ: volume and expression are a gain in dB, 40 log10 of the value",
              [&] ()
              {
                  auto words = interpreterOf (organ1);
                  expectEquals (words (cc (7, 0xFFFFFFFF)), std::string ("Drawbar Organ Profile: Volume 0.0 dB"));
                  expectEquals (words (cc (7, 0xC1041041)), std::string ("Drawbar Organ Profile: Volume -4.9 dB"));
                  expectEquals (words (cc (11, 0x80000000)), std::string ("Drawbar Organ Profile: Expression -12.0 dB"));
                  expectEquals (words (cc (11, 0u)), std::string ("Drawbar Organ Profile: Expression -inf dB"));
              });

        test ("drawbar organ: the channel mode messages of section 5.1.4",
              [&] ()
              {
                  auto words = interpreterOf (organ1);
                  const std::pair<int, const char*> modes[] {
                      { 120, "All Sound Off" }, { 121, "Reset All Controllers" }, { 123, "All Notes Off" },
                      { 124, "Omni Mode Off" }, { 125, "Omni Mode On" },          { 126, "Mono Mode On" },
                      { 127, "Poly Mode On" }
                  };
                  for (const auto& [number, name] : modes)
                      expectEquals (words (cc (number, 0u)), std::string ("Drawbar Organ Profile: ") + name);
              });

        test ("drawbar organ: the optional controllers are read at level 2 and above, not at level 1",
              [&] ()
              {
                  auto one = interpreterOf (organ1);
                  auto two = interpreterOf (organ2);
                  auto top = interpreterOf ({ 0x7E, 0x20, 0x01, 0x01, 0x7F });
                  const std::pair<Packet, const char*> optional[] {
                      { cc (64, 0x7FFFFFFF), "Sustain off" },
                      { cc (64, 0x80000000), "Sustain on" },
                      { cc (67, 0u), "Soft Pedal off" },
                      { cc (67, 0xFFFFFFFF), "Soft Pedal soft" },
                      { rc (0x40, 0x39, 0x2AAAAAA9), "Vibrato/Chorus Type V1" },
                      { rc (0x40, 0x39, 0x2AAAAAAA), "Vibrato/Chorus Type C1" },
                      { rc (0x40, 0x39, 0x55555555), "Vibrato/Chorus Type V2" },
                      { rc (0x40, 0x39, 0x80000000), "Vibrato/Chorus Type C2" },
                      { rc (0x40, 0x39, 0xAAAAAAAA), "Vibrato/Chorus Type V3" },
                      { rc (0x40, 0x39, 0xD5555555), "Vibrato/Chorus Type C3" },
                      { rc (0x40, 0x3A, 0x80000000), "Vibrato/Chorus on" },
                      { rc (0x40, 0x3B, 0u), "Percussion off" },
                      { rc (0x40, 0x3C, 0u), "Percussion Volume normal" },
                      { rc (0x40, 0x3C, 0x80000000), "Percussion Volume soft" },
                      { rc (0x40, 0x3D, 0u), "Percussion Decay slow" },
                      { rc (0x40, 0x3D, 0x80000000), "Percussion Decay fast" },
                      { rc (0x40, 0x3E, 0x7FFFFFFF), "Percussion Type 2nd harmonic" },
                      { rc (0x40, 0x3E, 0x80000000), "Percussion Type 3rd harmonic" },
                      { rc (0x40, 0x40, 0x80000000), "Key Click 50%" },
                      { rc (0x40, 0x41, 0xFFFFFFFF), "Crosstalk/Leakage 100%" },
                  };
                  for (const auto& [packet, words] : optional)
                  {
                      const auto expected = std::string ("Drawbar Organ Profile: ") + words;
                      expectEquals (two (packet), expected);
                      expectEquals (top (packet), expected);
                      expectEquals (one (packet), std::string {});
                  }
              });

        test ("drawbar organ: a controller the profile does not define shows nothing",
              [&] ()
              {
                  auto words = interpreterOf (organ2);
                  for (const int number : { 0, 1, 10, 66, 122 })
                      expectEquals (words (cc (number, 100u)), std::string {});
                  expectEquals (words (rc (0x40, 0x3F, 0u)), std::string {}); // reserved
                  expectEquals (words (rc (0x40, 0x2F, 0u)), std::string {});
                  expectEquals (words (rc (0x40, 0x42, 0u)), std::string {});
                  expectEquals (words (rc (0x60, 0x30, 0u)), std::string {});
                  const Packet assignable = Midi2AssignableController { 1_gr, 1_ch, 0x40, 0x30, uint32_t { 0 } };
                  expectEquals (words (assignable), std::string {});
                  expectEquals (words (Packet { Midi2NoteOn { 1_gr, 1_ch, 60, uint16_t { 100 } } }), std::string {});
              });

        test ("a relative Registered Controller is named, with no setting",
              [&] ()
              {
                  auto words = interpreterOf (organ1);
                  const Packet up = Midi2RelativeRegisteredController { 1_gr, 1_ch, 0x40, 0x32, int32_t { 100 } };
                  expectEquals (words (up), std::string ("Drawbar Organ Profile: 8' Drawbar"));
              });

        test ("MIDI 1.0 Protocol: control changes are scaled up to the MIDI 2.0 ranges",
              [&] ()
              {
                  auto words = interpreterOf (organ2);
                  expectEquals (words (cc1 (64, 63)), std::string ("Drawbar Organ Profile: Sustain off"));
                  expectEquals (words (cc1 (64, 64)), std::string ("Drawbar Organ Profile: Sustain on"));
                  expectEquals (words (cc1 (7, 127)), std::string ("Drawbar Organ Profile: Volume 0.0 dB"));
              });

        test ("MIDI 1.0 Protocol: a Registered Controller arrives as RPN selection and Data Entry",
              [&] ()
              {
                  auto words = interpreterOf (organ1);
                  expectEquals (words (cc1 (6, 127)), std::string {}); // nothing selected yet
                  expectEquals (words (cc1 (101, 0x40)), std::string {});
                  expectEquals (words (cc1 (100, 0x32)), std::string {});
                  expectEquals (words (cc1 (6, 127)), std::string ("Drawbar Organ Profile: 8' Drawbar 8 (full)"));
                  expectEquals (words (cc1 (38, 127)), std::string ("Drawbar Organ Profile: 8' Drawbar 8 (full)"));
                  expectEquals (words (cc1 (6, 0)), std::string ("Drawbar Organ Profile: 8' Drawbar 0 (off)"));
                  // Data Increment and Decrement change the selected one, by no setting of their own
                  expectEquals (words (cc1 (96, 0)), std::string ("Drawbar Organ Profile: 8' Drawbar"));
                  expectEquals (words (cc1 (97, 0)), std::string ("Drawbar Organ Profile: 8' Drawbar"));
                  words (cc1 (99, 1)); // an NRPN takes Data Entry away from the RPN
                  expectEquals (words (cc1 (6, 127)), std::string {});
                  words (cc1 (101, 0x40));
                  words (cc1 (100, 0x32));
                  words (cc1 (121, 0)); // and so does Reset All Controllers
                  expectEquals (words (cc1 (6, 127)), std::string {});
              });

        // M2-122 section 3.1
        const ProfileId rotary { 0x7E, 0x22, 0x00, 0x01, 0x01 };

        test ("rotary speaker: the Registered Controllers of Tables 5 and 6",
              [&] ()
              {
                  auto words = interpreterOf (rotary);
                  const std::pair<Packet, const char*> messages[] {
                      { rc (0x60, 0x20, 0x7FFFFFFF), "Rotary Speed slow" },
                      { rc (0x60, 0x20, 0x80000000), "Rotary Speed fast" },
                      { rc (0x60, 0x21, 0u), "Rotary Effect off" },
                      { rc (0x60, 0x21, 0xFFFFFFFF), "Rotary Effect on" },
                      { rc (0x60, 0x22, 0u), "Rotary Brake rotate" },
                      { rc (0x60, 0x22, 0x80000000), "Rotary Brake stop" },
                      { rc (0x60, 0x23, 0x80000000), "Horn Slow Speed 50% toward fastest" },
                      { rc (0x60, 0x24, 0u), "Horn Fast Speed slowest" },
                      { rc (0x60, 0x25, 0u), "Woofer Slow Speed slowest" },
                      { rc (0x60, 0x26, 0u), "Woofer Fast Speed slowest" },
                      { rc (0x60, 0x27, 0u), "Horn Accelerate Time slowest" },
                      { rc (0x60, 0x28, 0xFFFFFFFF), "Horn Decelerate Time fastest" },
                      { rc (0x60, 0x29, 0u), "Woofer Accelerate Time slowest" },
                      { rc (0x60, 0x2A, 0u), "Woofer Decelerate Time slowest" },
                      { rc (0x60, 0x2B, 0xC8000000), "Horn Level 78%" },
                      { rc (0x60, 0x2C, 0xFFFFFFFF), "Woofer Level 100%" },
                      { rc (0x60, 0x2D, 0u), "Rotary Overdrive Amount 0%" },
                      { cc (121, 0u), "Reset All Controllers" },
                  };
                  for (const auto& [packet, expected] : messages)
                      expectEquals (words (packet), std::string ("Rotary Speaker Profile: ") + expected);
                  expectEquals (words (rc (0x60, 0x2E, 0u)), std::string {});
                  expectEquals (words (rc (0x40, 0x30, 0u)), std::string {});
                  expectEquals (words (cc (7, 0u)), std::string {});
              });

        // M2-113 section 2.2
        const ProfileId mapping { 0x7E, 0x21, 0x00, 0x01, 0x01 };

        test ("default CC mapping: the controllers Appendix A gives a function",
              [&] ()
              {
                  auto words = interpreterOf (mapping);
                  const std::pair<Packet, const char*> messages[] {
                      { cc (0, 0u), "Bank Select" },
                      { cc (1, 0u), "Modulation Wheel or Lever" },
                      { cc (7, 0u), "Channel Volume -inf dB" },
                      // Appendix B: 40 log10 of the value, and the three places of Pan it names
                      { cc (7, 0xC1041041), "Channel Volume -4.9 dB" },
                      { cc (11, 0xFFFFFFFF), "Expression Controller 0.0 dB" },
                      { cc (10, 0u), "Pan hard left" },
                      { cc (10, 0x80000000), "Pan center" },
                      { cc (10, 0xFFFFFFFF), "Pan hard right" },
                      { cc (10, 0x40000000), "Pan" },
                      { cc (65, 0x80000000), "Portamento On/Off on" },
                      { cc (66, 0x80000000), "Sostenuto on" },
                      { cc (67, 0x80000000), "Soft Pedal on" },
                      { cc (69, 0x80000000), "Hold 2 on" },
                      { cc (33, 0u), "LSB for Modulation Wheel or Lever" },
                      { cc (64, 0x7FFFFFFF), "Damper Pedal (Sustain) off" },
                      { cc (64, 0x80000000), "Damper Pedal (Sustain) on" },
                      { cc (68, 0u), "Legato Footswitch normal" },
                      { cc (68, 0xFFFFFFFF), "Legato Footswitch legato" },
                      { cc (74, 0u), "Sound Controller 5 (Brightness)" },
                      { cc (91, 0u), "Effects 1 Depth (Reverb Send Level)" },
                      { cc (101, 0u), "RPN MSB" },
                      { cc (122, 0u), "Local Control off" },
                      { cc (122, 0xFFFFFFFF), "Local Control on" },
                      { cc (122, 0x80000000), "Local Control" },
                      { cc (126, 0u), "Mono Mode On a channel for each voice" },
                      { cc (126, 4u << 25), "Mono Mode On 4 channels" },
                      { cc (127, 0u), "Poly Mode On" },
                  };
                  for (const auto& [packet, expected] : messages)
                      expectEquals (words (packet), std::string ("Default CC Mapping Profile: ") + expected);
              });

        test ("default CC mapping: the Undefined controllers, their LSBs and other messages show nothing",
              [&] ()
              {
                  auto words = interpreterOf (mapping);
                  // every number Appendix A calls Undefined, and the LSBs of those
                  std::vector<int> undefined { 3, 9, 14, 15, 35, 41, 46, 47, 85, 86, 87, 89, 90 };
                  for (int number = 20; number <= 31; ++number)
                      undefined.insert (undefined.end (), { number, number + 32 });
                  for (int number = 102; number <= 119; ++number)
                      undefined.push_back (number);
                  for (const int number : undefined)
                      expectEquals (words (cc (number, 0u)), std::string {});
                  // section 2.3: Registered Controllers are fixed by MIDI, not by this profile
                  expectEquals (words (rc (0, 0, 0u)), std::string {});
              });

        test ("a controller is interpreted only on a covered channel, while its profile is enabled",
              [&] ()
              {
                  for (const auto& id : { mapping, organ1, rotary })
                  {
                      ProfileTracker tracker { registry };
                      const auto ci = [] (const std::vector<uint8_t>& bytes)
                      {
                          scope::Message m { MessageType::ci, 0, bytes };
                          m.endpointIndex = 0;
                          return m;
                      };
                      // CC 121 is in all three tables
                      const auto reset = [] (int channel)
                      {
                          Packet p { Midi2ControlChange { 1_gr, MidiChannel (channel), 121, uint32_t { 0 } } };
                          p.endpointIndex = 0;
                          return p;
                      };
                      expect (! tracker.interpret (reset (3)).has_value ());
                      tracker.hear (ci (CiProfileEnabled::make (2, 0x100, id, 1, 2)));
                      expect (tracker.interpret (reset (3)).has_value ()); // channel 3 is address 2
                      expect (! tracker.interpret (reset (4)).has_value ());
                      tracker.hear (ci (CiProfileDisabled::make (2, 0x100, id, 1, 2)));
                      expect (! tracker.interpret (reset (3)).has_value ());
                  }
              });
    }
};

static Test_ControllerInterpreter testControllerInterpreter;
