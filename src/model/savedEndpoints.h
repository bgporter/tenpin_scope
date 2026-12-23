// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <JuceHeader.h>

#include "midiProperties.h"

/**
 * @brief A copy of the endpoint list to keep in a saved capture: every endpoint, in the sidebar's order, with what its
 * card shows (its name, ID, connection, pause, mute, solo and size), its MIDI 1.0 pairing, and its device's info.
 *
 * It has the types and property names of the app's own trees, so it can be read as they are. Left out are what
 * belongs to our conversation with the device (every Request and Subscription, and what is kept for them), the commands
 * a card sends, and the packet counts, which the saved packets give. The list's own "pause" says whether every endpoint
 * was paused.
 */
juce::ValueTree savedEndpoints (MidiProperties& midiProperties);
