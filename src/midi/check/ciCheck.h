// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include "midi/check/specProblem.h"
#include "midi/message/message.h"

namespace scope
{

/**
 * @brief Every spec problem in a MIDI-CI message (M2-101, and M2-102 for Profiles): in the header all of them share,
 * and in the message's fields. A Property Exchange message is judged a chunk at a time; what its header data says is
 * peSpecProblems ()'s. None for a message that is not MIDI-CI.
 *
 * Each message is judged on its own, so rules about replies matching what was asked are not checked. A version later
 * than the one described here may define what is reserved now and append fields, so neither is a problem in one.
 */
SpecProblems ciSpecProblems (const Message& message);

} // namespace scope
