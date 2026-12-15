/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.
 */

#include <JuceHeader.h>

#include <array>

#include "midi/ump/channelVoice2.h"
#include "orchestralInterpreter.h"

namespace scope
{
namespace
{
    using Subclasses = std::array<const char*, 16>;

    // The classifications of Table 7, 0x10 to 0x17, and their subclasses (Tables 8 to 15), worded as the spec does
    // (UTF-8: its accents and en dashes). A null is a subclass the spec marks reserved.
    constexpr std::array<const char*, 8> classificationNames {
        "Core Sounds – Sustains and Strikes", "Staccatos and Shorts",
        "Same Note Trills/Repeats",           "Intervallic Trills",
        "Additional Colors – Sustained",      "Pitch and Dynamic Gestures",
        "Scales, Runs, and Arpeggios",        "Effects and Noises",
    };

    // clang-format off
    constexpr std::array<Subclasses, 8> subclassNames { {
        { "Normal Sustains & Strikes (PART 1)", "Normal Sustains & Strikes (PART 2)", "Legato and Legato Slurred",
          "Molto Legato", "Glissando", "Détaché", "Marcato", "Martelé", "Senza Vibrato", "Con Vibrato",
          "Synchronized Vibrato", nullptr, nullptr, nullptr, nullptr, nullptr },
        { "Normal Staccato Off String", "Normal Staccato On String", "Slurred Staccato", "Accented Staccato",
          "Staccatissimo", "Spiccato", "Sautillé", "Martellato", "Long Staccato", "Portato", "Pizzicato",
          "Bartok Pizzicato", "Col Legno Battuto", "Col Legno Gestrichen", "String Hand Tap", "Jete" },
        { "Tremolo / Flutter tongue", "Growl / Razz", "Other Coloristic Tremolo", "One Note Trills", "2 Repeats",
          "3 Repeats", "4 Repeats", "5 Repeats", "6 Repeats", "Faster Repeats", nullptr, nullptr, nullptr, nullptr,
          nullptr, nullptr },
        { "Half Step (Classical)", "Half Step (Baroque)", "Whole Step (Classical)", "Whole Step (Baroque)",
          "Minor 3rd", "Major 3rd", "Perfect 4th", "Tritone", "Perfect 5th", "Minor 6th", "Major 6th", "Minor 7th",
          "Major 7th", "Octave", nullptr, nullptr },
        { "Harmonics – Natural", "Harmonics – Artificial", "Col Legno Tratto", "Flautando",
          "Polyphony: multiple octaves", "Polyphony: intervals, chords, etc.", "Cuivré", "Lontano",
          "Singing into Instrument", nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr },
        { "Pitch Fall End", "Pitch Fall Start", "Pitch Rise End", "Pitch Rise Start", "Blue Note Down",
          "Blue Note Up", "Grace Notes \"Classical\" (Starts Below)", "Grace Notes \"Baroque\" (Starts Above)",
          "Shakes", "Crescendo", "Decrescendo", "Cresc -> Decresc", "Decresc -> Cresc", "Sfz Crescendo", nullptr,
          nullptr },
        { "Playable Runs", "Playable Tremolos", "Playable Glissando", "Scales/Runs Major", "Scales/Runs Minor",
          "Scales/Runs Dominant 7th", "Scales/Runs diminished (whole/half) or Other 1",
          "Scales/Runs diminished (half/whole) or Other 2", "Whole Tone Scale 1 (includes C)",
          "Whole Tone Scale 2 (incudes C#)", "Pentatonic Scale (maj)", "Pentatonic Scale (min)", "Lydian",
          "Lydian b7", "Chromatic", "Other Scales and Runs" },
        { "Assorted noises, Air Sound, or effects – Sustained", "Behind the Bridge – Sustained",
          "Random Pizz – Sustained", "Harmonic Glissando", "Random Glissando",
          "Air sound, Chiffs/Squeak/Lip-Pizz – Short", "Mechanical sounds – Sustained", "Mechanical sounds – Short",
          "Finger Glide", "Fret Buzz/Noise", "Thump", "Knock", "Slap", "Pop", "Tap", "Click" },
    } };
    // clang-format on

    std::string hex (int value)
    {
        return juce::String::toHexString (value).toUpperCase ().toStdString ();
    }
} // namespace

std::optional<Interpretation> OrchestralArticulationInterpreter::interpret (const Packet& packet,
                                                                            const EnabledProfile& profile)
{
    if (packet.messageType () != MessageTypes::midi2ChannelVoice)
        return std::nullopt;
    const Midi2Note note { packet };
    if (note.status () != UmpValues::ChannelVoice::noteOn)
        return std::nullopt;
    const auto type = note.attributeType ();
    if (type < firstClassification || type > lastClassification)
        return std::nullopt;

    Interpretation result;
    result.profile        = profile.id;
    result.classification = static_cast<uint8_t> (type);
    result.value          = static_cast<uint16_t> (note.attributeValue ());
    result.subclass       = static_cast<uint8_t> (result.value >> 12);
    return result;
}

std::string OrchestralArticulationInterpreter::describe (const Interpretation& i) const
{
    const auto index = static_cast<size_t> (i.classification - firstClassification);
    if (i.classification < firstClassification || i.classification > lastClassification)
        return {};
    if (index >= classificationNames.size ())
    {
        const auto kind = i.classification <= 0x19 ? "reserved classification 0x" : "custom classification 0x";
        const auto text = std::string { kind } + hex (i.classification);
        return i.classification <= 0x19 ? text : text + ", subclass 0x" + hex (i.subclass) + " (attribute 0x" + hex (i.value) + ")";
    }

    const auto* subclass = subclassNames[index][i.subclass & 0x0F];
    return std::string { classificationNames[index] } + ", "
           + (subclass != nullptr ? std::string { subclass } : "reserved subclass 0x" + hex (i.subclass));
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_OrchestralInterpreter.inl"
#endif
