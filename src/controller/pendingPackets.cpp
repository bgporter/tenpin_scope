// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "pendingPackets.h"

#include <algorithm>

void PendingPackets::push (const uint32_t* words, size_t size, double time)
{
    Entry entry;
    entry.size = std::min (size, entry.words.size ());
    std::copy_n (words, entry.size, entry.words.begin ());
    entry.time = time;

    const juce::ScopedLock sl (lock);
    entries.push_back (entry);
}

std::vector<PendingPackets::Entry> PendingPackets::take ()
{
    std::vector<Entry> taken;
    const juce::ScopedLock sl (lock);
    std::swap (taken, entries);
    return taken;
}

void PendingPackets::clear ()
{
    const juce::ScopedLock sl (lock);
    entries.clear ();
}

double CaptureClock::elapsed (double time)
{
    if (startTime < 0)
        startTime = time;
    return time - startTime;
}

#if RUN_UNIT_TESTS
#include "test/test_PendingPackets.inl"
#endif
