// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <map>

#include "assembler.h"

namespace scope
{

/**
 * @brief Joins sysex7 packets into Sysex7Messages, one message in progress per group.
 *
 * A Start or Complete packet that arrives while a message is in progress on the same group ends that message:
 * it is emitted with \c incomplete set. Continue and End packets with no message in progress are ignored.
 */
class Sysex7Assembler
{
public:
    void process (const Packet& packet, const EmitMessage& emit);
    /// Emits each message in progress as incomplete and forgets it: nothing more is added to it.
    void cutOff (const EmitMessage& emit);
    void reset () { inProgress.clear (); }

private:
    void flushIncomplete (int group, const EmitMessage& emit);
    std::map<int, MessageInProgress> inProgress;
};

} // namespace scope
