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

#include "midi/capture/captureLog.h"
#include "model/filterToggles.h"


/**
 * @brief Decides which records the filtered view shows.
 *
 * Each record answers to one toggle, the most specific one for its type (see toggleFor ()); it is shown when that
 * toggle and its ancestors are on, its direction is on, its endpoint is not hidden, and it passes the group and
 * channel masks. A record that carries no group (or no channel) always passes that test. Packet toggles sit under
 * Packets and message toggles under Messages, so packets and messages are filtered independently.
 *
 * The filter holds a copy of the settings; call setSettings () whenever they change.
 */
class EventFilter
{
public:
    EventFilter () = default;

    /// Replaces the toggle and mask settings.
    void setSettings (const FilterSettings& newSettings) { settings = newSettings; }

    /// Hides (or shows again) the records of one endpoint.
    void setEndpointHidden (int endpointIndex, bool hidden);

    /// True if any filter hides something: a type, direction, group or channel is off, or an endpoint is hidden.
    bool isNarrowed () const;

    /// The most specific toggle that decides whether this packet is shown.
    static Toggle toggleFor (const scope::Packet& packet);

    /// The most specific toggle that decides whether this message is shown.
    static Toggle toggleFor (const scope::Message& message);

    /// Whether this packet record should be shown.
    bool filterPacket (const scope::Packet& packet) const;

    /// Whether this message record should be shown.
    bool filterMessage (const scope::Message& message) const;

    /// Whether the record should be shown: for use as a scope::FilteredView::Filter.
    bool accepts (const scope::CaptureLog& log, uint64_t sequence) const;

private:
    /// The tests every record passes, whatever its type: its toggle, direction, endpoint, group and channel.
    bool passes (Toggle toggle, const scope::RecordInfo& record, std::optional<int> group,
                 std::optional<int> channel) const;

    static Toggle channelVoiceToggle (const scope::Packet& packet);

    FilterSettings settings;
    /// Indexed by endpoint index; true if that endpoint is hidden.
    std::vector<bool> hiddenEndpoints;
};
