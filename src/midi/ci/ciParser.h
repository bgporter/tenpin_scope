// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <optional>

#include "ciMessage.h"

namespace scope
{

/**
 * @brief Recognises a complete sysex7 message as MIDI-CI.
 *
 * Returns a copy of the message with type MessageType::ci, viewing the same payload and packet range, or nothing if
 * the message is not a complete sysex7 universal message with the MIDI-CI sub-ID and a full common header. The CI
 * message type (CiMessage::ciType) then selects the typed view to read it with.
 */
std::optional<Message> classifyCi (const Message& sysex7);

/// The display name of a MIDI-CI message type, e.g. "CI Discovery Inquiry", or nullptr for a type it doesn't know.
const char* ciTypeName (int ciType);

} // namespace scope
