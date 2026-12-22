// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <map>
#include <utility>

#include "assembler.h"

namespace scope
{

/**
 * @brief Joins sysex8 packets into Sysex8Messages, one message in progress per group and stream ID.
 *
 * A Start or Complete packet that arrives while a message is in progress on the same group and stream ends
 * that message: it is emitted with \c incomplete set. Mixed Data Set packets are left to MixedDataSetAssembler.
 */
class Sysex8Assembler
{
public:
    void process (const Packet& packet, const EmitMessage& emit);
    /// Emits each message in progress as incomplete and forgets it: nothing more is added to it.
    void cutOff (const EmitMessage& emit);
    void reset () { inProgress.clear (); }

private:
    using Key = std::pair<int, int>; // group, stream ID
    std::map<Key, MessageInProgress> inProgress;
};

} // namespace scope
