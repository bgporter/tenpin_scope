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

#include "deviceInfoUpdater.h"

#include <algorithm>

namespace
{
using Result = Handler::Result;

/// Packs bytes, first byte most significant.
int pack (std::initializer_list<int> bytes)
{
    int value = 0;
    for (const auto b : bytes)
        value = (value << 8) | (b & 0xFF);
    return value;
}

/// What the Stream packets tell us.
class PacketUpdater : public scope::PacketHandler
{
public:
    explicit PacketUpdater (DeviceInfo theInfo)
    : info { theInfo }
    {
    }

protected:
    Result onEndpointInfoNotification (const scope::EndpointInfoNotification& n) override
    {
        info.hasEndpointInfo     = true;
        info.umpVersionMajor     = n.umpVersionMajor ();
        info.umpVersionMinor     = n.umpVersionMinor ();
        info.staticFunctionBlocks = n.staticFunctionBlocks ();
        info.numFunctionBlocks   = n.numFunctionBlocks ();
        info.midi1Protocol       = n.midi1Protocol ();
        info.midi2Protocol       = n.midi2Protocol ();
        info.rxJrTimestamp       = n.rxJrTimestamp ();
        info.txJrTimestamp       = n.txJrTimestamp ();
        info.gotReply ();
        return Result::ok;
    }

    Result onDeviceIdentityNotification (const scope::DeviceIdentityNotification& n) override
    {
        info.hasDeviceIdentity = true;
        info.manufacturerId    = pack ({ n.mfrId1 (), n.mfrId2 (), n.mfrId3 () });
        info.deviceFamily      = n.deviceFamily ();
        info.modelNumber       = n.modelNumber ();
        info.softwareRevision  = pack ({ n.swRev1 (), n.swRev2 (), n.swRev3 (), n.swRev4 () });
        info.gotReply ();
        return Result::ok;
    }

    Result onFunctionBlockInfoNotification (const scope::FunctionBlockInfoNotification& n) override
    {
        auto block              = info.functionBlock (n.functionBlockNumber ());
        block.hasInfo           = true;
        block.active            = n.active ();
        block.direction         = n.direction ();
        block.midi1             = n.midi1 ();
        block.firstGroup        = n.firstGroup ();
        block.numGroups         = n.numGroups ();
        block.maxSysex8Streams  = n.maxSysex8Streams ();
        block.midiCiVersion     = n.midiCiVersion ();
        info.gotReply ();
        return Result::ok;
    }

private:
    DeviceInfo info;
};

/// What the Stream text messages (names and the product instance ID) tell us.
class MessageUpdater : public scope::MessageHandler
{
public:
    explicit MessageUpdater (DeviceInfo theInfo)
    : info { theInfo }
    {
    }

protected:
    Result onStreamTextMessage (const scope::TextMessage& m) override
    {
        const auto text = juce::String::fromUTF8 (m.text ().data (), static_cast<int> (m.text ().size ()));
        switch (m.status ())
        {
            case StreamStatus::endpointNameNotification: info.name = text; break;
            case StreamStatus::productInstanceId: info.productInstanceId = text; break;
            case StreamStatus::functionBlockNameNotification:
                info.functionBlock (m.functionBlockNumber ()).name = text;
                break;
            default: return Result::notHandled;
        }
        info.gotReply ();
        return Result::ok;
    }

private:
    DeviceInfo info;
};

/// What MIDI-CI Discovery Replies tell us about a function block.
class CiUpdater : public scope::CiHandler
{
public:
    explicit CiUpdater (DeviceInfo theInfo)
    : info { theInfo }
    {
    }

protected:
    Result onCiDiscoveryReply (const scope::CiDiscoveryReply& reply) override
    {
        // A reply is addressed to whoever asked, which is not necessarily us, and still tells us about the block.
        // The block is the one that has the group the reply came on.
        auto block = info.functionBlockForGroup (reply.group);
        if (!block)
            return Result::notHandled;
        block->hasCiReply   = true;
        block->ciAwaiting   = false;
        block->ciMuid       = reply.sourceMuid ();
        block->ciFormat     = reply.messageFormat ();
        block->ciCategories = reply.ciCategories ();
        block->ciMaxSysex   = reply.maxSysexSize ();
        info.gotReply ();
        return Result::ok;
    }

private:
    DeviceInfo info;
};
} // namespace

DeviceInfoUpdater::DeviceInfoUpdater (DeviceInfo theInfo, int theEndpointIndex)
: info { theInfo }
, endpointIndex { theEndpointIndex }
, dispatcher { std::make_unique<PacketUpdater> (theInfo), std::make_unique<MessageUpdater> (theInfo), std::make_unique<CiUpdater> (theInfo) }
{
}

void DeviceInfoUpdater::update (const scope::CaptureLog& log)
{
    next = std::max (next, log.firstSequence ());
    for (; next < log.endSequence (); ++next)
    {
        if (log.kind (next) == scope::RecordKind::packet)
            apply (log.packet (next));
        else
            apply (log.message (next));
    }
}

bool DeviceInfoUpdater::apply (const scope::Packet& packet)
{
    if (packet.endpointIndex != endpointIndex || packet.direction != scope::Direction::rx)
        return false;
    return dispatcher.dispatch (packet) == Handler::Result::ok;
}

bool DeviceInfoUpdater::apply (const scope::Message& message)
{
    if (message.endpointIndex != endpointIndex || message.direction != scope::Direction::rx)
        return false;
    return dispatcher.dispatch (message) == Handler::Result::ok;
}

#if RUN_UNIT_TESTS
#include "model/midiEndpointProperties.h"
#include "test/test_DeviceInfoUpdater.inl"
#endif
