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
