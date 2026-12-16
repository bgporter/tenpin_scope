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

#include "midi/address.h"
#include "midi/ump/channelVoice1.h"
#include "midi/ump/channelVoice2.h"
#include "mpeInterpreter.h"

namespace scope
{
namespace
{
constexpr int thirdDimensionController = 74;
constexpr int resetAllControllers      = 121;

/// The Control a Registered Controller is: Table 9's bipolar alternatives, or Pitch Bend Sensitivity (section 3.5).
MpeInterpreter::Control registeredControl (int bank, int index)
{
    using Control = MpeInterpreter::Control;
    if (bank == 0 && index == 0)
        return Control::pitchBendSensitivity;
    if (bank == 0x20 && index == 0x20)
        return Control::bipolarPressure;
    if (bank == 0x20 && index == 0x21)
        return Control::bipolarThirdDimension;
    return Control::none;
}

/// An unsigned bipolar value, centred at 0x80000000, as a share of the half it is in.
std::string bipolarPercent (uint32_t value)
{
    if (value == 0x80000000u)
        return "0%";
    const double offset = static_cast<double> (value) - 2147483648.0;
    const double percent = 100.0 * offset / (offset > 0 ? 2147483647.0 : 2147483648.0);
    return (offset > 0 ? "+" : "") + juce::String (percent, 1).toStdString () + "%";
}
} // namespace

std::optional<Interpretation> MpeInterpreter::interpret (const Packet& packet, const EnabledProfile& profile)
{
    const auto channel = channelOf (packet);
    if (!channel)
        return std::nullopt;

    const auto role    = *channel == profile.address ? Role::manager : Role::member;
    const auto midi1   = packet.messageType () == MessageTypes::midi1ChannelVoice;
    Control control    = Control::none;
    std::optional<uint32_t> value;
    // the status field is the same in both protocols
    switch (static_cast<int> (Midi2ChannelVoice { packet }.status ()))
    {
        // the profile does not define a response to these (sections 4.10 and 4.11)
        case UmpValues::ChannelVoice::polyPressure:
        case UmpValues::ChannelVoice::registeredPerNoteController:
        case UmpValues::ChannelVoice::assignablePerNoteController:
        case UmpValues::ChannelVoice::perNotePitchBend:
        case UmpValues::ChannelVoice::perNoteManagement: return std::nullopt;
        // the Manager Channel is not used for notes
        case UmpValues::ChannelVoice::noteOn:
        case UmpValues::ChannelVoice::noteOff:
            if (role == Role::manager)
                return std::nullopt;
            break;
        case UmpValues::ChannelVoice::pitchBend: control = Control::pitchBend; break;
        case UmpValues::ChannelVoice::channelPressure: control = Control::pressure; break;
        case UmpValues::ChannelVoice::controlChange:
        {
            const int number = midi1 ? static_cast<int> (Midi1ControlChange { packet }.controller ())
                                     : static_cast<int> (Midi2ControlChange { packet }.controller ());
            if (number == thirdDimensionController)
                control = Control::thirdDimension;
            // a Receiver does not respond to Reset All Controllers on a Member Channel (section 4.7)
            if (! midi1 || (number == resetAllControllers && role == Role::member))
                break;
            const auto data = static_cast<int> (Midi1ControlChange { packet }.value ());
            const auto change = selected[static_cast<size_t> (*channel)].controlChange (number, data);
            if (! change)
                break;
            control = registeredControl (change->bank, change->index);
            // a bipolar value waits for both halves; the sensitivity is in the first
            if (change->kind == RpnState::Kind::dataLsb
                || (change->kind == RpnState::Kind::dataMsb && control == Control::pitchBendSensitivity))
                value = change->value;
            break;
        }
        // the MIDI 1.0 Protocol has neither of these statuses
        case UmpValues::ChannelVoice::registeredController:
        {
            const Midi2Controller change { packet };
            control = registeredControl (change.bank (), change.controller ());
            value   = change.value ();
            break;
        }
        case UmpValues::ChannelVoice::relativeRegisteredController:
        {
            const Midi2RelativeController change { packet };
            control = registeredControl (change.bank (), change.controller ());
            break;
        }
        default: break;
    }

    Interpretation result;
    result.profile        = profile.id;
    result.classification = static_cast<uint8_t> (role);
    result.subclass       = static_cast<uint8_t> (control);
    if (control != Control::none && value)
    {
        result.classification |= valueKnown;
        result.value = *value;
    }
    return result;
}

std::string MpeInterpreter::describe (const Interpretation& interpretation) const
{
    const auto role    = static_cast<Role> (interpretation.classification & ~valueKnown);
    const auto manager = role == Role::manager;
    const auto known   = (interpretation.classification & valueKnown) != 0;
    std::string words  = manager ? "Manager" : "Member";
    const auto what    = [&] (const char* name)
    { words += std::string { manager ? ", zone-wide " : ", per-note " } + name; };
    const auto reading = [&] { return known ? " " + bipolarPercent (interpretation.value) : std::string {}; };
    switch (static_cast<Control> (interpretation.subclass))
    {
        case Control::none: break;
        case Control::pitchBend: what ("pitch bend"); break;
        case Control::pressure: what ("pressure"); break;
        case Control::thirdDimension: what ("third dimension"); break;
        case Control::bipolarPressure:
            what ("bipolar pressure");
            words += reading ();
            break;
        case Control::bipolarThirdDimension:
            what ("bipolar third dimension");
            words += reading ();
            break;
        case Control::pitchBendSensitivity:
            // set on the Manager Channel for every channel of the zone; a Member Channel's sets nothing for it
            words += manager ? ", zone-wide Pitch Bend Sensitivity" : ", Pitch Bend Sensitivity";
            // the top 7 bits are the hundred-cent units
            if (known)
                words += " " + std::to_string (interpretation.value >> 25) + " HCUs";
            break;
    }
    return words;
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_MpeInterpreter.inl"
#endif
