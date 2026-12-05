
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
