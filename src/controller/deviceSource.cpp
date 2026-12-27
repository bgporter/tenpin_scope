// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "deviceSource.h"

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

/// False if there is no endpoint.
bool hasFunctionBlockInDirection (const std::optional<ump::Endpoint>& e, ump::IOKind direction)
{
    if (!e)
        return false;
    const auto blocks = e->getBlocks ();

    return std::any_of (blocks.begin (), blocks.end (),
                        [&] (const ump::Block& x)
                        { return matches (x.getUiHint (), direction) || matches (x.getDirection (), direction); });
}
} // namespace

DeviceSource::Change DeviceSource::changeFor (Held held, bool needed)
{
    if (!needed)
        return held == Held::none ? Change::leave : Change::close;
    return held == Held::alive ? Change::leave : Change::open;
}

DeviceSource::DeviceSource (juce::ump::EndpointId id, bool areTwoPorts)
{
    setPorts (id, areTwoPorts);
}

void DeviceSource::setPorts (juce::ump::EndpointId id, bool areTwoPorts)
{
    endpointId = id;
    twoPorts   = areTwoPorts;
    updateTransport ();
}

juce::ump::EndpointId DeviceSource::listedId (juce::ump::IOKind direction) const
{
    return twoPorts ? juce::ump::EndpointId::make (direction, endpointId.get (direction)) : endpointId;
}

DeviceSource::~DeviceSource ()
{
    disconnect ();
}

void DeviceSource::updateTransport ()
{
    for (const auto direction : juce::ump::ioKinds)
        if (const auto info = juce::ump::Endpoints::getInstance ()->getStaticDeviceInfo (listedId (direction)))
            byteStream = info->getTransport () == juce::ump::Transport::bytestream;
}

void DeviceSource::closeInput ()
{
    if (input.isAlive ())
        input.removeConsumer (*this);
    input = {};
}

std::optional<DeviceSource::Connection> DeviceSource::connect (juce::ump::Session& session,
                                                               const std::function<void ()>& betweenInputs)
{
    const auto sender   = juce::ump::Endpoints::getInstance ()->getEndpoint (listedId (ump::IOKind::src));
    const auto receiver = juce::ump::Endpoints::getInstance ()->getEndpoint (listedId (ump::IOKind::dst));
    if (!sender && !receiver)
        return std::nullopt;

    if (!session.isAlive ())
    {
        ERROR_ ("Session is not alive");
        return std::nullopt;
    }

    Connection connection;
    updateTransport ();

    // only what has to change is touched: what arrives while an input is closed and opened again is lost
    const auto heldAs = [] (bool opened, bool alive)
    { return !opened ? Held::none : alive ? Held::alive : Held::dead; };

    // !!! NOTE: borrowed from the JUCE demo code. Doesn't make 100% sense for
    // us here; we will be doing CI ourselves, so what we really want to know is
    // whether the endpoint supports comms for that purpose, not the UI hint.
    const auto inputChange = changeFor (heldAs (inputOpened, input.isAlive ()),
                                        hasFunctionBlockInDirection (sender, ump::IOKind::src));
    if (inputChange != Change::leave)
    {
        const bool hadInput = inputOpened;
        closeInput ();
        if (betweenInputs)
            betweenInputs ();
        if (inputChange == Change::open)
        {
            input = session.connectInput (listedId (ump::IOKind::src), juce::ump::PacketProtocol::MIDI_2_0);
            if (input.isAlive ())
                input.addConsumer (*this);
        }
        inputOpened        = input.isAlive ();
        connection.changed = hadInput || inputOpened;
    }

    const auto outputChange = changeFor (heldAs (outputOpened, output.isAlive ()),
                                         hasFunctionBlockInDirection (receiver, ump::IOKind::dst));
    if (outputChange != Change::leave)
    {
        const bool hadOutput = outputOpened;
        output               = {};
        if (outputChange == Change::open)
            output = session.connectOutput (listedId (ump::IOKind::dst));
        outputOpened       = output.isAlive ();
        connection.changed = connection.changed || hadOutput || outputOpened;
    }

    connection.inputAlive  = input.isAlive ();
    connection.outputAlive = output.isAlive ();
    return connection;
}

void DeviceSource::disconnect ()
{
    closeInput ();
    output = {};
}

void DeviceSource::consume (juce::ump::Iterator b, juce::ump::Iterator e, double time)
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

void DeviceSource::poll (const Receive& receive)
{
    for (const auto& entry : pending.take ())
        receive (scope::Packet { entry.words.data (), entry.size }, entry.time);
}

bool DeviceSource::send (std::span<const scope::Packet> packets)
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

#if RUN_UNIT_TESTS
#include "test/test_DeviceSource.inl"
#endif
