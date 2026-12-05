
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

#include "ingest.h"

#include "midi/ci/ciParser.h"

namespace scope
{

void Ingest::receive (const Packet& packet)
{
    Packet p { packet };
    p.direction = Direction::rx;
    p.sequence  = log.append (p);
    count (p.endpointIndex, Direction::rx);

    auto& a         = assemblers[p.endpointIndex];
    const auto emit = [this] (const Message& m) { record (m); };
    switch (p.messageType ())
    {
        case MessageTypes::sysex7: a.sysex7.process (p, emit); break;
        case MessageTypes::sysex8:
            a.sysex8.process (p, emit);
            a.mixedDataSet.process (p, emit);
            break;
        case MessageTypes::flexData:
        case MessageTypes::stream: a.text.process (p, emit); break;
        default: break;
    }
}

void Ingest::record (const Message& message)
{
    count (message.endpointIndex, message.direction);
    auto ci = classifyCi (message);
    if (!ci)
    {
        log.append (message);
        return;
    }
    log.append (*ci);
    assemblers[message.endpointIndex].propertyExchange.process (*ci,
                                                               [this] (const Message& pe)
                                                               {
                                                                   log.append (pe);
                                                                   count (pe.endpointIndex, pe.direction);
                                                               });
}

void Ingest::transmit (const Message& message, std::span<const Packet> packets)
{
    Message m { message };
    m.direction   = Direction::tx;
    m.firstPacket = log.endSequence () + 1;
    m.packetCount = static_cast<uint32_t> (packets.size ());
    if (auto ci = classifyCi (m))
        m = *ci;
    log.append (m);
    count (m.endpointIndex, Direction::tx);
    for (const auto& p : packets)
        transmit (p);
}

void Ingest::transmit (const Message& message, std::span<const SentPart> parts)
{
    // after this message's own record come, per part, its CI record and then its packets
    size_t records = 0;
    for (const auto& part : parts)
        records += 1 + part.packets.size ();

    Message m { message };
    m.direction   = Direction::tx;
    const auto at = log.endSequence ();
    const bool hasPackets = !parts.empty () && !parts.front ().packets.empty ();
    m.firstPacket = hasPackets ? at + 2 : 0;
    m.packetCount = hasPackets ? static_cast<uint32_t> (records - 1) : 0;
    log.append (m);
    count (m.endpointIndex, Direction::tx);
    for (const auto& part : parts)
        transmit (part.message, part.packets);
}

void Ingest::transmit (const Packet& packet)
{
    Packet p { packet };
    p.direction = Direction::tx;
    log.append (p);
    count (p.endpointIndex, Direction::tx);
}

void Ingest::clear ()
{
    log.clear ();
    assemblers.clear ();
    endpointCounts.clear ();
}

Ingest::Counts Ingest::counts (int endpointIndex) const
{
    const auto it = endpointCounts.find (endpointIndex);
    return it == endpointCounts.end () ? Counts {} : it->second;
}

void Ingest::count (int endpointIndex, Direction direction)
{
    auto& c = endpointCounts[endpointIndex];
    if (direction == Direction::rx)
        ++c.received;
    else
        ++c.transmitted;
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "midi/ci/management.h"
#include "midi/ci/propertyExchange.h"
#include "midi/ump/sysex7.h"
#include "test/test_Ingest.inl"
#endif
