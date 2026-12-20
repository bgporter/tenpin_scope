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

#include "syntheticDeviceSource.h"

SyntheticDeviceSource::SyntheticDeviceSource (Now theNow, int muid)
: nowFn { std::move (theNow) }
, device { muid }
{
}

double SyntheticDeviceSource::now () const
{
    return nowFn ? nowFn () : juce::Time::getMillisecondCounterHiRes () * 0.001;
}

void SyntheticDeviceSource::poll (const Receive& receive)
{
    const double time = now ();
    for (const auto& packet : device.take (time))
        receive (packet, time);
}

bool SyntheticDeviceSource::send (std::span<const scope::Packet> packets)
{
    device.receive (packets, now ());
    return true;
}

#if RUN_UNIT_TESTS
#include "test/test_SyntheticDeviceSource.inl"
#endif

#endif // JUCE_DEBUG
