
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

#include <algorithm>

#include "midi/packet.h"
#include "midi/midiTypes.h"

namespace scope
{

/// UMP message type 0x1: system common and system real time messages.
struct SystemCommon : public Packet
{
    explicit SystemCommon (const Packet& p)
    : Packet (p)
    {
    }

    SystemCommon (MidiGroup theGroup, int theStatus)
    {
        messageType (MessageTypes::systemCommon);
        userGroup (theGroup);
        status (theStatus);
    }

    SCOPE_FIELD (int, status, 0, 8, 16)
};

struct MidiTimeCode : public SystemCommon
{
    explicit MidiTimeCode (const Packet& p)
    : SystemCommon (p)
    {
    }
    MidiTimeCode (MidiGroup theGroup, MtcMessageType theType, int theData)
    : SystemCommon (theGroup, UmpValues::SystemCommon::midiTimeCode)
    {
        mtcType (theType);
        mtcData (std::clamp (theData, 0, 15));
    }

    SCOPE_FIELD (MtcMessageType, mtcType, 0, 3, 12)
    SCOPE_FIELD (int, mtcData, 0, 4, 8)
};

struct SongPositionPointer : public SystemCommon
{
    explicit SongPositionPointer (const Packet& p)
    : SystemCommon (p)
    {
    }
    SongPositionPointer (MidiGroup theGroup, MidiWord thePosition)
    : SystemCommon (theGroup, UmpValues::SystemCommon::songPositionPointer)
    {
        value (thePosition);
    }

    SCOPE_FIELD (int, lsb, 0, 7, 8)
    SCOPE_FIELD (int, msb, 0, 7, 0)

    /// The 14-bit song position, in MIDI beats.
    int value () const { return (msb () << 7) | lsb (); }
    void value (MidiWord w)
    {
        lsb (w.getLsb ());
        msb (w.getMsb ());
    }
};

struct SongSelect : public SystemCommon
{
    explicit SongSelect (const Packet& p)
    : SystemCommon (p)
    {
    }
    SongSelect (MidiGroup theGroup, MidiByte theSong)
    : SystemCommon (theGroup, UmpValues::SystemCommon::songSelect)
    {
        song (theSong);
    }

    SCOPE_FIELD (int, song, 0, 7, 8)
};

/// System messages with no data bytes; the status alone identifies them.
template <int statusValue> struct SystemCommonNoData : public SystemCommon
{
    explicit SystemCommonNoData (const Packet& p)
    : SystemCommon (p)
    {
    }
    explicit SystemCommonNoData (MidiGroup theGroup)
    : SystemCommon (theGroup, statusValue)
    {
    }
};

using TuneRequest   = SystemCommonNoData<UmpValues::SystemCommon::tuneRequest>;
using TimingClock   = SystemCommonNoData<UmpValues::SystemCommon::timingClock>;
using Start         = SystemCommonNoData<UmpValues::SystemCommon::start>;
using Continue      = SystemCommonNoData<UmpValues::SystemCommon::continue_>;
using Stop          = SystemCommonNoData<UmpValues::SystemCommon::stop>;
using ActiveSensing = SystemCommonNoData<UmpValues::SystemCommon::activeSensing>;
using SystemReset   = SystemCommonNoData<UmpValues::SystemCommon::systemReset>;

} // namespace scope
