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


#include "appEndpointSource.h"

#include "model/appEndpointSettings.h"
#include "utility/logger.h"

namespace
{
juce::ump::DeviceInfo deviceInfoOf (const scope::CiDeviceIdentity& identity)
{
    const auto b = [] (int v) { return static_cast<std::byte> (v & 0x7F); };
    juce::ump::DeviceInfo info {};
    info.manufacturer = { b (identity.manufacturer[0]), b (identity.manufacturer[1]), b (identity.manufacturer[2]) };
    info.family       = { b (identity.family), b (identity.family >> 7) };
    info.modelNumber  = { b (identity.model), b (identity.model >> 7) };
    info.revision     = { b (identity.revision[0]), b (identity.revision[1]), b (identity.revision[2]), b (identity.revision[3]) };
    return info;
}

/// The one block: bidirectional, sender and receiver, groups 1 to 16, not MIDI 1.0, no SysEx8 streams, named after
/// the endpoint. JUCE's Block carries no MIDI-CI version; the app's StreamResponder reports 0x02 itself.
juce::ump::Block theBlock (const juce::String& endpointName)
{
    return juce::ump::Block {}
        .withName (appEndpoint::blockName (endpointName))
        .withEnabled (true)
        .withDirection (juce::ump::BlockDirection::bidirectional)
        .withUiHint (juce::ump::BlockUiHint::bidirectional)
        .withMIDI1ProxyKind (juce::ump::BlockMIDI1ProxyKind::inapplicable)
        .withFirstGroup (0)
        .withNumGroups (16)
        .withMaxSysex8Streams (0);
}
} // namespace

AppEndpointSource::AppEndpointSource (juce::ump::Session& theSession)
: session { theSession }
{
}

AppEndpointSource::~AppEndpointSource ()
{
    unpublish ();
}

juce::ump::EndpointId AppEndpointSource::getEndpointId () const
{
    return endpoint.isAlive () ? endpoint.getId () : juce::ump::EndpointId {};
}

PublishReason AppEndpointSource::availability () const
{
    auto* endpoints = juce::ump::Endpoints::getInstance ();
    if (endpoints != nullptr && endpoints->isVirtualMidiUmpServiceActive ())
        return PublishReason::available;
#if JUCE_MAC
    if (juce::SystemStats::getOperatingSystemType () < juce::SystemStats::MacOS_15)
        return PublishReason::needsNewerMacOs;
    return PublishReason::serviceNotRunning;
#elif JUCE_WINDOWS
    return PublishReason::needsWindowsMidiServices;
#elif JUCE_ANDROID
    return PublishReason::serviceNotRunning;
#else
    return PublishReason::notSupported;
#endif
}

bool AppEndpointSource::publish (const StreamDescription& description)
{
    unpublish ();
    const std::array blocks { theBlock (description.name) };
    endpoint = session.createVirtualEndpoint (description.name, deviceInfoOf (description.identity),
                                              description.productInstanceId, juce::ump::PacketProtocol::MIDI_2_0,
                                              blocks, juce::ump::BlocksAreStatic::yes);
    if (!endpoint.isAlive ())
    {
        WARN_ ("Couldn't create the app's virtual endpoint");
        return false;
    }
    const auto id = endpoint.getId ();
    input         = session.connectInput (id, juce::ump::PacketProtocol::MIDI_2_0);
    if (input.isAlive ())
        input.addConsumer (*this);
    output = session.connectOutput (id);
    INFO_ ({
        {   "msg", "Published the app's endpoint"},
        {  "name",                  description.name},
        {   "pid",     description.productInstanceId},
        { "input",  input.isAlive () ? "alive" : "dead"},
        {"output", output.isAlive () ? "alive" : "dead"}
    });
    return true;
}

void AppEndpointSource::unpublish ()
{
    if (input.isAlive ())
        input.removeConsumer (*this);
    input    = {};
    output   = {};
    endpoint = {};
}

bool AppEndpointSource::claimSavedProductInstanceId ()
{
    // tried each time, not only at launch: once the instance holding it quits, the next to publish takes it
    if (!holdsSavedId)
        holdsSavedId = savedIdLock.enter (0);
    return holdsSavedId;
}

bool AppEndpointSource::isTaken (const scope::CiDeviceIdentity& identity, const juce::String& productInstanceId) const
{
    auto* endpoints = juce::ump::Endpoints::getInstance ();
    if (endpoints == nullptr)
        return false;
    const auto ours = getEndpointId ();
    const auto info = deviceInfoOf (identity);
    for (const auto& id : endpoints->getEndpoints ())
    {
        if (id == ours)
            continue;
        if (const auto other = endpoints->getEndpoint (id))
            if (other->getDeviceInfo () == info && other->getProductInstanceId () == productInstanceId)
                return true;
    }
    return false;
}

bool AppEndpointSource::isOwn (juce::ump::EndpointId endpointId) const
{
    if (!endpoint.isAlive ())
        return false;
    const auto ours     = endpoint.getId ();
    const auto sameHalf = [] (const juce::String& listed, const juce::String& own)
    { return listed.isNotEmpty () && (listed == own || "VIRTUAL" + listed == own); };
    return endpointId == ours || sameHalf (endpointId.get (juce::ump::IOKind::src), ours.get (juce::ump::IOKind::src))
           || sameHalf (endpointId.get (juce::ump::IOKind::dst), ours.get (juce::ump::IOKind::dst));
}

void AppEndpointSource::consume (juce::ump::Iterator b, juce::ump::Iterator e, double time)
{
    // MIDI thread: queue the words and arrival time only; the Endpoint times and records them on the message thread.
    for (const auto& packet : makeRange (b, e))
    {
        std::array<uint32_t, 4> words {};
        size_t size = 0;
        for (const auto& word : packet)
            if (size < words.size ())
                words[size++] = word;
        pending.push (words.data (), size, time);
    }
}

void AppEndpointSource::poll (const Receive& receive)
{
    for (const auto& entry : pending.take ())
        receive (scope::Packet { entry.words.data (), entry.size }, entry.time);
}

bool AppEndpointSource::send (std::span<const scope::Packet> packets)
{
    if (!output.isAlive ())
        return false;
    std::vector<uint32_t> words;
    for (const auto& p : packets)
        words.insert (words.end (), p.words ().begin (), p.words ().begin () + p.size ());
    const juce::ump::Iterator begin { words.data (), words.size () };
    const juce::ump::Iterator end { words.data () + words.size (), 0 };
    return output.send (begin, end);
}
