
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

#include <string>
#include <vector>

#include <JuceHeader.h>

#include "capture.h"

namespace scope
{

/**
 * @brief A copy of every packet in a capture, taken at one moment, to be written to disk (see docs/adr/0007).
 *
 * Assembled messages are not copied: they can be assembled again from the packets.
 */
struct SavedCapture
{
    static constexpr int formatVersion = 1;
    static constexpr int ticksPerQuarterNote = 5000;
    /// At the 120 BPM the files state, a tick is 100 microseconds.
    static constexpr double ticksPerSecond = ticksPerQuarterNote * 2.0;

    /// The packets one endpoint received, or was sent, in capture order; each timestamp is from the zero that every
    /// stream shares.
    struct Stream
    {
        int endpointIndex { -1 };
        std::string endpointName;
        Direction direction { Direction::rx };
        std::vector<Packet> packets;
    };

    std::vector<Stream> streams;
};

/// Copies the packets of \c capture as they are now.
SavedCapture snapshotOf (const Capture& capture);

/**
 * @brief Writes a saved capture as a directory: one clip-style file per stream, and manifest.json.
 *
 * The directory is built beside \c directory and moved into place once complete. A saved capture with nothing added
 * to it, or an empty directory, already there is replaced; anything else is left alone and is an error.
 */
juce::Result write (const SavedCapture& saved, const juce::File& directory);

} // namespace scope
