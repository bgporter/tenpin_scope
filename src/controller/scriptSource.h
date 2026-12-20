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

#include <vector>

#include "controller/syntheticScript.h"
#include "controller/trafficSource.h"

/**
 * @brief A TrafficSource that plays a script: after play (), each event arrives its delay after the one before.
 * It takes anything sent to it, so sends are recorded, then drops it: a script has nothing to answer.
 */
class ScriptSource : public TrafficSource
{
public:
    /// Now, in seconds on JUCE's MIDI receive clock. Null: juce::Time::getMillisecondCounterHiRes () * 0.001.
    using Now = std::function<double ()>;

    explicit ScriptSource (std::vector<ScriptEvent> script, Now now = {});

    /// Starts the script from its first event, whether or not it is already playing.
    void play ();
    bool isPlaying () const { return playing; }

    void poll (const Receive& receive) override;
    bool send (std::span<const scope::Packet>) override { return true; }
    /// Nothing waits: events arrive as they come due. Playback carries on.
    void clear () override {}

private:
    double now () const;

    std::vector<ScriptEvent> events;
    Now nowFn;
    size_t next { 0 };
    /// When events[next] comes due.
    double nextDue { 0 };
    bool playing { false };
};

#endif // JUCE_DEBUG
