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

#include <functional>

#include "controller/syntheticDevice.h"
#include "controller/trafficSource.h"

/**
 * @brief A TrafficSource that is a SyntheticDevice: what the app sends goes to the device, and what the device
 * answers arrives when it comes due. Debug builds put one behind the "Synthetic Device" endpoint.
 */
class SyntheticDeviceSource : public TrafficSource
{
public:
    /// Now, in seconds on JUCE's MIDI receive clock. Null: juce::Time::getMillisecondCounterHiRes () * 0.001.
    using Now = std::function<double ()>;

    explicit SyntheticDeviceSource (Now now = {}, int muid = 0);

    void poll (const Receive& receive) override;
    bool send (std::span<const scope::Packet> packets) override;
    /// What the device has not sent yet still comes: it belongs to no capture until it arrives.
    void clear () override {}

    /// Switches the device off and on: a new MUID, its starting values, no subscriptions.
    void restart () { device.restart (); }
    const SyntheticDevice& getDevice () const { return device; }

private:
    double now () const;

    Now nowFn;
    SyntheticDevice device;
};

#endif // JUCE_DEBUG
