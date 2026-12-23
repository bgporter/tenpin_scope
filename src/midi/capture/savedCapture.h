// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <string>
#include <vector>

#include <JuceHeader.h>

#include "capture.h"

namespace scope
{

/**
 * @brief A copy of every packet in a capture, and what reopening it needs, taken at one moment to be written to disk
 * (see docs/adr/0007).
 *
 * Assembled messages are not copied: they can be assembled again from the packets.
 */
struct SavedCapture
{
    static constexpr auto fileExtension = ".10-pin";
    static constexpr int formatVersion = 1;
    static constexpr int ticksPerQuarterNote = 5000;
    /// At the 120 BPM the files state, a tick is 100 microseconds.
    static constexpr double ticksPerSecond = ticksPerQuarterNote * 2.0;

    /// The packets one endpoint received, or was sent, in capture order; each timestamp is from the zero that every
    /// stream shares.
    struct Stream
    {
        int endpointIndex { -1 };
        Direction direction { Direction::rx };
        std::vector<Packet> packets;
    };

    /// Packets that follow each other in the capture and are in the same stream.
    struct Run
    {
        /// Its place in \c streams.
        size_t stream { 0 };
        size_t numPackets { 0 };
    };

    /// Packets from an endpoint were not recorded here (it was paused, or disconnected).
    struct Gap
    {
        int endpointIndex { -1 };
        /// How many of the capture's packets, of every stream, come before it.
        size_t packetsBefore { 0 };
    };

    /// The profiles enabled on these groups of an endpoint were forgotten here (see Ingest::forgetProfiles).
    struct ForgottenProfiles
    {
        int endpointIndex { -1 };
        int firstGroup { 0 };
        int numGroups { 16 };
        /// As for a Gap.
        size_t packetsBefore { 0 };
    };

    std::vector<Stream> streams;
    /// The order of the packets across the streams.
    std::vector<Run> order;
    std::vector<Gap> gaps;
    std::vector<ProfileTracker::EndpointProfile> startingProfiles;
    std::vector<ForgottenProfiles> forgottenProfiles;
    /// Every endpoint and what is known of its device, with or without packets (see savedEndpoints).
    juce::ValueTree endpoints;
};

/// Copies the packets of \c capture, its gaps, and its starting and forgotten profiles as they are now. \c endpoints
/// is a copy of the app's endpoint list.
SavedCapture snapshotOf (const Capture& capture, juce::ValueTree endpoints);

/**
 * @brief Writes a saved capture as one zip file: a clip-style file per stream, and manifest.xml.
 *
 * It is written beside \c file and moved into place once complete, replacing any file already there. A failure leaves
 * that file as it was.
 */
juce::Result write (const SavedCapture& saved, const juce::File& file);

/**
 * @brief Reads a saved capture, and checks all of it: that the manifest is one the app knows, and that the packets,
 * their order and everything placed among them agree.
 *
 * \c saved is changed only if all is well; otherwise the result says, for the user, why the file can't be opened.
 */
juce::Result read (const juce::File& file, SavedCapture& saved);

} // namespace scope
