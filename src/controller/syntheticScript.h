// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <juce_core/juce_core.h>

#if JUCE_DEBUG

#include <cstdint>
#include <vector>

#include "midi/packet.h"

/// One scripted packet, played deltaTimeMs after the one before it.
struct ScriptEvent
{
    uint32_t deltaTimeMs;
    scope::Packet packet;
};

/**
 * @brief The synthetic endpoint's script: examples of every UMP message type and MIDI-CI message the app shows,
 * including multi-packet sysex, Mixed Data Sets, text and chunked Property Exchange.
 */
std::vector<ScriptEvent> syntheticScript ();

#endif // JUCE_DEBUG
