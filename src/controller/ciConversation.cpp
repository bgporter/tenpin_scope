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


#include "ciConversation.h"

#include <array>
#include <set>

#include "midi/ci/management.h"

#include "midi/ump/stream.h"

CiConversation::CiConversation (DeviceInfo theInfo, int receivingEndpoint, bool theAnswersStream,
                                Outbound theOutbound)
: info { theInfo }
, answersStream { theAnswersStream }
, outbound { std::move (theOutbound) }
, updater { theInfo, receivingEndpoint }
, initiator { theInfo }
{
    // Refresh: asked again now
    info.refresh.onPropertyChange ([this] (const juce::Identifier&) { refresh (); });
}

void CiConversation::tick (const scope::CaptureLog& log, double now)
{
    updater.update (log);
    rememberMuids ();
    if (canSend ())
    {
        // a view wants the device's info: asked once per connection
        if (info.wanted.get () && !info.queried.get () && !askRefused)
            askRefused = !ask ();
        // the replies wait until the device can be sent to and has been asked
        if (info.queried.get ())
            sendAll (initiator.due (now, updater.takeSubscriptionReplies ()), Path::open);
    }
    // a request nothing answers turns into a timed-out one in the model, which tells whoever is showing it
    info.recordTimeouts (now);
}

bool CiConversation::refresh ()
{
    // the replies would be dropped while recording is paused, and the info would never fill in
    if (!canSend ())
        return false;
    askRefused = !ask ();
    return !askRefused;
}

bool CiConversation::ask ()
{
    // every block (0xFF), asking for both its info and its name
    const std::array<scope::Packet, 2> inquiries { scope::EndpointDiscovery (1, 1, true, true, true, true, true),
                                                   scope::FunctionBlockDiscovery (0xFF, true, true) };
    if (!answersStream)
    {
        // A MIDI 1.0 pair. Make up the one block it has, for MIDI-CI to be tried on. It is also asked as a UMP
        // Endpoint would be, in case it is one: a MIDI 2.0 endpoint another process published is listed to us as two
        // one-way halves (macOS), and only its answers tell it apart. Its Stream answers replace the made-up block.
        info.forgetWhatWeKnow ();
        auto block       = info.functionBlock (0);
        block.hasInfo    = true;
        block.active     = true;
        block.direction  = FunctionBlockInfo::directionBidirectional;
        block.midi1      = FunctionBlockInfo::midi1Unrestricted;
        block.firstGroup = 0;
        block.numGroups  = 1;
        block.ciAssumed  = true;
        info.markQueried ();
        if (canSend () && outbound.packets)
            outbound.packets (inquiries);
        return true;
    }

    if (!canSend () || !outbound.packets || !outbound.packets (inquiries))
        return false;
    // start from nothing: a block that has gone away, or a changed name, must not survive the new answer
    info.forgetWhatWeKnow ();
    info.markQueried ();
    return true;
}

void CiConversation::pause ()
{
    // what the device sends while paused is dropped unheard: its subscriptions are ended for the pause
    sendAll (initiator.endSubscriptions (true), Path::closing);
}

void CiConversation::resume (double now)
{
    info.resumeSubscriptions (now);
    askRefused = false;
}

void CiConversation::reconnect ()
{
    info.markReconnected ();
    // they answer messages from before
    updater.takeSubscriptionReplies ();
    askRefused = false;
}

void CiConversation::close ()
{
    sendAll (initiator.endSubscriptions (false), Path::closing);
}

void CiConversation::leave ()
{
    std::set<int> groups;
    for (auto& block : info.functionBlocks ())
        if (block.claimsCi ())
            groups.insert (block.firstGroup.get ());
    if (groups.empty ())
        groups.insert (0);
    const auto self = appDescription ();
    const auto bytes = scope::CiInvalidateMuid::make (self.format, appMuid (), appMuid ());
    for (int group : groups)
        if (outbound.closing)
            outbound.closing (scope::Message { scope::MessageType::ci, group, bytes });
}

void CiConversation::muidChanged ()
{
    info.forgetCiTransactions ();
    // they answer messages to the MUID that is gone
    updater.takeSubscriptionReplies ();
}

std::vector<CiConversation::Groups> CiConversation::deviceLeft (int muid)
{
    rememberMuids ();
    std::vector<Groups> left;
    std::erase_if (heardMuids,
                   [&] (const auto& heard)
                   {
                       if (heard.second.muid != muid)
                           return false;
                       left.push_back (heard.second.groups);
                       return true;
                   });
    info.leaveCi (muid);
    return left;
}

std::optional<CiConversation::Groups> CiConversation::deviceDiscovered (const scope::CiDiscoveryInquiry& discovery)
{
    rememberMuids ();
    std::optional<Groups> changed;
    if (const auto heard = heardMuids.find (discovery.group);
        heard != heardMuids.end () && heard->second.muid != discovery.sourceMuid ())
    {
        changed            = heard->second.groups;
        heard->second.muid = discovery.sourceMuid ();
    }
    info.deviceDiscovered (discovery.group, discovery.sourceMuid (), discovery.messageFormat (),
                           discovery.ciCategories (), discovery.maxSysexSize ());
    return changed;
}

void CiConversation::rememberMuids ()
{
    for (auto& block : info.functionBlocks ())
        if (block.hasCiReply.get ())
            heardMuids[block.firstGroup.get ()] = {
                block.ciMuid.get (), { block.firstGroup.get (), std::max (1, block.numGroups.get ()) }
            };
}

void CiConversation::sendAll (std::vector<CiOutgoing> messages, Path path)
{
    // every request is marked before any message goes out, so whatever runs as they go finds them asked
    for (auto& outgoing : messages)
    {
        bool sent = false;
        if (outgoing.chunked)
        {
            // a subscription end, the only message sent as the path closes, is never chunked
            jassert (path == Path::open);
            const scope::PeMessage message { outgoing.group, outgoing.chunked->address, outgoing.bytes };
            sent = canSend () && outbound.chunked && outbound.chunked (message, outgoing.chunked->maxChunkBytes);
        }
        else
        {
            const scope::Message message { scope::MessageType::ci, outgoing.group, outgoing.bytes };
            if (path == Path::closing)
                sent = outbound.closing && outbound.closing (message);
            else
                sent = canSend () && outbound.message && outbound.message (message);
        }
        if (!sent && outgoing.notSent)
            outgoing.notSent ();
        else if (sent && outgoing.wentOut)
            outgoing.wentOut ();
    }
}

#if RUN_UNIT_TESTS
#include "controller/ciResponder.h"
#include "controller/sendPath.h"
#include "controller/streamResponder.h"
#if JUCE_DEBUG
#include "controller/syntheticDeviceSource.h"
#endif
#include "midi/assembly/sysex7Assembler.h"
#include "midi/capture/ingest.h"
#include "midi/ci/discovery.h"
#include "midi/ci/peHeader.h"
#include "midi/ci/peSet.h"
#include "midi/ci/profile.h"
#include "midi/ci/propertyExchange.h"
#include "midi/ump/sysex7.h"
#include "model/midiEndpointProperties.h"
#include "model/requestStatus.h"

#include "test/test_CiConversation.inl"
#include "test/test_CiConversationWire.inl"
#endif
