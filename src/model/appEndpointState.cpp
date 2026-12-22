// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "appEndpointState.h"

juce::String publishReasonText (PublishReason reason)
{
    switch (reason)
    {
        case PublishReason::available: return {};
        case PublishReason::needsNewerMacOs: return "Needs macOS 15 or later";
        case PublishReason::needsWindowsMidiServices: return "Needs Windows MIDI Services";
        case PublishReason::notSupported: return "This system can't publish a MIDI 2.0 endpoint";
        case PublishReason::serviceNotRunning: return "The system's virtual MIDI 2.0 service isn't running";
        case PublishReason::failed: return "The system didn't create the endpoint";
    }
    return {};
}
