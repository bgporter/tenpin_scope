// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
