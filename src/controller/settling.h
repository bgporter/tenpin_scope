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
