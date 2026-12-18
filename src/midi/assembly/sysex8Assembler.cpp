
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

#include "sysex8Assembler.h"

#include <algorithm>

#include "midi/ump/sysex8.h"

namespace scope
{
void Sysex8Assembler::process (const Packet& packet, const EmitMessage& emit)
{
    if (packet.messageType () != MessageTypes::sysex8)
        return;

    const Sysex8 sysex { packet };
    const auto status = static_cast<int> (sysex.status ());
    if (status > static_cast<int> (SysexStatus::end))
        return; // Mixed Data Set

    const Key key { sysex.group (), sysex.streamId () };
    auto toMessage = [&key] (const MessageInProgress& pm, bool incomplete)
    { return pm.toMessage (MessageType::sysex8, key.first, incomplete); };
    auto append = [&sysex] (MessageInProgress& pm)
    {
        // numBytes counts the stream ID; an End packet with no data uses 1 (valid) or 15 (unknown)
        const int n = std::clamp (sysex.numBytes () - 1, 0, Sysex8::maxDataBytes);
        for (int i = 0; i < n; ++i)
            pm.bytes.push_back (static_cast<uint8_t> (sysex[i]));
    };

    if (status == static_cast<int> (SysexStatus::complete) || status == static_cast<int> (SysexStatus::start))
    {
        if (auto it = inProgress.find (key); it != inProgress.end ())
        {
            emit (toMessage (it->second, true));
            inProgress.erase (it);
        }
        auto& pm = inProgress[key];
        pm.begin (packet);
        pm.meta[0] = static_cast<uint32_t> (key.second);
        append (pm);
        if (status == static_cast<int> (SysexStatus::complete))
        {
            emit (toMessage (pm, false));
            inProgress.erase (key);
        }
        return;
    }

    auto it = inProgress.find (key);
    if (it == inProgress.end ())
        return;
    it->second.add (packet);
    if (! (status == static_cast<int> (SysexStatus::end) && sysex.numBytes () == static_cast<int> (Sysex8EndType::unknown)))
        append (it->second);
    if (status == static_cast<int> (SysexStatus::end))
    {
        emit (toMessage (it->second, false));
        inProgress.erase (it);
    }
}

void Sysex8Assembler::cutOff (const EmitMessage& emit)
{
    for (const auto& [key, pm] : inProgress)
        emit (pm.toMessage (MessageType::sysex8, key.first, true));
    inProgress.clear ();
}
} // namespace scope

#if RUN_UNIT_TESTS
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex8.h"
#include "test/test_Sysex8Assembler.inl"
#endif
