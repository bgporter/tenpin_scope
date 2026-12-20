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

#include <juce_core/juce_core.h>

#if JUCE_DEBUG

#include <cstdint>
#include <vector>

#include "midi/packet.h"

/// One scripted packet, played deltaTimeMs after the one before it.
struct ScriptEvent
{
    uint32_t deltaTimeMs;
    scope::Packet packet;
};

/**
 * @brief The synthetic endpoint's script: examples of every UMP message type and MIDI-CI message the app shows,
 * including multi-packet sysex, Mixed Data Sets, text and chunked Property Exchange.
 */
std::vector<ScriptEvent> syntheticScript ();

#endif // JUCE_DEBUG
