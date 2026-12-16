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

#include "gm2Interpreter.h"
#include "gm2Sounds.h"
#include "midi/address.h"
#include "midi/ump/channelVoice1.h"
#include "midi/ump/channelVoice2.h"

namespace scope
{
namespace
{
constexpr int melodyBank  = 0x79;
constexpr int rhythmBank  = 0x78;
/// A half of the bank that has not been sent, as Interpretation::value holds it.
constexpr int unknownBank = 0xFF;
/// Channel 10, zero-based.
constexpr int rhythmChannel = 9;

constexpr int bankSelectMsb = 0;
constexpr int bankSelectLsb = 32;

/// The controllers and Channel Mode messages GM2 defines, as its sections 3.3 and 3.5 title them.
const char* controllerName (int number)
{
    switch (number)
    {
        case 1: return "Modulation Depth";
        case 5: return "Portamento Time";
        case 7: return "Channel Volume";
        case 10: return "Pan";
        case 11: return "Expression";
        case 64: return "Hold1 (Damper)";
        case 65: return "Portamento ON/OFF";
        case 66: return "Sostenuto";
        case 67: return "Soft";
        case 71: return "Filter Resonance (Timbre/Harmonic Intensity)";
        case 72: return "Release Time";
        case 73: return "Attack Time";
        case 74: return "Brightness";
        case 75: return "Decay Time";
        case 76: return "Vibrato Rate";
        case 77: return "Vibrato Depth";
        case 78: return "Vibrato Delay";
        case 91: return "Reverb Send Level";
        case 93: return "Chorus Send Level";
        case 120: return "All Sound Off";
        case 121: return "Reset All Controllers";
        case 123: return "All Notes Off";
        case 124: return "Omni Mode Off";
        case 125: return "Omni Mode On";
        case 126: return "Mono Mode On (Poly Mode Off)";
        case 127: return "Poly Mode On (Mono Mode Off)";
        default: return nullptr;
    }
}

/// The RPNs of bank 0 that GM2 defines (section 3.4), by their LSB.
const char* rpnName (int index)
{
    switch (index)
    {
        case 0: return "Pitch Bend Sensitivity";
        case 1: return "Channel Fine Tuning";
        case 2: return "Channel Coarse Tuning";
        case 5: return "Modulation Depth Range (Vibrato Depth Range)";
        default: return nullptr;
    }
}

std::string hexByte (int value)
{
    return juce::String::toHexString (value).paddedLeft ('0', 2).toUpperCase ().toStdString () + "H";
}

/// An interpretation of a kind, its profile still to be set.
Interpretation made (Gm2Interpreter::Kind kind, int subclass, uint32_t value = 0)
{
    Interpretation result;
    result.classification = static_cast<uint8_t> (kind);
    result.subclass       = static_cast<uint8_t> (subclass);
    result.value          = value;
    return result;
}
/// The RPN a Registered Controller is, if it is one GM2 defines.
std::optional<Interpretation> registeredController (int bank, int index)
{
    if (bank != 0 || rpnName (index) == nullptr)
        return std::nullopt;
    return made (Gm2Interpreter::Kind::rpn, index);
}
} // namespace

Gm2Interpreter::Channel& Gm2Interpreter::channelState (int group, int channel, const EnabledProfile& profile)
{
    auto& state = states[static_cast<size_t> (group * 16 + channel)];
    if (! state)
    {
        state.emplace ();
        if (! profile.foundOn)
        {
            const bool rhythm = mode == Mode::melodyAndRhythm && channel == rhythmChannel;
            state->rhythm     = rhythm;
            state->bankMsb    = rhythm ? rhythmBank : melodyBank;
            state->bankLsb    = 0;
        }
    }
    return *state;
}

std::optional<Interpretation> Gm2Interpreter::programChange (Channel& state, int program)
{
    const bool melodyOnly = mode == Mode::melodyOnly;
    if (state.bankMsb == rhythmBank && ! melodyOnly)
    {
        state.rhythm  = true;
        state.program = program;
        return made (Kind::drumSet, program);
    }
    if (state.bankMsb == melodyBank)
    {
        state.rhythm = false;
        // which variation depends on the LSB
        if (state.bankLsb >= 0)
            return made (Kind::timbre, program, static_cast<uint32_t> (state.bankLsb));
    }
    else if (state.bankMsb >= 0)
        return std::nullopt; // a bank GM2 does not define, or percussion on a Melody Channel
    else
        state.rhythm.reset ();
    return made (Kind::unknownProgram, program);
}

std::optional<Interpretation> Gm2Interpreter::note (const Channel& state, int number) const
{
    // a Melody Channel's notes are just notes, and every channel of a melody only profile is one
    if (mode == Mode::melodyOnly)
        return std::nullopt;
    if (! state.rhythm)
        return made (Kind::unknownNote, 0);
    if (! *state.rhythm || gm2::percussionName (state.program, number) == nullptr)
        return std::nullopt;
    return made (Kind::percussion, state.program, static_cast<uint32_t> (number));
}

std::optional<Interpretation> Gm2Interpreter::bankSelect (Channel& state, bool msb, int value) const
{
    (msb ? state.bankMsb : state.bankLsb) = value;
    const bool known = state.bankMsb == melodyBank
                       || (state.bankMsb == rhythmBank && mode == Mode::melodyAndRhythm);
    if (state.bankMsb >= 0 && ! known)
        return std::nullopt;
    const auto half = [] (int bank) { return static_cast<uint32_t> (bank < 0 ? unknownBank : bank); };
    return made (Kind::bankSelect, msb ? 0 : 1, half (state.bankMsb) << 8 | half (state.bankLsb));
}

std::optional<Interpretation> Gm2Interpreter::controlChange (Channel& state, int number, int value, bool midi1)
{
    using namespace controlNumber;
    if (number == bankSelectMsb || number == bankSelectLsb)
        return bankSelect (state, number == bankSelectMsb, value);
    if (midi1)
    {
        const auto change = state.rpn.controlChange (number, value);
        if (number == rpnSelectMsb || number == rpnSelectLsb)
            return made (Kind::rpnSelect, number, state.rpn.isNull () ? 1u : 0u);
        if (number == dataEntryMsb || number == dataEntryLsb)
        {
            if (change && change->bank == 0 && rpnName (change->index) != nullptr)
                return made (Kind::rpn, change->index);
            return std::nullopt;
        }
    }
    if (controllerName (number) == nullptr)
        return std::nullopt;
    return made (Kind::controller, number);
}

std::optional<Interpretation> Gm2Interpreter::interpret (const Packet& packet, const EnabledProfile& profile)
{
    const auto channel = channelOf (packet);
    if (! channel)
        return std::nullopt;
    const bool midi1 = packet.messageType () == MessageTypes::midi1ChannelVoice;
    auto& state      = channelState (packet.group (), *channel, profile);

    std::optional<Interpretation> result;
    // the status field is the same in both protocols
    switch (static_cast<int> (Midi2ChannelVoice { packet }.status ()))
    {
        case UmpValues::ChannelVoice::programChange:
        {
            if (midi1)
            {
                result = programChange (state, Midi1ProgramChange { packet }.program ());
                break;
            }
            const Midi2ProgramChange change { packet };
            if (change.bankValid ())
            {
                state.bankMsb = change.bankMsb ();
                state.bankLsb = change.bankLsb ();
            }
            result = programChange (state, change.program ());
            break;
        }
        case UmpValues::ChannelVoice::noteOn:
        case UmpValues::ChannelVoice::noteOff:
            result = note (state, midi1 ? static_cast<int> (Midi1Note { packet }.note ())
                                        : static_cast<int> (Midi2Note { packet }.note ()));
            break;
        case UmpValues::ChannelVoice::controlChange:
            if (midi1)
            {
                const Midi1ControlChange change { packet };
                result = controlChange (state, change.controller (), change.value (), true);
            }
            else
            {
                const Midi2ControlChange change { packet };
                result = controlChange (state, change.controller (), static_cast<int> (change.value () >> 25), false);
            }
            break;
        // the MIDI 1.0 Protocol has neither of these statuses
        case UmpValues::ChannelVoice::registeredController:
        {
            const Midi2Controller change { packet };
            result = registeredController (change.bank (), change.controller ());
            break;
        }
        case UmpValues::ChannelVoice::relativeRegisteredController:
        {
            const Midi2RelativeController change { packet };
            result = registeredController (change.bank (), change.controller ());
            break;
        }
        case UmpValues::ChannelVoice::pitchBend: result = made (Kind::pitchBend, 0); break;
        case UmpValues::ChannelVoice::channelPressure: result = made (Kind::channelPressure, 0); break;
        default: break;
    }
    if (result)
        result->profile = profile.id;
    return result;
}

std::string Gm2Interpreter::describe (const Interpretation& interpretation) const
{
    const int number       = interpretation.subclass;
    const auto value       = static_cast<int> (interpretation.value);
    const auto programText = [number] { return std::to_string (number + 1); };
    const auto word        = [] (const char* name) { return std::string { name == nullptr ? "" : name }; };
    switch (static_cast<Kind> (interpretation.classification))
    {
        case Kind::timbre:
        {
            if (const auto* name = gm2::timbreName (number, value))
                return name;
            return word (gm2::timbreName (number, 0)) + " (bank " + hexByte (melodyBank) + "/" + hexByte (value)
                   + " undefined: " + hexByte (melodyBank) + "/00H)";
        }
        case Kind::drumSet:
        {
            if (const auto* name = gm2::drumSetName (number))
                return name;
            return word (gm2::drumSetName (0)) + " (drum set " + programText () + " undefined: program 1)";
        }
        case Kind::percussion: return word (gm2::percussionName (number, value));
        case Kind::unknownProgram: return "program " + programText () + ", bank unknown";
        case Kind::unknownNote: return "bank unknown";
        case Kind::bankSelect:
        {
            const int msb = value >> 8;
            const int lsb = value & 0xFF;
            std::string text { "Bank Select: " };
            if (msb == unknownBank)
                text += "variation " + hexByte (lsb) + ", bank unknown";
            else
            {
                const bool rhythm = msb == rhythmBank;
                text += rhythm ? "rhythm bank" : "melody bank";
                // the bank is whole once its LSB is what was sent
                if (number == 1)
                    text += " " + hexByte (msb) + "/" + hexByte (lsb);
            }
            return text + ", at the next Program Change";
        }
        case Kind::controller: return word (controllerName (number));
        case Kind::rpn: return word (rpnName (number));
        case Kind::rpnSelect: return value != 0 ? "RPN NULL" : number == controlNumber::rpnSelectMsb ? "RPN MSB" : "RPN LSB";
        case Kind::pitchBend: return "Pitch Bend";
        case Kind::channelPressure: return "Channel Pressure";
    }
    return {};
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_Gm2Interpreter.inl"
#endif
