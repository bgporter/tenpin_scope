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

#include <JuceHeader.h>

#include "midi/capture/captureLog.h"
#include "model/appContext.h"
#include "model/persistentContext.h"


class EventFilter
{
public:
    EventFilter (AppContext& appContext);

    /**
     * @brief Decide whether this packet should be displayed in the event
     * list view, based on the filter settings in the current context.
     *
     * @param packet
     * @return bool
     */
    bool filterPacket (const scope::Packet& packet);

    /**
     * @brief Decide whether this message should be displayed.
     * Returns true unconditionally for now; provides a hook for future filtering.
     */
    bool filterMessage (const scope::Message& message);

    /// Whether the record should be shown: for use as a scope::FilteredView::Filter.
    bool accepts (const scope::CaptureLog& log, uint64_t sequence);

private:
    bool filterUtility (const scope::Packet& packet);
    bool filterSystemCommon (const scope::Packet& packet);
    bool filterChannelVoice (const scope::Packet& packet);
    bool filterData7 (const scope::Packet& packet);
    bool filterData8 (const scope::Packet& packet);
    bool filterFlexData (const scope::Packet& packet);
    bool filterStream (const scope::Packet& packet);
    bool filterUndefined (const scope::Packet& packet);

private:
    EventViewContext context;
};
