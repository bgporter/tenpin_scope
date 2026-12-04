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

#include "midi/ci/ciMessage.h"
#include "midi/ci/peMessage.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/flexData.h"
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

EventFilter::EventFilter (AppContext& appContext)
: context { PersistentContext { appContext } }
{
    reload ();
}

void EventFilter::reload ()
{
    auto& s = settings;

    s.showUmpData              = context.showUmpData;
    s.showUtility              = context.showUtility;
    s.showSystemCommonRealtime = context.showSystemCommonRealtime;
    s.showChannelVoice         = context.showChannelVoice;
    s.showNoteOnOff            = context.showNoteOnOff;
    s.showControlChange        = context.showControlChange;
    s.showProgramChange        = context.showProgramChange;
    s.showChannelPressure      = context.showChannelPressure;
    s.showPitchBend            = context.showPitchBend;
    s.showPerNoteEvents        = context.showPerNoteEvents;
    s.showSysex7               = context.showSysex7;
    s.showSysex8               = context.showSysex8;
    s.showSysex8Packets        = context.showSysex8Packets;
    s.showMixedData            = context.showMixedData;
    s.showFlexData             = context.showFlexData;
    s.showStreamData           = context.showStreamData;
    s.showUndefined            = context.showUndefined;

    s.showCombinedData        = context.showCombinedData;
    s.showSysex7Message       = context.showSysex7Message;
    s.showSysex8Message       = context.showSysex8Message;
    s.showMixedDataSetMessage = context.showMixedDataSetMessage;
    s.showFlexDataTextMessage = context.showFlexDataTextMessage;
    s.showStreamTextMessage   = context.showStreamTextMessage;
    s.showMidiCI              = context.showMidiCI;
    s.showPeChunks            = context.showPeChunks;
    s.showPeMessages          = context.showPeMessages;

    s.showRx      = context.showRx;
    s.showTx      = context.showTx;
    s.groupMask   = context.groupMask.get () & allBits;
    s.channelMask = context.channelMask.get () & allBits;
}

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
    const auto& s = settings;
    for (bool on : { s.showUmpData, s.showUtility, s.showSystemCommonRealtime, s.showChannelVoice, s.showNoteOnOff,
                     s.showControlChange, s.showProgramChange, s.showChannelPressure, s.showPitchBend,
                     s.showPerNoteEvents, s.showSysex7, s.showSysex8, s.showSysex8Packets, s.showMixedData,
                     s.showFlexData, s.showStreamData, s.showUndefined, s.showCombinedData, s.showSysex7Message,
                     s.showSysex8Message, s.showMixedDataSetMessage, s.showFlexDataTextMessage,
                     s.showStreamTextMessage, s.showMidiCI, s.showPeChunks, s.showPeMessages, s.showRx, s.showTx })
    {
        if (!on)
            return true;
    }
    if (s.groupMask != allBits || s.channelMask != allBits)
        return true;
    return std::find (hiddenEndpoints.begin (), hiddenEndpoints.end (), true) != hiddenEndpoints.end ();
}

bool EventFilter::accepts (const scope::CaptureLog& log, uint64_t sequence) const
{
    if (log.kind (sequence) == scope::RecordKind::packet)
        return filterPacket (log.packet (sequence));
    return filterMessage (log.message (sequence));
}

bool EventFilter::passesScope (const scope::RecordInfo& record, std::optional<int> group,
                               std::optional<int> channel) const
{
    if (!(record.direction == scope::Direction::rx ? settings.showRx : settings.showTx))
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

// ---------------------------------------------------------------------------------------------------------------
// packets

bool EventFilter::filterPacket (const scope::Packet& packet) const
{
    if (!settings.showUmpData)
        return false;
    if (!passesScope (packet, packetGroup (packet), packetChannel (packet)))
        return false;
    return filterPacketType (packet);
}

std::optional<int> EventFilter::packetGroup (const scope::Packet& packet)
{
    // utility and stream messages are the only groupless message types.
    const auto type = packet.messageType ();
    if (type == MessageTypes::utility || type == MessageTypes::stream)
        return std::nullopt;
    return packet.group ();
}

std::optional<int> EventFilter::packetChannel (const scope::Packet& packet)
{
    switch (packet.messageType ())
    {
        case MessageTypes::midi1ChannelVoice:
            [[fallthrough]];
        case MessageTypes::midi2ChannelVoice:
            // MIDI 1 and MIDI 2 channel voice share the channel field
            return scope::Midi2ChannelVoice { packet }.channel ();
        case MessageTypes::flexData:
        {
            const scope::FlexData flex { packet };
            if (flex.address () == FlexDataAddress::channel)
                return flex.channel ();
            return std::nullopt; // addressed to the whole group
        }
        default:
            return std::nullopt;
    }
}

bool EventFilter::filterPacketType (const scope::Packet& packet) const
{
    switch (packet.messageType ())
    {
        case MessageTypes::utility:
            return settings.showUtility;
        case MessageTypes::systemCommon:
            return settings.showSystemCommonRealtime;
        case MessageTypes::midi1ChannelVoice:
            [[fallthrough]];
        case MessageTypes::midi2ChannelVoice:
            return filterChannelVoice (packet);
        case MessageTypes::sysex7:
            return settings.showSysex7;
        case MessageTypes::sysex8:
            return filterData8 (packet);
        case MessageTypes::flexData:
            return settings.showFlexData;
        case MessageTypes::stream:
            return settings.showStreamData;
        case MessageTypes::reserved_6:
            [[fallthrough]];
        case MessageTypes::reserved_7:
            [[fallthrough]];
        case MessageTypes::reserved_8:
            [[fallthrough]];
        case MessageTypes::reserved_9:
            [[fallthrough]];
        case MessageTypes::reserved_a:
            [[fallthrough]];
        case MessageTypes::reserved_b:
            return settings.showUndefined;
        default:
            jassertfalse; // this should never happen, but if it does, we want to know about it.
            break;
    }
    return true;
}

bool EventFilter::filterChannelVoice (const scope::Packet& packet) const
{
    // exit early if we're not showing any channel voice events at all.
    if (!settings.showChannelVoice)
        return false;

    // MIDI 1 and MIDI 2 channel voice share the status field
    switch (scope::Midi2ChannelVoice { packet }.status ())
    {
        // NOTE ON / OFF
        case UmpValues::ChannelVoice::noteOff:
            [[fallthrough]];
        case UmpValues::ChannelVoice::noteOn:
            return settings.showNoteOnOff;

        // ALL THE PER-NOTE EVENTS
        case UmpValues::ChannelVoice::polyPressure:
            [[fallthrough]];
        case UmpValues::ChannelVoice::perNotePitchBend:
            [[fallthrough]];
        case UmpValues::ChannelVoice::perNoteManagement:
            [[fallthrough]];
        case UmpValues::ChannelVoice::registeredPerNoteController:
            [[fallthrough]];
        case UmpValues::ChannelVoice::assignablePerNoteController:
            return settings.showPerNoteEvents;

        // ALL THE CHANNEL CONTROLLER EVENTS
        case UmpValues::ChannelVoice::controlChange:
            [[fallthrough]];
        case UmpValues::ChannelVoice::registeredController:
            [[fallthrough]];
        case UmpValues::ChannelVoice::assignableController:
            [[fallthrough]];
        case UmpValues::ChannelVoice::relativeRegisteredController:
            [[fallthrough]];
        case UmpValues::ChannelVoice::relativeAssignableController:
            return settings.showControlChange;

        // PROGRAM CHANGE
        case UmpValues::ChannelVoice::programChange:
            return settings.showProgramChange;

        // CHANNEL PRESSURE
        case UmpValues::ChannelVoice::channelPressure:
            return settings.showChannelPressure;

        // PITCH BEND
        case UmpValues::ChannelVoice::pitchBend:
            return settings.showPitchBend;
        default:
            jassertfalse;
            return true;
    }
}

bool EventFilter::filterData8 (const scope::Packet& packet) const
{
    if (!settings.showSysex8)
        return false;

    switch (scope::Sysex8 { packet }.status ())
    {
        case SysexStatus::mdsHeader:
            [[fallthrough]];
        case SysexStatus::mdsPayload:
            return settings.showMixedData;
        default:
            return settings.showSysex8Packets;
    }
}

// ---------------------------------------------------------------------------------------------------------------
// messages

bool EventFilter::filterMessage (const scope::Message& message) const
{
    if (!settings.showCombinedData)
        return false;
    if (!passesScope (message, messageGroup (message), messageChannel (message)))
        return false;
    return filterMessageType (message);
}

std::optional<int> EventFilter::messageGroup (const scope::Message& message)
{
    if (message.type == scope::MessageType::streamText)
        return std::nullopt;
    return message.group;
}

std::optional<int> EventFilter::messageChannel (const scope::Message& message)
{
    switch (message.type)
    {
        case scope::MessageType::flexDataText:
        {
            const scope::TextMessage text { message };
            if (text.address () == static_cast<int> (FlexDataAddress::channel))
                return text.channel ();
            return std::nullopt;
        }
        case scope::MessageType::ci:
        {
            // device IDs 0-15 address a channel; 0x7E (group) and 0x7F (function block) do not.
            const auto deviceId = scope::CiMessage { message }.deviceId ();
            if (deviceId >= 0 && deviceId < 16)
                return deviceId;
            return std::nullopt;
        }
        case scope::MessageType::propertyExchange:
        {
            const auto deviceId = scope::PeMessage { message }.deviceId ();
            if (deviceId >= 0 && deviceId < 16)
                return deviceId;
            return std::nullopt;
        }
        default:
            return std::nullopt;
    }
}

bool EventFilter::filterMessageType (const scope::Message& message) const
{
    switch (message.type)
    {
        case scope::MessageType::sysex7:
            return settings.showSysex7Message;
        case scope::MessageType::sysex8:
            return settings.showSysex8Message;
        case scope::MessageType::mixedDataSet:
            return settings.showMixedDataSetMessage;
        case scope::MessageType::flexDataText:
            return settings.showFlexDataTextMessage;
        case scope::MessageType::streamText:
            return settings.showStreamTextMessage;
        case scope::MessageType::ci:
            if (!settings.showMidiCI)
                return false;
            if (isPropertyExchange (scope::CiMessage { message }.ciType ()))
                return settings.showPeChunks;
            return true;
        case scope::MessageType::propertyExchange:
            return settings.showMidiCI && settings.showPeMessages;
    }
    return true;
}

#if RUN_UNIT_TESTS
#include "test/test_EventFilter.inl"
#endif
