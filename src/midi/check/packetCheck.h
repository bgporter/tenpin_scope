// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <string>
#include <vector>

#include "midi/packet.h"

namespace scope
{

/**
 * @brief One way a packet breaks a rule of the UMP format: a reserved bit that is set, or a field holding a value it
 * may not hold.
 */
struct UmpSpecProblem
{
    /// The offending bits, word for word.
    Packet::Words bits {};
    /// What is wrong, in a few words: "reserved bits set".
    std::string what;
    /// The section of M2-104 with the rule, such as "7.6".
    std::string section;
};

/**
 * @brief Every spec problem in a packet's words; empty if there is none. Each packet is judged on its own, so rules
 * about the order of packets are not checked. Message types whose fields are not yet checked report nothing.
 */
std::vector<UmpSpecProblem> umpSpecProblems (const Packet& packet);

} // namespace scope
