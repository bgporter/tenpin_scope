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
    /// One port of a MIDI 1.0 In/Out Pair: the device is the two ports together.
    midi1Paired,
    /// A MIDI 1.0 port that shares its name with more than one other port, so the pairs cannot be told apart. It is
    /// a device of its own, which can't be asked.
    midi1Ambiguous,
    /// A MIDI 1.0 port with no partner: a device of its own, which can't be asked.
    midi1Unpaired,
    /// A MIDI 1.0 device that the system lists as one endpoint, In and Out together, as Windows does.
    midi1Single
    // saved captures keep the number: a new kind goes at the end
};

/**
 * @brief Tells what sort of device each endpoint is part of. On macOS, MIDI 1.0 devices show up as two endpoints with
 * the same name, one that only receives from the device (a source) and one that only sends to it (a destination). This
 * pairs them by name, so the two can be one device. On Windows a MIDI 1.0 device is one endpoint with both, which only
 * its transport tells from a UMP Endpoint.
 * Only MidiController calls it; everything else reads what it stored (see deviceFor).
 */
namespace endpointPairing
{

/// What the pairing needs to know about one endpoint.
struct Summary
{
    int endpointIndex { -1 };
    juce::String name;
    bool hasSource { false };
    bool hasDestination { false };
    /// The system carries its messages as a MIDI 1.0 byte stream. False says nothing: macOS calls every endpoint UMP.
    bool byteStream { false };

    /// One direction only: a MIDI 1.0 port.
    bool isHalf () const { return hasSource != hasDestination; }
};

struct Result
{
    DeviceKind kind { DeviceKind::ump };
    /// The other port's endpoint index when paired, otherwise -1.
    int partner { -1 };
};

/// How the endpoint with this index pairs with the others in the list. An unknown index is UMP.
Result pair (const std::vector<Summary>& endpoints, int endpointIndex);

} // namespace endpointPairing
