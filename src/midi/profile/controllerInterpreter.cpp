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

#include <algorithm>
#include <cmath>
#include <iterator>

#include "controllerInterpreter.h"
#include "midi/ump/channelVoice1.h"
#include "midi/ump/channelVoice2.h"

namespace scope
{
namespace
{
constexpr int cc = ProfileControl::controlChange;

constexpr ProfileControl defaultMapping[] {
    { cc, 0, "Bank Select" },
    { cc, 1, "Modulation Wheel or Lever" },
    { cc, 2, "Breath Controller" },
    { cc, 4, "Foot Controller" },
    { cc, 5, "Portamento Time" },
    { cc, 6, "Data Entry MSB" },
    { cc, 7, "Channel Volume", ControlReading::gain },
    { cc, 8, "Balance" },
    { cc, 10, "Pan", ControlReading::pan },
    { cc, 11, "Expression Controller", ControlReading::gain },
    { cc, 12, "Effect Control 1" },
    { cc, 13, "Effect Control 2" },
    { cc, 16, "General Purpose Controller 1" },
    { cc, 17, "General Purpose Controller 2" },
    { cc, 18, "General Purpose Controller 3" },
    { cc, 19, "General Purpose Controller 4" },
    { cc, 32, "LSB for Bank Select" },
    { cc, 33, "LSB for Modulation Wheel or Lever" },
    { cc, 34, "LSB for Breath Controller" },
    { cc, 36, "LSB for Foot Controller" },
    { cc, 37, "LSB for Portamento Time" },
    { cc, 38, "LSB for Data Entry" },
    { cc, 39, "LSB for Channel Volume" },
    { cc, 40, "LSB for Balance" },
    { cc, 42, "LSB for Pan" },
    { cc, 43, "LSB for Expression Controller" },
    { cc, 44, "LSB for Effect Control 1" },
    { cc, 45, "LSB for Effect Control 2" },
    { cc, 48, "LSB for General Purpose Controller 1" },
    { cc, 49, "LSB for General Purpose Controller 2" },
    { cc, 50, "LSB for General Purpose Controller 3" },
    { cc, 51, "LSB for General Purpose Controller 4" },
    { cc, 64, "Damper Pedal (Sustain)", ControlReading::offOn },
    { cc, 65, "Portamento On/Off", ControlReading::offOn },
    { cc, 66, "Sostenuto", ControlReading::offOn },
    { cc, 67, "Soft Pedal", ControlReading::offOn },
    { cc, 68, "Legato Footswitch", ControlReading::legato },
    { cc, 69, "Hold 2", ControlReading::offOn },
    { cc, 70, "Sound Controller 1 (Sound Variation)" },
    { cc, 71, "Sound Controller 2 (Timbre/Harmonic Intensity)" },
    { cc, 72, "Sound Controller 3 (Release Time)" },
    { cc, 73, "Sound Controller 4 (Attack Time)" },
    { cc, 74, "Sound Controller 5 (Brightness)" },
    { cc, 75, "Sound Controller 6 (Decay Time)" },
    { cc, 76, "Sound Controller 7 (Vibrato Rate)" },
    { cc, 77, "Sound Controller 8 (Vibrato Depth)" },
    { cc, 78, "Sound Controller 9 (Vibrato Delay)" },
    { cc, 79, "Sound Controller 10" },
    { cc, 80, "General Purpose Controller 5" },
    { cc, 81, "General Purpose Controller 6" },
    { cc, 82, "General Purpose Controller 7" },
    { cc, 83, "General Purpose Controller 8" },
    { cc, 84, "Portamento Control" },
    { cc, 88, "High Resolution Velocity Prefix" },
    { cc, 91, "Effects 1 Depth (Reverb Send Level)" },
    { cc, 92, "Effects 2 Depth (Tremolo Depth)" },
    { cc, 93, "Effects 3 Depth (Chorus Send Level)" },
    { cc, 94, "Effects 4 Depth (Celeste (Detune) Depth)" },
    { cc, 95, "Effects 5 Depth (Phaser Depth)" },
    { cc, 96, "Data Increment" },
    { cc, 97, "Data Decrement" },
    { cc, 98, "NRPN LSB" },
    { cc, 99, "NRPN MSB" },
    { cc, 100, "RPN LSB" },
    { cc, 101, "RPN MSB" },
    { cc, 120, "All Sound Off" },
    { cc, 121, "Reset All Controllers" },
    { cc, 122, "Local Control", ControlReading::localControl },
    { cc, 123, "All Notes Off" },
    { cc, 124, "Omni Mode Off" },
    { cc, 125, "Omni Mode On" },
    { cc, 126, "Mono Mode On", ControlReading::monoChannels },
    { cc, 127, "Poly Mode On" },
};

constexpr ProfileControl drawbarOrgan[] {
    { cc, 7, "Volume", ControlReading::gain },
    { cc, 11, "Expression", ControlReading::gain },
    { cc, 64, "Sustain", ControlReading::offOn, true },
    { cc, 67, "Soft Pedal", ControlReading::softPedal, true },
    { cc, 120, "All Sound Off" },
    { cc, 121, "Reset All Controllers" },
    { cc, 123, "All Notes Off" },
    { cc, 124, "Omni Mode Off" },
    { cc, 125, "Omni Mode On" },
    { cc, 126, "Mono Mode On" },
    { cc, 127, "Poly Mode On" },
    { 0x40, 0x30, "16' Drawbar", ControlReading::drawbar },
    { 0x40, 0x31, "5-1/3' Drawbar", ControlReading::drawbar },
    { 0x40, 0x32, "8' Drawbar", ControlReading::drawbar },
    { 0x40, 0x33, "4' Drawbar", ControlReading::drawbar },
    { 0x40, 0x34, "2-2/3' Drawbar", ControlReading::drawbar },
    { 0x40, 0x35, "2' Drawbar", ControlReading::drawbar },
    { 0x40, 0x36, "1-3/5' Drawbar", ControlReading::drawbar },
    { 0x40, 0x37, "1-1/3' Drawbar", ControlReading::drawbar },
    { 0x40, 0x38, "1' Drawbar", ControlReading::drawbar },
    { 0x40, 0x39, "Vibrato/Chorus Type", ControlReading::vibratoType, true },
    { 0x40, 0x3A, "Vibrato/Chorus", ControlReading::offOn, true },
    { 0x40, 0x3B, "Percussion", ControlReading::offOn, true },
    { 0x40, 0x3C, "Percussion Volume", ControlReading::normalSoft, true },
    { 0x40, 0x3D, "Percussion Decay", ControlReading::slowFast, true },
    { 0x40, 0x3E, "Percussion Type", ControlReading::harmonic, true },
    { 0x40, 0x40, "Key Click", ControlReading::percent, true },
    { 0x40, 0x41, "Crosstalk/Leakage", ControlReading::percent, true },
};

constexpr ProfileControl rotarySpeaker[] {
    { cc, 121, "Reset All Controllers" },
    { 0x60, 0x20, "Rotary Speed", ControlReading::slowFast },
    { 0x60, 0x21, "Rotary Effect", ControlReading::offOn },
    { 0x60, 0x22, "Rotary Brake", ControlReading::rotateStop },
    { 0x60, 0x23, "Horn Slow Speed", ControlReading::slowestToFastest },
    { 0x60, 0x24, "Horn Fast Speed", ControlReading::slowestToFastest },
    { 0x60, 0x25, "Woofer Slow Speed", ControlReading::slowestToFastest },
    { 0x60, 0x26, "Woofer Fast Speed", ControlReading::slowestToFastest },
    { 0x60, 0x27, "Horn Accelerate Time", ControlReading::slowestToFastest },
    { 0x60, 0x28, "Horn Decelerate Time", ControlReading::slowestToFastest },
    { 0x60, 0x29, "Woofer Accelerate Time", ControlReading::slowestToFastest },
    { 0x60, 0x2A, "Woofer Decelerate Time", ControlReading::slowestToFastest },
    { 0x60, 0x2B, "Horn Level", ControlReading::percent },
    { 0x60, 0x2C, "Woofer Level", ControlReading::percent },
    { 0x60, 0x2D, "Rotary Overdrive Amount", ControlReading::percent },
};

/// A MIDI 1.0 value of \c bits bits in the 32 of MIDI 2.0: the min-center-max scaling of M2-115.
uint32_t scaleUp (uint32_t value, int bits)
{
    const int shift       = 32 - bits;
    uint32_t scaled       = value << shift;
    const uint32_t center = 1u << (bits - 1);
    if (value <= center)
        return scaled;
    const int repeatBits = bits - 1;
    uint32_t repeat      = value & ((1u << repeatBits) - 1u);
    repeat               = shift > repeatBits ? repeat << (shift - repeatBits) : repeat >> (repeatBits - shift);
    for (; repeat != 0; repeat >>= repeatBits)
        scaled |= repeat;
    return scaled;
}

/// The words for the range \c value is in, given where each range starts.
template <size_t N> std::string rangeOf (uint32_t value, const uint32_t (&starts)[N], const char* const (&words)[N])
{
    const auto above = std::upper_bound (std::begin (starts), std::end (starts), value);
    return words[std::distance (std::begin (starts), above) - 1];
}

std::string read (ControlReading reading, uint32_t value)
{
    const bool high = value >= 0x80000000u;
    switch (reading)
    {
        case ControlReading::none: break;
        case ControlReading::offOn: return high ? "on" : "off";
        case ControlReading::softPedal: return high ? "soft" : "off";
        case ControlReading::legato: return high ? "legato" : "normal";
        case ControlReading::localControl: return value == 0 ? "off" : value == 0xFFFFFFFFu ? "on" : "";
        case ControlReading::monoChannels:
        {
            const auto channels = value >> 25;
            if (channels == 0)
                return "a channel for each voice";
            return std::to_string (channels) + (channels == 1 ? " channel" : " channels");
        }
        case ControlReading::gain:
        {
            if (value == 0)
                return "-inf dB";
            const auto db = 40.0 * std::log10 (value / 4294967295.0);
            return juce::String (db, 1).toStdString () + " dB";
        }
        case ControlReading::drawbar:
        {
            static constexpr uint32_t starts[] { 0x00000000, 0x1C71C71C, 0x38E38E38, 0x55555555, 0x71C71C71,
                                                 0x8E38E38D, 0xAAAAAAAA, 0xC71C71C6, 0xE38E38E2 };
            static constexpr const char* words[] { "0 (off)", "1", "2", "3", "4", "5", "6", "7", "8 (full)" };
            return rangeOf (value, starts, words);
        }
        case ControlReading::vibratoType:
        {
            static constexpr uint32_t starts[] { 0x00000000, 0x2AAAAAAA, 0x55555555,
                                                 0x80000000, 0xAAAAAAAA, 0xD5555555 };
            static constexpr const char* words[] { "V1", "C1", "V2", "C2", "V3", "C3" };
            return rangeOf (value, starts, words);
        }
        case ControlReading::normalSoft: return high ? "soft" : "normal";
        case ControlReading::slowFast: return high ? "fast" : "slow";
        case ControlReading::harmonic: return high ? "3rd harmonic" : "2nd harmonic";
        case ControlReading::rotateStop: return high ? "stop" : "rotate";
        case ControlReading::pan:
            // as a MIDI 1.0 value: 0, 64 and 127 (M2-113 Appendix B)
            return value == 0 ? "hard left" : value == 0x80000000u ? "center" : value == 0xFFFFFFFFu ? "hard right" : "";
        case ControlReading::slowestToFastest:
            if (value == 0 || value == 0xFFFFFFFFu)
                return value == 0 ? "slowest" : "fastest";
            return std::to_string (std::lround (100.0 * value / 4294967295.0)) + "% toward fastest";
        case ControlReading::percent:
            return std::to_string (std::lround (100.0 * value / 4294967295.0)) + "%";
    }
    return {};
}
} // namespace

std::span<const ProfileControl> defaultControlChangeControls () { return defaultMapping; }
std::span<const ProfileControl> drawbarOrganControls () { return drawbarOrgan; }
std::span<const ProfileControl> rotarySpeakerControls () { return rotarySpeaker; }

std::optional<Interpretation> ControllerInterpreter::find (int bank, int number, uint32_t value,
                                                           const EnabledProfile& profile) const
{
    for (size_t row = 0; row < controls.size (); ++row)
    {
        const auto& control = controls[row];
        if (control.bank != bank || control.number != number)
            continue;
        if (control.optional && profile.id.byte5 < 2)
            return std::nullopt;
        Interpretation result;
        result.profile  = profile.id;
        result.subclass = static_cast<uint8_t> (row);
        result.value    = value;
        return result;
    }
    return std::nullopt;
}

std::optional<Interpretation> ControllerInterpreter::controlChange (int number, uint32_t value,
                                                                    const EnabledProfile& profile)
{
    return find (ProfileControl::controlChange, number, value, profile);
}

std::optional<Interpretation> ControllerInterpreter::parameterNumber (int number, int value,
                                                                      const EnabledProfile& profile)
{
    enum : int
    {
        dataEntryMsb        = 6,
        dataEntryLsb        = 38,
        dataIncrement       = 96,
        dataDecrement       = 97,
        nrpnLsb             = 98,
        nrpnMsb             = 99,
        rpnSelectLsb        = 100,
        rpnSelectMsb        = 101,
        resetAllControllers = 121,
    };
    switch (number)
    {
        case rpnSelectMsb: rpnMsb = value; dataMsb = -1; break;
        case rpnSelectLsb: rpnLsb = value; dataMsb = -1; break;
        case nrpnMsb:
        case nrpnLsb:
        case resetAllControllers: rpnMsb = rpnLsb = dataMsb = -1; break;
        case dataIncrement:
        case dataDecrement:
        {
            if (rpnMsb < 0 || rpnLsb < 0)
                break;
            auto result = find (rpnMsb, rpnLsb, 0, profile);
            if (result)
                result->classification = 1;
            // the value of the Data Entry it changes is no longer known
            dataMsb = -1;
            return result;
        }
        case dataEntryMsb:
        case dataEntryLsb:
        {
            if (number == dataEntryMsb)
                dataMsb = value;
            if (rpnMsb < 0 || rpnLsb < 0 || dataMsb < 0)
                break;
            const int low = number == dataEntryLsb ? value : 0;
            return find (rpnMsb, rpnLsb, scaleUp (static_cast<uint32_t> (dataMsb << 7 | low), 14), profile);
        }
        default: break;
    }
    return std::nullopt;
}

std::optional<Interpretation> ControllerInterpreter::interpret (const Packet& packet, const EnabledProfile& profile)
{
    if (packet.messageType () == MessageTypes::midi1ChannelVoice)
    {
        const Midi1ControlChange change { packet };
        if (change.status () != UmpValues::ChannelVoice::controlChange)
            return std::nullopt;
        if (auto parameter = parameterNumber (change.controller (), change.value (), profile))
            return parameter;
        return controlChange (change.controller (), scaleUp (static_cast<uint32_t> (change.value ()), 7), profile);
    }

    if (packet.messageType () != MessageTypes::midi2ChannelVoice)
        return std::nullopt;
    const auto status = Midi2ChannelVoice { packet }.status ();
    if (status == UmpValues::ChannelVoice::controlChange)
    {
        const Midi2ControlChange change { packet };
        return controlChange (change.controller (), change.value (), profile);
    }
    if (status == UmpValues::ChannelVoice::registeredController)
    {
        const Midi2Controller change { packet };
        return find (change.bank (), change.controller (), change.value (), profile);
    }
    if (status == UmpValues::ChannelVoice::relativeRegisteredController)
    {
        const Midi2RelativeController change { packet };
        auto result = find (change.bank (), change.controller (), 0, profile);
        if (result)
            result->classification = 1;
        return result;
    }
    return std::nullopt;
}

std::string ControllerInterpreter::describe (const Interpretation& interpretation) const
{
    if (interpretation.subclass >= controls.size ())
        return {};
    const auto& control = controls[interpretation.subclass];
    const auto reading  = interpretation.classification == 0 ? read (control.reading, interpretation.value)
                                                             : std::string {};
    return reading.empty () ? std::string { control.name } : std::string { control.name } + " " + reading;
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_ControllerInterpreter.inl"
#endif
