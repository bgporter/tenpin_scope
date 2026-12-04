/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to so, subject to the following conditions:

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

#include "endpointController.h"

#include "utility/logger.h"

namespace
{

bool matches (ump::BlockUiHint ui, ump::IOKind dir)
{
    if (ui == ump::BlockUiHint::bidirectional)
        return true;

    if (dir == ump::IOKind::src)
        return ui == ump::BlockUiHint::sender;

    return ui == ump::BlockUiHint::receiver;
}

bool matches (ump::BlockDirection bd, ump::IOKind dir)
{
    if (bd == ump::BlockDirection::bidirectional)
        return true;

    if (dir == ump::IOKind::src)
        return bd == ump::BlockDirection::sender;
    return bd == ump::BlockDirection::receiver;
}

bool hasFunctionBlockInDirection (const ump::Endpoint& e, ump::IOKind direction)
{
    const auto blocks = e.getBlocks ();

    return std::any_of (blocks.begin (), blocks.end (),
                        [&] (const ump::Block& x)
                        { return matches (x.getUiHint (), direction) || matches (x.getDirection (), direction); });
}
} // namespace

EndpointController::EndpointController (juce::ump::EndpointId id, const MidiProperties& mp, AppContext& ac,
                                        CaptureClock& theClock, std::function<void ()> flushReceived)
: endpointIndex { ac.capture->addEndpoint ({}) }
, midiProperties { mp }
, midiEndpointProperties { id }
, runtimeContext { ac }
, capture { ac.capture }
, clock { theClock }
, sendPath { capture->ingest, theClock, endpointIndex,
             { [this] (std::span<const scope::Packet> packets) { return sendToOutput (packets); },
               [this] { return midiProperties.pause.get () || midiEndpointProperties.pause.get (); },
               std::move (flushReceived), nullptr } }
{
    midiEndpointProperties.endpointIndex = endpointIndex;
    midiProperties.endpoints.append (&midiEndpointProperties);

    // Packets still waiting when the capture is cleared belong to the old capture: drop them.
    runtimeContext.clearEvents.onPropertyChange ([this] (const juce::Identifier&) { pending.clear (); });
}

EndpointController::~EndpointController ()
{
    if (input.isAlive ())
    {
        input.removeConsumer (*this);
    }
    input  = {};
    output = {};
}

void EndpointController::connectEndpoint (juce::ump::Session* session)
{
    if (!session->isAlive ())
    {
        ERROR_ ("Session is not alive");
        return;
    }

    auto endpoints              = juce::ump::Endpoints::getInstance ();
    auto endpointId             = midiEndpointProperties.endpointId.get ();
    auto endpoint               = endpoints->getEndpoint (endpointId);
    midiEndpointProperties.name = endpoint->getName ();
    capture->setEndpointName (endpointIndex, endpoint->getName ().toStdString ());

    // !!! NOTE: borrowed from the JUCE demo code. Doesn't make 100% sense for
    // us here; we will be doing CI ourselves, so what we really want to know is
    // whether the endpoint supports comms for that purpose, not the UI hint.
    if (hasFunctionBlockInDirection (*endpoint, ump::IOKind::src))
    {
        input = session->connectInput (endpointId, juce::ump::PacketProtocol::MIDI_2_0);
        if (input.isAlive ())
            input.addConsumer (*this);
    }

    if (hasFunctionBlockInDirection (*endpoint, ump::IOKind::dst))
        output = session->connectOutput (endpointId);

    midiEndpointProperties.isInputAlive  = input.isAlive ();
    midiEndpointProperties.isOutputAlive = output.isAlive ();

    INFO_ ({
        {   "msg",                                    "Connected endpoint"},
        {  "name",                      midiEndpointProperties.name.get ()},
        {    "id",          midiEndpointProperties.endpointIdString.get ()},
        { "input",  midiEndpointProperties.isInputAlive ? "alive" : "dead"},
        {"output", midiEndpointProperties.isOutputAlive ? "alive" : "dead"}
    });
}
void EndpointController::disconnected ()
{
    INFO_ ("Endpoint disconnected");
    input                                = {};
    output                               = {};
    midiEndpointProperties.isInputAlive  = false;
    midiEndpointProperties.isOutputAlive = false;
}

void EndpointController::consume (juce::ump::Iterator b, juce::ump::Iterator e, double time)
{
    int i { 0 };
    for (const auto& v : makeRange (b, e))
    {
        queuePacket (v, time);
        ++i;
    }
    DBG ("EndpointController::consume: " << i << " packets queued");
}

void EndpointController::queuePacket (const juce::ump::View& packet, double time)
{
    // MIDI thread: queue the words and arrival time only; timestamps are worked out in processPackets ().
    std::array<uint32_t, 4> words {};
    size_t size = 0;
    for (const auto& dw : packet)
        if (size < words.size ())
            words[size++] = dw;

    pending.push (words.data (), size, time);
}

bool EndpointController::sendToOutput (std::span<const scope::Packet> packets)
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

void EndpointController::processPackets ()
{
    jassert (juce::MessageManager::getInstance ()->isThisTheMessageThread ());

    if (processing)
        return;
    const juce::ScopedValueSetter<bool> guard { processing, true };

    const auto batchStartTime = juce::Time::getMillisecondCounterHiRes ();

    const auto taken        = pending.take ();
    const size_t eventCount = taken.size ();
    if (eventCount == 0)
        return;

    for (const auto& entry : taken)
    {
        if (midiProperties.pause.get () || midiEndpointProperties.pause.get ())
            continue;

        scope::Packet packet { entry.words.data (), entry.size };
        packet.timestamp     = clock.elapsed (entry.time);
        packet.endpointIndex = endpointIndex;
        capture->ingest.receive (packet);

        //        TRACE_ ({
        //            {        "msg",                       "MIDI message processed"},
        //            {       "time",                  juce::String::formatted ("%f",umpEvent.timestamp.get ()) },
        //            {"messageType",                    umpEvent.messageType.get () }, {       "name",
        //            midiEndpointProperties.name.get () }, {    "rxCount",   midiEndpointProperties.received.count.get
        //            ()                                             }, { "endpointId",
        //            midiEndpointProperties.endpointIdString.get () }
        //        });
    }

    const auto batchEndTime = juce::Time::getMillisecondCounterHiRes ();
    const auto totalTime    = batchEndTime - batchStartTime;
    const auto meanTime     = totalTime / static_cast<double> (eventCount);

    DEBUG_ ({
        {       "msg",                              "Batch processed"},
        {"eventCount",                               (int) eventCount},
        { "totalTime",             juce::String::formatted ("%.3f ms",totalTime) },
        {  "meanTime",             juce::String::formatted ("%.3f ms",                                             meanTime) },
        {      "name",             midiEndpointProperties.name.get ()   },
        {"endpointId", midiEndpointProperties.endpointIdString.get ()        }
    });
}

void EndpointController::updateCounts ()
{
    const auto counts              = capture->ingest.counts (endpointIndex);
    midiEndpointProperties.rxCount = static_cast<int> (counts.received);
    midiEndpointProperties.txCount = static_cast<int> (counts.transmitted);
}
