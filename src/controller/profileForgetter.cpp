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


#include "profileForgetter.h"

ProfileForgetter::ProfileForgetter (const MidiEndpointProperties& theProperties, Forget theForget)
: properties { theProperties }
, forget { std::move (theForget) }
, wasAlive { properties.isAlive.get () }
{
    // isAlive is computed, so it is the two sides it is made of that change
    const auto changed = [this] (const juce::Identifier&) { aliveChanged (); };
    properties.isInputAlive.onPropertyChange (changed);
    properties.isOutputAlive.onPropertyChange (changed);
}

void ProfileForgetter::aliveChanged ()
{
    const bool alive = properties.isAlive.get ();
    if (alive == wasAlive)
        return;
    wasAlive = alive;
    forget (properties.endpointIndex.get ());
}

#if RUN_UNIT_TESTS
#include "test/test_ProfileForgetter.inl"
#endif
