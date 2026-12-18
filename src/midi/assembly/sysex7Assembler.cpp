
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

#include "sysex7Assembler.h"

#include "midi/ump/sysex7.h"

namespace scope
{
void Sysex7Assembler::process (const Packet& packet, const EmitMessage& emit)
{
    if (packet.messageType () != MessageTypes::sysex7)
        return;

    const Sysex7 sysex { packet };
    const int group = sysex.group ();
    auto append     = [&sysex] (MessageInProgress& pm)
    {
        for (int i = 0; i < sysex.numBytes (); ++i)
            pm.bytes.push_back (static_cast<uint8_t> (sysex[i]));
    };

    switch (sysex.status ())
    {
        case SysexStatus::complete:
        case SysexStatus::start:
        {
            flushIncomplete (group, emit);
            auto& pm = inProgress[group];
            pm.begin (packet);
            append (pm);
            if (sysex.status () == SysexStatus::complete)
            {
                emit (pm.toMessage (MessageType::sysex7, group));
                inProgress.erase (group);
            }
            break;
        }
        case SysexStatus::continue_:
        case SysexStatus::end:
        {
            auto it = inProgress.find (group);
            if (it == inProgress.end ())
                return;
            it->second.add (packet);
            append (it->second);
            if (sysex.status () == SysexStatus::end)
            {
                emit (it->second.toMessage (MessageType::sysex7, group));
                inProgress.erase (it);
            }
            break;
        }
        case SysexStatus::mdsHeader:
        case SysexStatus::mdsPayload:
        default:
            break;
    }
}

void Sysex7Assembler::cutOff (const EmitMessage& emit)
{
    for (const auto& [group, pm] : inProgress)
        emit (pm.toMessage (MessageType::sysex7, group, true));
    inProgress.clear ();
}

void Sysex7Assembler::flushIncomplete (int group, const EmitMessage& emit)
{
    auto it = inProgress.find (group);
    if (it == inProgress.end ())
        return;
    emit (it->second.toMessage (MessageType::sysex7, group, true));
    inProgress.erase (it);
}
} // namespace scope

#if RUN_UNIT_TESTS
#include "midi/ump/channelVoice1.h"
#include "midi/ump/systemCommon.h"
#include "midi/ump/sysex7.h"
#include "test/test_Sysex7Assembler.inl"
#endif
