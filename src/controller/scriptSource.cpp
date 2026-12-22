// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#if JUCE_DEBUG

#include "scriptSource.h"

#include <JuceHeader.h>

ScriptSource::ScriptSource (std::vector<ScriptEvent> script, Now now)
: events { std::move (script) }
, nowFn { std::move (now) }
{
}

double ScriptSource::now () const
{
    return nowFn ? nowFn () : juce::Time::getMillisecondCounterHiRes () * 0.001;
}

void ScriptSource::play ()
{
    next    = 0;
    playing = !events.empty ();
    if (playing)
        nextDue = now () + events.front ().deltaTimeMs * 0.001;
}

void ScriptSource::poll (const Receive& receive)
{
    const double time = now ();
    while (playing && time >= nextDue)
    {
        receive (events[next].packet, time);
        if (++next >= events.size ())
        {
            playing = false;
            break;
        }
        nextDue += events[next].deltaTimeMs * 0.001;
    }
}

#if RUN_UNIT_TESTS
#include "test/test_ScriptSource.inl"
#endif

#endif // JUCE_DEBUG
