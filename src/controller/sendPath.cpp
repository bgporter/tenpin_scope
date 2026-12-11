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

#include "sendPath.h"

#include <optional>
#include <vector>

#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex7.h"
#include "midi/ump/sysex8.h"
#include "utility/logger.h"

namespace
{

/// The packets a message is split into, or nothing if it cannot be sent.
std::optional<std::vector<scope::Packet>> split (const scope::Message& message)
{
    using namespace scope;
    const MidiGroup group { message.group + 1 };
    const auto toPackets = [] (const auto& typed)
    { return std::vector<Packet> (typed.begin (), typed.end ()); };

    switch (message.type)
    {
        case MessageType::sysex7:
        case MessageType::ci: return toPackets (makeSysex7Packets (group, message.payload));

        case MessageType::sysex8:
            return toPackets (makeSysex8Packets (group, Sysex8Message { message }.streamId (), message.payload));

        case MessageType::mixedDataSet:
        {
            const MixedDataSetMessage mds { message };
            return makeMixedDataSetPackets (group, mds.mdsId (), mds.manufacturerId (), mds.deviceId (),
                                            mds.subId1 (), mds.subId2 (), message.payload);
        }

        case MessageType::flexDataText:
        {
            // the builder addresses the whole group; a text message may address one channel
            const TextMessage text { message };
            auto packets = makeFlexDataTextPackets (group, static_cast<FlexDataStatusBank> (text.statusBank ()),
                                                    text.status (), text.text ());
            for (auto& p : packets)
            {
                p.address (static_cast<FlexDataAddress> (text.address ()));
                p.channel (text.channel ());
            }
            return toPackets (packets);
        }

        case MessageType::streamText:
        {
            const TextMessage text { message };
            return toPackets (makeStreamTextPackets (text.status (), text.functionBlockNumber (), text.text ()));
        }

        case MessageType::propertyExchange: break; // sent in chunks by send (const PeMessage&, int)
    }
    return std::nullopt;
}

} // namespace

SendPath::SendPath (scope::Ingest& theIngest, CaptureClock& theClock, int theEndpointIndex, Hooks theHooks)
: ingest { theIngest }
, clock { theClock }
, endpointIndex { theEndpointIndex }
, hooks { std::move (theHooks) }
{
}

bool SendPath::send (const scope::Message& message)
{
    return sendMessage (message, false);
}

bool SendPath::sendClosing (const scope::Message& message)
{
    return sendMessage (message, true);
}

bool SendPath::sendMessage (const scope::Message& message, bool closing)
{
    // deliberately broken traffic is a raw send of exactly the packets wanted
    jassert (!message.incomplete);
    if (message.incomplete)
        return false;

    const auto packets = split (message);
    if (!packets)
        return false;
    return sendAndRecord (*packets, &message, closing);
}

bool SendPath::send (std::span<const scope::Packet> packets)
{
    return sendAndRecord (packets, nullptr);
}

bool SendPath::send (const scope::PeMessage& message, int maxChunkBytes)
{
    jassert (!message.incomplete);
    if (message.incomplete || message.type != scope::MessageType::propertyExchange)
        return false;

    const MidiGroup group { message.group + 1 };
    const auto chunks = scope::splitPeChunks (message, maxChunkBytes);
    std::vector<std::vector<scope::Packet>> chunkPackets;
    std::vector<scope::Packet> all;
    for (const auto& chunk : chunks)
    {
        const auto typed = scope::makeSysex7Packets (group, chunk);
        auto& packets    = chunkPackets.emplace_back (typed.begin (), typed.end ());
        all.insert (all.end (), packets.begin (), packets.end ());
    }

    const auto outcome = output (all);
    if (!outcome.recordAt)
        return outcome.sent;
    const auto time = *outcome.recordAt;

    // the recorded PE message says how many chunks it went out in
    const auto payload = scope::PeMessage::makePayload (message.headerData (), message.propertyData (),
                                                        static_cast<int> (chunks.size ()));
    scope::PeMessage whole { message.group, message.address (), payload };
    whole.timestamp     = time;
    whole.endpointIndex = endpointIndex;

    std::vector<std::vector<scope::Packet>> stamped;
    stamped.reserve (chunks.size ()); // parts view these vectors, so they must not move
    std::vector<scope::Ingest::SentPart> parts;
    for (size_t i = 0; i < chunks.size (); ++i)
    {
        scope::Message ci { scope::MessageType::ci, message.group, chunks[i] };
        ci.timestamp     = time;
        ci.endpointIndex = endpointIndex;
        parts.push_back ({ ci, stamped.emplace_back (stamp (chunkPackets[i], time)) });
    }
    ingest.transmit (whole, parts);
    return true;
}

SendPath::Outcome SendPath::output (std::span<const scope::Packet> packets, bool closing)
{
    jassert (juce::MessageManager::getInstance ()->isThisTheMessageThread ());

    // keep the capture log in arrival order: what was received before this send is recorded first
    if (hooks.flushReceived)
        hooks.flushReceived ();
    // timed before it goes out, so nothing recorded after it can carry an earlier time
    const auto now = hooks.now ? hooks.now () : juce::Time::getMillisecondCounterHiRes () * 0.001;

    if (!hooks.output (packets))
    {
        WARN_ ({
            {     "msg", "Send failed: the output did not take the packets"},
            {"endpoint",                                      endpointIndex},
            { "packets",                         (int) packets.size ()}
        });
        return {};
    }

    if (!closing && hooks.isPaused && hooks.isPaused ())
        return { true, std::nullopt };
    return { true, clock.elapsed (now) };
}

std::vector<scope::Packet> SendPath::stamp (std::span<const scope::Packet> packets, double time) const
{
    std::vector<scope::Packet> records (packets.begin (), packets.end ());
    for (auto& p : records)
    {
        p.timestamp     = time;
        p.endpointIndex = endpointIndex;
    }
    return records;
}

bool SendPath::sendAndRecord (std::span<const scope::Packet> packets, const scope::Message* message, bool closing)
{
    const auto outcome = output (packets, closing);
    if (!outcome.recordAt)
        return outcome.sent;

    const auto time    = *outcome.recordAt;
    const auto records = stamp (packets, time);
    if (message != nullptr)
    {
        scope::Message m { *message };
        m.timestamp     = time;
        m.endpointIndex = endpointIndex;
        ingest.transmit (m, records);
    }
    else
    {
        for (const auto& p : records)
            ingest.transmit (p);
    }
    return true;
}

#if RUN_UNIT_TESTS
#include "midi/ci/management.h"
#include "midi/ci/propertyExchange.h"
#include "test/test_SendPath.inl"
#endif
