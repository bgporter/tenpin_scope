// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
