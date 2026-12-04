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

#include "midi/ump/channelVoice2.h"

EventFilter::EventFilter (AppContext& appContext)
: context { PersistentContext { appContext } }
{
}

bool EventFilter::filterPacket (const scope::Packet& packet)
{
    // early exit cases:
    // 1. Are we showing events from this endpoint?
    // 2. Are we filtering on group or channel?

    // !!! implement this based on the filter settings in the context.
    switch (packet.messageType ())
    {
        case MessageTypes::utility:
            return filterUtility (packet);
        case MessageTypes::systemCommon:
            return filterSystemCommon (packet);
        case MessageTypes::midi1ChannelVoice:
            [[fallthrough]];
        case MessageTypes::midi2ChannelVoice:
            return filterChannelVoice (packet);
        case MessageTypes::sysex7:
            return filterData7 (packet);
        case MessageTypes::sysex8:
            return filterData8 (packet);
        case MessageTypes::flexData:
            return filterFlexData (packet);
        case MessageTypes::stream:
            return filterStream (packet);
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
            return filterUndefined (packet);
        default:
            jassertfalse; // this should never happen, but if it does, we want to know about it.
            break;
    }
    return true;
}

bool EventFilter::filterMessage (const scope::Message& /*message*/)
{
    return true;
}

bool EventFilter::accepts (const scope::CaptureLog& log, uint64_t sequence)
{
    if (log.kind (sequence) == scope::RecordKind::packet)
        return filterPacket (log.packet (sequence));
    return filterMessage (log.message (sequence));
}

bool EventFilter::filterUtility (const scope::Packet& packet)
{
    return context.showUtility;
}

bool EventFilter::filterSystemCommon (const scope::Packet& packet)
{
    return context.showSystemCommonRealtime;
}

bool EventFilter::filterChannelVoice (const scope::Packet& packet)
{
    // exit early if we're not showing any channel voice events at all.
    if (!context.showChannelVoice)
        return false;

    // MIDI 1 and MIDI 2 channel voice share the status field
    switch (scope::Midi2ChannelVoice { packet }.status ())
    {
        // NOTE ON / OFF
        case UmpValues::ChannelVoice::noteOff:
            [[fallthrough]];
        case UmpValues::ChannelVoice::noteOn:
            return context.showNoteOnOff;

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
            return context.showPerNoteEvents;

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
            return context.showControlChange;

        // PROGRAM CHANGE
        case UmpValues::ChannelVoice::programChange:
            return context.showProgramChange;

        // CHANNEL PRESSURE
        case UmpValues::ChannelVoice::channelPressure:
            return context.showChannelPressure;

        // PITCH BEND
        case UmpValues::ChannelVoice::pitchBend:
            return context.showPitchBend;
        default:
            jassertfalse;
            return true;
    }
}

bool EventFilter::filterData7 (const scope::Packet& packet)
{
    return context.showSysex7;
}

bool EventFilter::filterData8 (const scope::Packet& packet)
{
    return context.showSysex8Packets;
}

bool EventFilter::filterFlexData (const scope::Packet& packet)
{
    return context.showFlexData;
}

bool EventFilter::filterStream (const scope::Packet& packet)
{
    return context.showStreamData;
}

bool EventFilter::filterUndefined (const scope::Packet& packet)
{
    return context.showUndefined;
}

#if RUN_UNIT_TESTS
#include "test/test_EventFilter.inl"
#endif
