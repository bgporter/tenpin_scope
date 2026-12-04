
/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to so, subject to the following conditions:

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

#include "bitField.h"
#include "model/event.h"
#include "utility/variantConverters.h"
#include "midi/umpConstants.h"

namespace juce
{
template <> struct VariantConverter<SysexStatus>
{
    static SysexStatus fromVar (const juce::var& v)
    {
        return static_cast<SysexStatus> (std::clamp (static_cast<int> (v), 0, 3));
    }
    static juce::var toVar (SysexStatus val) { return static_cast<int> (val); }
};

template <> struct VariantConverter<MtcMessageType>
{
    static MtcMessageType fromVar (const juce::var& v)
    {
        return static_cast<MtcMessageType> (std::clamp (static_cast<int> (v), 0, 7));
    }
    static juce::var toVar (MtcMessageType val) { return static_cast<int> (val); }
};
} // namespace juce

struct UmpEvent : public Event
{
    static const inline juce::Identifier type { "UmpEvent" };
    UmpEvent (const juce::ump::View& view, double timestamp, int endpointIndex)
    : Event { type.toString () }
    {
        // is this too clever?
        switch (view.size ())
        {
            // we use the 'Pythonic' setattr style to create and populate 1 to 4
            // data words at construction time.
            case 4:
                setattr<uint32_t> (UmpWords::data3Id, view[3]);
                [[fallthrough]];
            case 3:
                setattr<uint32_t> (UmpWords::data2Id, view[2]);
                [[fallthrough]];
            case 2:
                setattr<uint32_t> (UmpWords::data1Id, view[1]);
                [[fallthrough]];
            default:
                setattr<uint32_t> (UmpWords::data0Id, view[0]);
                break;
        }
        this->timestamp     = timestamp;
        this->endpointIndex = endpointIndex;
    }

    UmpEvent (const uint32_t* data, size_t size, double timestamp, int endpointIndex)
    : Event { type.toString () }
    {
        // Constructor taking raw packet data directly (for thread-safe queueing)
        switch (size)
        {
            case 4:
                setattr<uint32_t> (UmpWords::data3Id, data[3]);
                [[fallthrough]];
            case 3:
                setattr<uint32_t> (UmpWords::data2Id, data[2]);
                [[fallthrough]];
            case 2:
                setattr<uint32_t> (UmpWords::data1Id, data[1]);
                [[fallthrough]];
            default:
                setattr<uint32_t> (UmpWords::data0Id, data[0]);
                break;
        }
        this->timestamp     = timestamp;
        this->endpointIndex = endpointIndex;
    }

    UmpEvent ()
    : Event { type.toString () }
    {
    }

    UmpEvent (juce::ValueTree valueTree)
    : Event { type.toString (), valueTree }
    {
        if (valueTree.getType () != type)
        {
            DBG ("Expected " << type.toString () << " got " << valueTree.getType ().toString ());
            jassertfalse;
        }
    }

    MAKE_VALUE_MEMBER (juce::String, eventName, "UMP Event");

    MAKE_BITFIELD (int, messageType, 0, 4, 28);

    MAKE_BITFIELD (int, group, 0, 4, 24);
    MAKE_BITFIELD (int, channel, 0, 4, 16);

    MAKE_COMPUTED_VALUE_MEMBER (
        int, userGroup, [this] () -> int { return group.get () + 1; }, [this] (const int& val) { group = val - 1; });

    MAKE_COMPUTED_VALUE_MEMBER (
        int, userChannel, [this] () -> int { return channel.get () + 1; },
        [this] (const int& val) { channel = val - 1; });

    // we'll also create and populate 1 to 4 data words at construction time.
};
