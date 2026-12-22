// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

/**
 * @brief Waits for a burst of changes to end: something is due once no change has come for a quiet period. Driven
 * by whoever holds it, with the time in seconds, so tests can step it.
 *
 * On macOS a new virtual UMP endpoint is listed for its first few change notifications (about 15 ms) as two one-way
 * MIDI 1.0 entries with no identity, before it settles into the one MIDI 2.0 endpoint it is. Acting only on a list
 * that has been quiet never sees the half-built entries. It starts out due once quiet, so the first list waits too.
 */
class Settling
{
public:
    /// How long, in seconds, nothing has to change.
    static constexpr double kQuietPeriod { 0.25 };

    /// \c now is when it starts waiting.
    explicit Settling (double now);

    /// Something changed now: wait for quiet again.
    void changed (double now);
    /// True once, when it has been quiet for kQuietPeriod since the last change; false until the next change.
    bool takeSettled (double now);

private:
    double lastChange;
    bool pending { true };
};
