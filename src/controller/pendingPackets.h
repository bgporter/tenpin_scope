// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

#include <array>
#include <cstdint>
#include <vector>

/**
 * @brief Packets received on the MIDI thread, waiting to be recorded on the message thread.
 *
 * push () is called on the MIDI thread; take () and clear () on the message thread.
 */
class PendingPackets
{
public:
    struct Entry
    {
        std::array<uint32_t, 4> words {};
        size_t size { 0 };
        /// Arrival time in seconds, on the MIDI input's clock.
        double time { 0 };
    };

    /// Queues one packet (1 to 4 words). MIDI thread.
    void push (const uint32_t* words, size_t size, double time);

    /// Takes every packet queued so far, oldest first. Message thread.
    std::vector<Entry> take ();

    /// Drops every packet queued so far. Message thread.
    void clear ();

private:
    juce::CriticalSection lock;
    std::vector<Entry> entries;
};

/**
 * @brief Turns arrival times into record timestamps: seconds since the first packet timed after the last reset.
 *
 * Message thread only.
 */
class CaptureClock
{
public:
    double elapsed (double time);
    void reset () { startTime = -1; }

private:
    double startTime { -1 };
};
