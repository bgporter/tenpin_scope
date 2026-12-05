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

#include "address.h"

#include "midi/ci/ciMessage.h"
#include "midi/ci/peMessage.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/flexData.h"

namespace
{
/// Device IDs 0-15 address a channel; 0x7E (group) and 0x7F (function block) do not.
std::optional<int> deviceIdChannel (int deviceId)
{
    if (deviceId >= 0 && deviceId < 16)
        return deviceId;
    return std::nullopt;
}
} // namespace

namespace scope
{

std::optional<int> groupOf (const Packet& packet)
{
    const auto type = packet.messageType ();
    if (type == MessageTypes::utility || type == MessageTypes::stream)
        return std::nullopt;
    return packet.group ();
}

std::optional<int> channelOf (const Packet& packet)
{
    switch (packet.messageType ())
    {
        case MessageTypes::midi1ChannelVoice:
            [[fallthrough]];
        case MessageTypes::midi2ChannelVoice:
            // MIDI 1 and MIDI 2 channel voice share the channel field
            return Midi2ChannelVoice { packet }.channel ();
        case MessageTypes::flexData:
        {
            const FlexData flex { packet };
            if (flex.address () == FlexDataAddress::channel)
                return flex.channel ();
            return std::nullopt; // addressed to the whole group
        }
        default:
            return std::nullopt;
    }
}

std::optional<int> groupOf (const Message& message)
{
    if (message.type == MessageType::streamText)
        return std::nullopt;
    return message.group;
}

std::optional<int> channelOf (const Message& message)
{
    switch (message.type)
    {
        case MessageType::flexDataText:
        {
            const TextMessage text { message };
            if (text.address () == static_cast<int> (FlexDataAddress::channel))
                return text.channel ();
            return std::nullopt;
        }
        case MessageType::ci:
            return deviceIdChannel (CiMessage { message }.deviceId ());
        case MessageType::propertyExchange:
            return deviceIdChannel (PeMessage { message }.deviceId ());
        default:
            return std::nullopt;
    }
}

Address addressOf (const Packet& packet)
{
    return { groupOf (packet), channelOf (packet) };
}

Address addressOf (const Message& message)
{
    return { groupOf (message), channelOf (message) };
}

} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_Address.inl"
#endif
