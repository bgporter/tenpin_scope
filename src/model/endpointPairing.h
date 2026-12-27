// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <vector>

#include <JuceHeader.h>

/**
 * @brief What sort of device (see the glossary) an endpoint is part of.
 */
enum class DeviceKind
{
    /// A UMP Endpoint: one endpoint that both sends and receives, and is a device on its own.
    ump,
    /// One port of a MIDI 1.0 In/Out Pair recorded as two endpoints: the device is the two together.
    midi1Paired,
    /// A MIDI 1.0 port that could go with more than one other: neither device IDs nor names tell the pairs apart. It is
    /// a device of its own, which can't be asked.
    midi1Ambiguous,
    /// A MIDI 1.0 port with no partner: a device of its own, which can't be asked.
    midi1Unpaired,
    /// A MIDI 1.0 device that is one endpoint, In and Out together: listed so, as Windows does, or two ports that
    /// were matched as they were listed, as on macOS.
    midi1Single
    // saved captures keep the number: a new kind goes at the end
};

/**
 * @brief Tells what sort of device each endpoint is part of. On macOS, the system lists a MIDI 1.0 device as
 * two endpoints, one that only receives from the device (a source) and one that only sends to it (a destination).
 * arrange () matches them, by device ID and then by name, so the app records one endpoint for the two. pair () says
 * what each recorded endpoint is, and still pairs two ports that were recorded apart. On Windows a MIDI 1.0 device is
 * one endpoint with both, which only its transport tells from a UMP Endpoint.
 * Only MidiController calls it; everything else reads what it stored (see deviceFor).
 */
namespace endpointPairing
{

/// What the pairing needs to know about one endpoint the app records.
struct Summary
{
    int endpointIndex { -1 };
    juce::String name;
    /// Its source and destination, as the system names them; a MIDI 1.0 port has only one.
    juce::ump::EndpointId id;
    /// The system carries its messages as a MIDI 1.0 byte stream. False says nothing: macOS calls every endpoint UMP.
    bool byteStream { false };
    /// The system lists its In and Out as separate ports (see Entry::twoPorts).
    bool twoPorts { false };
};

struct Result
{
    DeviceKind kind { DeviceKind::ump };
    /// The other port's endpoint index when paired, otherwise -1.
    int partner { -1 };
};

/// How the endpoint with this index pairs with the others in the list. An unknown index is UMP.
Result pair (const std::vector<Summary>& endpoints, int endpointIndex);

/// One entry in the system's endpoint list.
struct Listed
{
    juce::ump::EndpointId id;
    juce::String name;
};

/// An endpoint the app already records, connected or not.
struct Recorded
{
    int endpointIndex { -1 };
    juce::ump::EndpointId id;
};

/// One endpoint the app should have for what the system lists.
struct Entry
{
    /// The recorded endpoint it is, or -1 for a new one.
    int endpointIndex { -1 };
    /// For two ports, the In's source and the Out's destination. One of them may not be listed now.
    juce::ump::EndpointId id;
    /// Empty to keep the name it has: only one of its two ports is listed.
    juce::String name;
    /// The system lists its In and Out as two ports, each to be opened on its own.
    bool twoPorts { false };
};

/**
 * @brief The endpoints the app should have for the endpoints the system lists now, in the order listed. The In and Out
 * of one MIDI 1.0 device become one entry. A port of a recorded endpoint goes back to it, and a recorded port whose
 * partner is new gains it; two ports that are already recorded apart stay so, since both have records. A recorded
 * endpoint that no entry names is not listed at all.
 */
std::vector<Entry> arrange (const std::vector<Listed>& listed, const std::vector<Recorded>& recorded);

} // namespace endpointPairing
