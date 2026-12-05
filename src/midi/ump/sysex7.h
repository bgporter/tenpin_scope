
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
#include <span>
#include <vector>

#include "midi/packet.h"
#include "midi/midiTypes.h"

namespace scope
{

/// UMP message type 0x3: one packet of a 7-bit system exclusive message (up to 6 data bytes).
struct Sysex7 : public Packet
{
    static constexpr int maxDataBytes = 6;

    explicit Sysex7 (const Packet& p)
    : Packet (p)
    {
    }

    /// Takes up to 6 bytes; each is masked to 7 bits.
    Sysex7 (MidiGroup theGroup, SysexStatus theStatus, std::span<const uint8_t> bytes)
    {
        messageType (MessageTypes::sysex7);
        userGroup (theGroup);
        status (theStatus);
        const auto n = std::min<int> (static_cast<int> (bytes.size ()), maxDataBytes);
        for (int i = 0; i < n; ++i)
            byte (2 + i, bytes[static_cast<size_t> (i)] & 0x7F);
        numBytes (n);
    }

    /// Takes the data bytes individually; \c theNumBytes says how many of them are valid.
    Sysex7 (MidiGroup theGroup, SysexStatus theStatus, int theNumBytes, MidiByte b0 = 0, MidiByte b1 = 0,
            MidiByte b2 = 0, MidiByte b3 = 0, MidiByte b4 = 0, MidiByte b5 = 0)
    : Sysex7 (theGroup, theStatus, std::span<const uint8_t> {})
    {
        const MidiByte bytes[] { b0, b1, b2, b3, b4, b5 };
        for (int i = 0; i < maxDataBytes; ++i)
            setDataByte (i, bytes[i]);
        numBytes (std::clamp (theNumBytes, 0, maxDataBytes));
    }

    SCOPE_FIELD (SysexStatus, status, 0, 4, 20)
    SCOPE_FIELD (int, numBytes, 0, 4, 16)

    /// Data byte \c index (0-5).
    int operator[] (int index) const { return byte (2 + index) & 0x7F; }
    void setDataByte (int index, int value) { byte (2 + index, static_cast<uint8_t> (value & 0x7F)); }
};

/// Splits a sysex payload (without F0/F7) into Complete, or Start / Continue... / End packets.
inline std::vector<Sysex7> makeSysex7Packets (MidiGroup group, std::span<const uint8_t> data)
{
    std::vector<Sysex7> packets;
    if (data.size () <= Sysex7::maxDataBytes)
    {
        packets.emplace_back (group, SysexStatus::complete, data);
        return packets;
    }
    packets.emplace_back (group, SysexStatus::start, data.first (Sysex7::maxDataBytes));
    data = data.subspan (Sysex7::maxDataBytes);
    while (data.size () > Sysex7::maxDataBytes)
    {
        packets.emplace_back (group, SysexStatus::continue_, data.first (Sysex7::maxDataBytes));
        data = data.subspan (Sysex7::maxDataBytes);
    }
    packets.emplace_back (group, SysexStatus::end, data);
    return packets;
}

} // namespace scope
