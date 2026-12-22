// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <map>
#include <tuple>
#include <utility>

#include "assembler.h"

namespace scope
{

/**
 * @brief Joins flex data text and stream text packets into TextMessages.
 *
 * Flex data text is keyed by group, channel, status bank and status; stream text by status and function block
 * number. A Start or Complete packet discards any unfinished text with the same key; only cutOff () emits one.
 */
class TextAssembler
{
public:
    void process (const Packet& packet, const EmitMessage& emit);
    /// Emits each text in progress as incomplete and forgets it: nothing more is added to it.
    void cutOff (const EmitMessage& emit);
    void reset ()
    {
        flexInProgress.clear ();
        streamInProgress.clear ();
    }

private:
    void processFlex (const Packet& packet, const EmitMessage& emit);
    void processStream (const Packet& packet, const EmitMessage& emit);

    using FlexKey   = std::tuple<int, int, int, int>; // group, channel, status bank, status
    using StreamKey = std::pair<int, int>;            // status, function block number
    std::map<FlexKey, MessageInProgress> flexInProgress;
    std::map<StreamKey, MessageInProgress> streamInProgress;
};

} // namespace scope
