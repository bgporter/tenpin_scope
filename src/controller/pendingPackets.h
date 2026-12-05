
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
