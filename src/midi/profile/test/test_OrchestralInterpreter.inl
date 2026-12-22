// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/ci/profile.h"
#include "midi/profile/profileTracker.h"
#include "midi/ci/test/ciTestHelpers.h"
#include "midi/ump/channelVoice1.h"
#include "midi/ump/channelVoice2.h"

class Test_OrchestralInterpreter : public TestSuite
{
public:
    Test_OrchestralInterpreter ()
    : TestSuite ("OrchestralArticulationInterpreter", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;
        const auto& registry = ProfileRegistry::standard ();
        const ProfileId profileId { 0x7E, 0x21, 0x01, 0x01, 0x01 };
        const EnabledProfile where { profileId };

        // M2-123 Figure 1: the subclass is the top four bits of the Attribute field
        const auto noteOn = [] (int attributeType, int attribute)
        {
            Midi2NoteOn n { 1_gr, 1_ch, 60, uint16_t { 0x8000 } };
            n.attributeType (attributeType);
            n.attributeValue (attribute);
            return Packet { n };
        };
        const auto words = [&] (int attributeType, int attribute)
        {
            auto interpreter = registry.makeInterpreter (profileId);
            const auto i = interpreter->interpret (noteOn (attributeType, attribute), where);
            return i ? registry.describe (*i) : std::string { "(nothing)" };
        };
        const std::string prefix = "Orchestral Articulation Profile: ";

        // Written out from M2-123 Tables 7 to 15, in the spec's own spelling (accents, en dashes), not from the code's own table. "" is reserved.
        struct Classification
        {
            int attributeType;
            std::string name;
            std::array<std::string, 16> subclasses;
        };
        const std::vector<Classification> spec {
            { 0x10, "Core Sounds – Sustains and Strikes",
              { "Normal Sustains & Strikes (PART 1)", "Normal Sustains & Strikes (PART 2)", "Legato and Legato Slurred",
                "Molto Legato", "Glissando", "Détaché", "Marcato", "Martelé", "Senza Vibrato", "Con Vibrato",
                "Synchronized Vibrato", "", "", "", "", "" } },
            { 0x11, "Staccatos and Shorts",
              { "Normal Staccato Off String", "Normal Staccato On String", "Slurred Staccato", "Accented Staccato",
                "Staccatissimo", "Spiccato", "Sautillé", "Martellato", "Long Staccato", "Portato", "Pizzicato",
                "Bartok Pizzicato", "Col Legno Battuto", "Col Legno Gestrichen", "String Hand Tap", "Jete" } },
            { 0x12, "Same Note Trills/Repeats",
              { "Tremolo / Flutter tongue", "Growl / Razz", "Other Coloristic Tremolo", "One Note Trills", "2 Repeats",
                "3 Repeats", "4 Repeats", "5 Repeats", "6 Repeats", "Faster Repeats", "", "", "", "", "", "" } },
            { 0x13, "Intervallic Trills",
              { "Half Step (Classical)", "Half Step (Baroque)", "Whole Step (Classical)", "Whole Step (Baroque)",
                "Minor 3rd", "Major 3rd", "Perfect 4th", "Tritone", "Perfect 5th", "Minor 6th", "Major 6th",
                "Minor 7th", "Major 7th", "Octave", "", "" } },
            { 0x14, "Additional Colors – Sustained",
              { "Harmonics – Natural", "Harmonics – Artificial", "Col Legno Tratto", "Flautando",
                "Polyphony: multiple octaves", "Polyphony: intervals, chords, etc.", "Cuivré", "Lontano",
                "Singing into Instrument", "", "", "", "", "", "", "" } },
            { 0x15, "Pitch and Dynamic Gestures",
              { "Pitch Fall End", "Pitch Fall Start", "Pitch Rise End", "Pitch Rise Start", "Blue Note Down",
                "Blue Note Up", "Grace Notes \"Classical\" (Starts Below)", "Grace Notes \"Baroque\" (Starts Above)",
                "Shakes", "Crescendo", "Decrescendo", "Cresc -> Decresc", "Decresc -> Cresc", "Sfz Crescendo", "",
                "" } },
            { 0x16, "Scales, Runs, and Arpeggios",
              { "Playable Runs", "Playable Tremolos", "Playable Glissando", "Scales/Runs Major", "Scales/Runs Minor",
                "Scales/Runs Dominant 7th", "Scales/Runs diminished (whole/half) or Other 1",
                "Scales/Runs diminished (half/whole) or Other 2", "Whole Tone Scale 1 (includes C)",
                "Whole Tone Scale 2 (incudes C#)", "Pentatonic Scale (maj)", "Pentatonic Scale (min)", "Lydian",
                "Lydian b7", "Chromatic", "Other Scales and Runs" } },
            { 0x17, "Effects and Noises",
              { "Assorted noises, Air Sound, or effects – Sustained", "Behind the Bridge – Sustained",
                "Random Pizz – Sustained", "Harmonic Glissando", "Random Glissando",
                "Air sound, Chiffs/Squeak/Lip-Pizz – Short", "Mechanical sounds – Sustained",
                "Mechanical sounds – Short", "Finger Glide", "Fret Buzz/Noise", "Thump", "Knock", "Slap", "Pop", "Tap",
                "Click" } },
        };

        test ("every defined classification and subclass is named as the spec words it",
              [&] ()
              {
                  for (const auto& c : spec)
                      for (int sub = 0; sub < 16; ++sub)
                      {
                          const auto expected = c.subclasses[static_cast<size_t> (sub)];
                          const auto subName =
                              expected.empty () ? "reserved subclass 0x" + juce::String::toHexString (sub).toUpperCase ().toStdString ()
                                                : expected;
                          expect (words (c.attributeType, sub << 12) == prefix + c.name + ", " + subName,
                                  "type " + juce::String (c.attributeType) + " subclass " + juce::String (sub));
                      }
              });

        test ("the words are UTF-8, so a row shows the spec's accents and en dashes",
              [&] ()
              {
                  const auto shown = juce::String::fromUTF8 (words (0x10, 0x5000).c_str ());
                  expect (shown.endsWith (juce::String::fromUTF8 ("Détaché")));
                  expect (shown.containsChar (0x2013));
              });

        test ("only the top four bits of the Attribute field are the subclass",
              [&] ()
              {
                  expect (words (0x10, 0x2FFF) == words (0x10, 0x2000));
                  expect (words (0x10, 0x0FFF) == words (0x10, 0x0000));
                  expect (words (0x11, 0xA123) == prefix + "Staccatos and Shorts, Pizzicato");
              });

        test ("reserved classifications say so",
              [&] ()
              {
                  expect (words (0x18, 0x1000) == prefix + "reserved classification 0x18");
                  expect (words (0x19, 0) == prefix + "reserved classification 0x19");
              });

        test ("custom classifications say so, with the raw value",
              [&] ()
              {
                  for (int type = 0x1A; type <= 0x1F; ++type)
                      expect (words (type, 0x3ABC)
                              == prefix + "custom classification 0x" + juce::String::toHexString (type).toUpperCase ().toStdString ()
                                     + ", subclass 0x3 (attribute 0x3ABC)");
              });

        test ("an attribute type outside 0x10 to 0x1F shows nothing, and so does a Note Off or a MIDI 1.0 Note On",
              [&] ()
              {
                  for (const int type : { 0x00, 0x01, 0x04, 0x0F, 0x20, 0xFF })
                      expect (words (type, 0x1000) == "(nothing)");
                  auto interpreter = registry.makeInterpreter (profileId);
                  Midi2NoteOff off { 1_gr, 1_ch, 60, uint16_t { 0 } };
                  off.attributeType (0x10);
                  off.attributeValue (0x1000);
                  expect (! interpreter->interpret (Packet { off }, where).has_value ());
                  const Packet midi1 = Midi1NoteOn { 1_gr, 1_ch, 60, 100 };
                  expect (! interpreter->interpret (midi1, where).has_value ());
              });

        test ("nothing is added on a channel the profile does not cover, or once it is disabled",
              [&] ()
              {
                  ProfileTracker tracker { registry };
                  const auto ci = [] (const std::vector<uint8_t>& bytes)
                  {
                      scope::Message m { MessageType::ci, 0, bytes };
                      m.endpointIndex = 0;
                      return m;
                  };
                  const auto on = [&] (int channel)
                  {
                      Packet p = Midi2NoteOn { 1_gr, MidiChannel (channel), 60, uint16_t { 0x8000 } };
                      auto n = Midi2Note { p };
                      n.attributeType (0x11);
                      n.attributeValue (0xA000);
                      Packet q { n };
                      q.endpointIndex = 0;
                      return q;
                  };
                  expect (! tracker.interpret (on (3)).has_value ());
                  tracker.hear (ci (CiProfileEnabled::make (2, 0x100, profileId, 1, 2)));
                  const auto covered = tracker.interpret (on (3)); // channel 3 is address 2
                  expect (covered.has_value ());
                  expect (registry.describe (*covered) == prefix + "Staccatos and Shorts, Pizzicato");
                  expect (! tracker.interpret (on (4)).has_value ());
                  tracker.hear (ci (CiProfileDisabled::make (2, 0x100, profileId, 1, 2)));
                  expect (! tracker.interpret (on (3)).has_value ());
              });
    }
};

static Test_OrchestralInterpreter testOrchestralInterpreter;
