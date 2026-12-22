// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
