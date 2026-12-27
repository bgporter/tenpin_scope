// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "endpointPairing.h"

#include <algorithm>
#include <limits>

namespace endpointPairing
{

namespace
{
using IOKind = juce::ump::IOKind;

/// One direction only: a MIDI 1.0 port.
bool isHalf (const juce::ump::EndpointId& id)
{
    return id.src.isNotEmpty () != id.dst.isNotEmpty ();
}

/// Both directions.
bool isWhole (const juce::ump::EndpointId& id)
{
    return id.src.isNotEmpty () && id.dst.isNotEmpty ();
}

/// The direction a half goes.
IOKind directionOf (const juce::ump::EndpointId& half)
{
    return half.src.isNotEmpty () ? IOKind::src : IOKind::dst;
}

/// A number as macOS gives a MIDI object for its unique ID: 32 bits, signed, written the one way JUCE writes it.
bool isUniqueId (const juce::String& text)
{
    const auto value = text.getLargeIntValue ();
    return text == juce::String (value) && value >= std::numeric_limits<juce::int32>::min ()
           && value <= std::numeric_limits<juce::int32>::max ();
}

/**
 * The unique ID of the device a port is on, or empty if its ID doesn't say. On macOS JUCE writes a port's ID as
 * "<device> <port>", but leaves the device out of some (getEndpointInfo () in juce_CoreMidi_mac.mm). JUCE promises
 * nothing about the format, so only this function reads it, and anything else is a port with no device ID.
 */
juce::String deviceIdOf (const juce::String& portId)
{
    const auto device = portId.upToFirstOccurrenceOf (" ", false, false);
    const auto port   = portId.fromFirstOccurrenceOf (" ", false, false);
    return isUniqueId (device) && isUniqueId (port) ? device : juce::String {};
}

/// The words both names start with; empty if there are none.
juce::String sharedWords (const juce::String& a, const juce::String& b)
{
    const auto aWords = juce::StringArray::fromTokens (a, " ", {});
    const auto bWords = juce::StringArray::fromTokens (b, " ", {});
    int shared        = 0;
    while (shared < std::min (aWords.size (), bWords.size ()) && aWords[shared] == bWords[shared])
        ++shared;
    return aWords.joinIntoString (" ", 0, shared).trim ();
}

/// One MIDI 1.0 port to be matched.
struct Port
{
    juce::String name;
    juce::String deviceId;
    IOKind direction { IOKind::src };
    /// It is already part of an endpoint with the other direction: it only counts as one of its device's ports.
    bool taken { false };
};

Port makePort (const juce::String& name, const juce::ump::EndpointId& id, IOKind direction, bool taken)
{
    return { name, deviceIdOf (id.get (direction)), direction, taken };
}

struct Match
{
    DeviceKind kind { DeviceKind::midi1Unpaired };
    /// The position of the other port when paired, otherwise -1.
    int partner { -1 };
};

/// What each port pairs with, in the same order: by device ID where that is enough, then by name.
std::vector<Match> matchPorts (std::vector<Port> ports)
{
    const int count = static_cast<int> (ports.size ());
    std::vector<Match> matches (ports.size ());

    /// The ports in one direction that satisfy a condition.
    const auto find = [&] (IOKind direction, auto&& condition)
    {
        std::vector<int> found;
        for (int i = 0; i < count; ++i)
            if (ports[(size_t) i].direction == direction && condition (ports[(size_t) i]))
                found.push_back (i);
        return found;
    };
    const auto pairUp = [&] (int in, int out)
    {
        for (const auto [port, partner] : { std::pair { in, out }, std::pair { out, in } })
        {
            matches[(size_t) port]     = { DeviceKind::midi1Paired, partner };
            ports[(size_t) port].taken = true;
        }
    };

    // A device's only In and only Out go together, whatever they are called. With two names, the words they share begin
    // with the device's name, and a port whose name begins so too may be on the device, though its ID doesn't say.
    const auto mayHaveMore = [&] (const Port& in, const Port& out)
    {
        if (in.name == out.name)
            return false;
        const auto shared = sharedWords (in.name, out.name);
        return shared.isNotEmpty ()
               && std::any_of (ports.begin (), ports.end (), [&] (const Port& p)
                               { return p.deviceId.isEmpty () && sharedWords (p.name, shared) == shared; });
    };
    for (int in = 0; in < count; ++in)
    {
        const auto device = ports[(size_t) in].deviceId;
        if (device.isEmpty () || ports[(size_t) in].direction != IOKind::src)
            continue;
        const auto onDevice = [&] (const Port& p) { return p.deviceId == device; };
        const auto outs     = find (IOKind::dst, onDevice);
        if (find (IOKind::src, onDevice).size () == 1 && outs.size () == 1 && !ports[(size_t) in].taken
            && !ports[(size_t) outs.front ()].taken && !mayHaveMore (ports[(size_t) in], ports[(size_t) outs.front ()]))
            pairUp (in, outs.front ());
    }

    // then by name: within each device first, then where a port doesn't say which device it is on
    const auto onSameDevice = [] (const Port& a, const Port& b)
    { return a.deviceId.isNotEmpty () && a.deviceId == b.deviceId; };
    const auto maybeSameDevice = [] (const Port& a, const Port& b)
    { return a.deviceId.isEmpty () || b.deviceId.isEmpty () || a.deviceId == b.deviceId; };
    const auto rivals = [&] (int of, IOKind direction, auto&& compatible)
    {
        const auto& port = ports[(size_t) of];
        return find (direction,
                     [&] (const Port& p) { return !p.taken && p.name == port.name && compatible (p, port); });
    };
    const auto pairByName = [&] (auto&& compatible)
    {
        std::vector<std::pair<int, int>> pairs;
        for (int in = 0; in < count; ++in)
        {
            if (ports[(size_t) in].taken || ports[(size_t) in].direction != IOKind::src)
                continue;
            const auto outs = rivals (in, IOKind::dst, compatible);
            // each has to be the only one the other could go with, and nothing else like either of them
            if (outs.size () == 1 && rivals (in, IOKind::src, compatible).size () == 1
                && rivals (outs.front (), IOKind::src, compatible).size () == 1
                && rivals (outs.front (), IOKind::dst, compatible).size () == 1)
                pairs.emplace_back (in, outs.front ());
        }
        for (const auto& [in, out] : pairs)
            pairUp (in, out);
    };
    pairByName (onSameDevice);
    pairByName (maybeSameDevice);

    for (int i = 0; i < count; ++i)
    {
        const auto& port    = ports[(size_t) i];
        const auto opposite = port.direction == IOKind::src ? IOKind::dst : IOKind::src;
        if (!port.taken && !rivals (i, opposite, maybeSameDevice).empty ())
            matches[(size_t) i].kind = DeviceKind::midi1Ambiguous;
    }
    return matches;
}

/// What to call the endpoint two ports make: the words both names start with, or the In's name if there are none.
juce::String nameForBoth (const juce::String& in, const juce::String& out)
{
    const auto shared = in == out ? in : sharedWords (in, out);
    return shared.isNotEmpty () ? shared : in;
}
} // namespace

Result pair (const std::vector<Summary>& endpoints, int endpointIndex)
{
    const auto self = std::find_if (endpoints.begin (), endpoints.end (),
                                    [&] (const Summary& e) { return e.endpointIndex == endpointIndex; });
    if (self == endpoints.end ())
        return {};
    if (!isHalf (self->id))
        return { self->byteStream || self->twoPorts ? DeviceKind::midi1Single : DeviceKind::ump, -1 };

    std::vector<Port> ports;
    std::vector<int> indices;
    for (const auto& e : endpoints)
        for (const auto direction : juce::ump::ioKinds)
            if (e.id.get (direction).isNotEmpty ())
            {
                ports.push_back (makePort (e.name, e.id, direction, !isHalf (e.id)));
                indices.push_back (e.endpointIndex);
            }

    const auto matches = matchPorts (std::move (ports));
    const auto at      = std::find (indices.begin (), indices.end (), endpointIndex) - indices.begin ();
    const auto& match  = matches[(size_t) at];
    return { match.kind, match.partner < 0 ? -1 : indices[(size_t) match.partner] };
}

std::vector<Entry> arrange (const std::vector<Listed>& listed, const std::vector<Recorded>& recorded)
{
    const auto indexOf = [&] (auto&& condition)
    {
        const auto found = std::find_if (recorded.begin (), recorded.end (), condition);
        return found == recorded.end () ? -1 : found->endpointIndex;
    };
    const auto isListed = [&] (const juce::ump::EndpointId& id)
    { return std::any_of (listed.begin (), listed.end (), [&] (const Listed& l) { return l.id == id; }); };

    std::vector<Entry> entries;
    /// The ports, and for each, the entry it is in.
    std::vector<Port> ports;
    std::vector<size_t> entryOf;
    for (const auto& l : listed)
    {
        Entry entry { indexOf ([&] (const Recorded& r) { return r.id == l.id; }), l.id, l.name, false };
        if (!isHalf (l.id))
        {
            entries.push_back (entry);
            continue;
        }

        const auto direction = directionOf (l.id);
        bool taken           = false;
        if (entry.endpointIndex < 0)
        {
            // a port of an endpoint that had both
            const auto owner = std::find_if (recorded.begin (), recorded.end (),
                                             [&] (const Recorded& r)
                                             {
                                                 return isWhole (r.id) && !isListed (r.id)
                                                        && r.id.get (direction) == l.id.get (direction);
                                             });
            if (owner != recorded.end ())
            {
                taken = true;
                entry = { owner->endpointIndex, owner->id, {}, true };
            }
        }
        ports.push_back (makePort (l.name, l.id, direction, taken));

        const auto other = std::find_if (entries.begin (), entries.end (), [&] (const Entry& e)
                                         { return taken && e.endpointIndex == entry.endpointIndex; });
        entryOf.push_back (static_cast<size_t> (other - entries.begin ()));
        if (other == entries.end ())
            entries.push_back (entry);
    }

    // a recorded pair with both its ports listed takes its name from them, as a new one does
    const auto matches = matchPorts (ports);
    std::vector<bool> merged (entries.size (), false);
    for (size_t in = 0; in < ports.size (); ++in)
    {
        if (ports[in].direction != IOKind::src)
            continue;
        auto& entry = entries[entryOf[in]];
        for (size_t out = 0; out < ports.size (); ++out)
        {
            if (ports[out].direction != IOKind::dst)
                continue;
            if (entryOf[out] == entryOf[in])
                entry.name = nameForBoth (ports[in].name, ports[out].name);
            else if (matches[in].partner == static_cast<int> (out))
            {
                const auto& partner = entries[entryOf[out]];
                // both have records of their own
                if (entry.endpointIndex >= 0 && partner.endpointIndex >= 0)
                    continue;
                entry = { std::max (entry.endpointIndex, partner.endpointIndex),
                          juce::ump::EndpointId::makeSrcDst (entry.id.src, partner.id.dst),
                          nameForBoth (ports[in].name, ports[out].name), true };
                merged[entryOf[out]] = true;
            }
        }
    }

    std::vector<Entry> result;
    for (size_t i = 0; i < entries.size (); ++i)
        if (!merged[i])
            result.push_back (entries[i]);
    return result;
}

} // namespace endpointPairing

#if RUN_UNIT_TESTS
#include "test/test_EndpointPairing.inl"
#endif
