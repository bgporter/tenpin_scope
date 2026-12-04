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

#pragma once

#include <optional>
#include <vector>

#include <JuceHeader.h>

#include "midi/capture/captureLog.h"
#include "model/appContext.h"
#include "model/persistentContext.h"


/**
 * @brief Decides which records the filtered view shows.
 *
 * Packets and messages are filtered independently: packet type toggles never hide messages, and message type
 * toggles never hide packets. Every record also has to pass the direction, endpoint, group and channel filters;
 * a record that carries no group (or no channel) always passes that test. A MIDI-CI message's device ID counts
 * as its channel.
 *
 * The settings are read once by reload (), not on every record, so call it whenever they change.
 */
class EventFilter
{
public:
    EventFilter (AppContext& appContext);

    /// Re-reads the filter settings from the context.
    void reload ();

    /// Hides (or shows again) the records of one endpoint.
    void setEndpointHidden (int endpointIndex, bool hidden);

    /// True if any filter hides something: a type, direction, group or channel is off, or an endpoint is hidden.
    bool isNarrowed () const;

    /// Whether this packet record should be shown.
    bool filterPacket (const scope::Packet& packet) const;

    /// Whether this message record should be shown.
    bool filterMessage (const scope::Message& message) const;

    /// Whether the record should be shown: for use as a scope::FilteredView::Filter.
    bool accepts (const scope::CaptureLog& log, uint64_t sequence) const;

private:
    /// A plain copy of the filter settings, so filtering a record does not read the ValueTree.
    struct Settings
    {
        bool showUmpData { true };
        bool showUtility { true };
        bool showSystemCommonRealtime { true };
        bool showChannelVoice { true };
        bool showNoteOnOff { true };
        bool showControlChange { true };
        bool showProgramChange { true };
        bool showChannelPressure { true };
        bool showPitchBend { true };
        bool showPerNoteEvents { true };
        bool showSysex7 { true };
        bool showSysex8 { true };
        bool showSysex8Packets { true };
        bool showMixedData { true };
        bool showFlexData { true };
        bool showStreamData { true };
        bool showUndefined { true };

        bool showCombinedData { true };
        bool showSysex7Message { true };
        bool showSysex8Message { true };
        bool showMixedDataSetMessage { true };
        bool showFlexDataTextMessage { true };
        bool showStreamTextMessage { true };
        bool showMidiCI { true };
        bool showPeChunks { true };
        bool showPeMessages { true };

        bool showRx { true };
        bool showTx { true };
        int groupMask { allBits };
        int channelMask { allBits };
    };

    static constexpr int allBits { 0xFFFF };

    /// Direction, endpoint, group and channel tests shared by packets and messages.
    bool passesScope (const scope::RecordInfo& record, std::optional<int> group, std::optional<int> channel) const;

    bool filterPacketType (const scope::Packet& packet) const;
    bool filterChannelVoice (const scope::Packet& packet) const;
    bool filterData8 (const scope::Packet& packet) const;
    bool filterMessageType (const scope::Message& message) const;

    /// The zero-based group a packet carries, if its message type has one.
    static std::optional<int> packetGroup (const scope::Packet& packet);
    /// The zero-based channel a packet carries, if it has one.
    static std::optional<int> packetChannel (const scope::Packet& packet);
    /// The zero-based group a message carries, if it has one.
    static std::optional<int> messageGroup (const scope::Message& message);
    /// The zero-based channel a message carries, if it has one.
    static std::optional<int> messageChannel (const scope::Message& message);

private:
    EventViewContext context;
    Settings settings;
    /// Indexed by endpoint index; true if that endpoint is hidden.
    std::vector<bool> hiddenEndpoints;
};
