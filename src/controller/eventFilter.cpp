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

#include "eventFilter.h"

#include "midi/address.h"
#include "midi/ci/ciMessage.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/sysex8.h"

namespace
{
bool hasBit (int mask, int bit)
{
    return bit >= 0 && bit < 16 && ((mask >> bit) & 1) != 0;
}

bool isPropertyExchange (int ciType)
{
    return ciType >= 0x30 && ciType <= 0x3F;
}
} // namespace

void EventFilter::setEndpointHidden (int endpointIndex, bool hidden)
{
    if (endpointIndex < 0)
        return;
    const auto index = static_cast<size_t> (endpointIndex);
    if (index >= hiddenEndpoints.size ())
        hiddenEndpoints.resize (index + 1, false);
    hiddenEndpoints[index] = hidden;
}

bool EventFilter::isNarrowed () const
{
    return settings.isNarrowed ()
           || std::find (hiddenEndpoints.begin (), hiddenEndpoints.end (), true) != hiddenEndpoints.end ();
}

bool EventFilter::accepts (const scope::CaptureLog& log, uint64_t sequence) const
{
    if (log.kind (sequence) == scope::RecordKind::packet)
        return filterPacket (log.packet (sequence));
    return filterMessage (log.message (sequence));
}

bool EventFilter::filterPacket (const scope::Packet& packet) const
{
    return passes (toggleFor (packet), packet, scope::groupOf (packet), scope::channelOf (packet));
}

bool EventFilter::filterMessage (const scope::Message& message) const
{
    return passes (toggleFor (message), message, scope::groupOf (message), scope::channelOf (message));
}

bool EventFilter::passes (Toggle toggle, const scope::RecordInfo& record, std::optional<int> group,
                          std::optional<int> channel) const
{
    if (!settings.isEffectivelyOn (toggle))
        return false;

    if (!settings.isEffectivelyOn (record.direction == scope::Direction::rx ? Toggle::rx : Toggle::tx))
        return false;

    if (record.endpointIndex >= 0 && static_cast<size_t> (record.endpointIndex) < hiddenEndpoints.size ()
        && hiddenEndpoints[static_cast<size_t> (record.endpointIndex)])
        return false;

    if (group && !hasBit (settings.groupMask, *group))
        return false;

    if (channel && !hasBit (settings.channelMask, *channel))
        return false;

    return true;
}

Toggle EventFilter::toggleFor (const scope::Packet& packet)
{
    switch (packet.messageType ())
    {
        case MessageTypes::utility:
            return Toggle::utility;
        case MessageTypes::systemCommon:
            return Toggle::systemCommonRealtime;
        case MessageTypes::midi1ChannelVoice:
            [[fallthrough]];
        case MessageTypes::midi2ChannelVoice:
            return channelVoiceToggle (packet);
        case MessageTypes::sysex7:
            return Toggle::sysex7;
        case MessageTypes::sysex8:
            switch (scope::Sysex8 { packet }.status ())
            {
                case SysexStatus::mdsHeader:
                    [[fallthrough]];
                case SysexStatus::mdsPayload:
                    return Toggle::mixedData;
                default:
                    return Toggle::sysex8Packets;
            }
        case MessageTypes::flexData:
            return Toggle::flexData;
        case MessageTypes::stream:
            return Toggle::streamData;
        default:
            // every reserved message type
            return Toggle::undefined;
    }
}

Toggle EventFilter::channelVoiceToggle (const scope::Packet& packet)
{
    // MIDI 1 and MIDI 2 channel voice share the status field
    switch (scope::Midi2ChannelVoice { packet }.status ())
    {
        case UmpValues::ChannelVoice::noteOff:
            [[fallthrough]];
        case UmpValues::ChannelVoice::noteOn:
            return Toggle::noteOnOff;

        case UmpValues::ChannelVoice::polyPressure:
            [[fallthrough]];
        case UmpValues::ChannelVoice::perNotePitchBend:
            [[fallthrough]];
        case UmpValues::ChannelVoice::perNoteManagement:
            [[fallthrough]];
        case UmpValues::ChannelVoice::registeredPerNoteController:
            [[fallthrough]];
        case UmpValues::ChannelVoice::assignablePerNoteController:
            return Toggle::perNote;

        case UmpValues::ChannelVoice::controlChange:
            [[fallthrough]];
        case UmpValues::ChannelVoice::registeredController:
            [[fallthrough]];
        case UmpValues::ChannelVoice::assignableController:
            [[fallthrough]];
        case UmpValues::ChannelVoice::relativeRegisteredController:
            [[fallthrough]];
        case UmpValues::ChannelVoice::relativeAssignableController:
            return Toggle::controlChange;

        case UmpValues::ChannelVoice::programChange:
            return Toggle::programChange;
        case UmpValues::ChannelVoice::channelPressure:
            return Toggle::channelPressure;
        case UmpValues::ChannelVoice::pitchBend:
            return Toggle::pitchBend;
        default:
            // the unassigned status (0x7)
            return Toggle::undefined;
    }
}

Toggle EventFilter::toggleFor (const scope::Message& message)
{
    switch (message.type)
    {
        case scope::MessageType::sysex7:
            return Toggle::sysex7Message;
        case scope::MessageType::sysex8:
            return Toggle::sysex8Message;
        case scope::MessageType::mixedDataSet:
            return Toggle::mixedDataSetMessage;
        case scope::MessageType::flexDataText:
            return Toggle::flexDataTextMessage;
        case scope::MessageType::streamText:
            return Toggle::streamTextMessage;
        case scope::MessageType::ci:
            return isPropertyExchange (scope::CiMessage { message }.ciType ()) ? Toggle::peChunks : Toggle::midiCi;
        case scope::MessageType::propertyExchange:
            return Toggle::peMessages;
    }
    // every type has a case above; a new one is still a message, so it answers to the Messages switch
    return Toggle::messages;
}

#if RUN_UNIT_TESTS
#include "test/test_EventFilter.inl"
#endif
