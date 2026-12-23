// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include "ingest.h"
#include "savedCapture.h"

namespace scope
{

/**
 * @brief Records a saved capture again through \c ingest, in place of what it has recorded so far, so its log holds the
 * records it did when it was live.
 *
 * Received packets are recorded as they were then: ingest joins them into messages. Ingest never joins sent ones, so
 * the messages they make are found here first, and each is recorded as a live send is: the message, then its packets. A
 * sent message's packets always follow each other, so one that other traffic is in the middle of was sent as raw
 * packets, and stays so. A Property Exchange message gets a record of its own where the app gives it one: a Set, or one
 * in several chunks.
 *
 * What the file can't show is a message sent as raw packets one after the other, which gets a message record it did not
 * have live. Tell ingest's profile tracker the saved function block layout before calling this.
 */
void replay (const SavedCapture& saved, Ingest& ingest);

} // namespace scope
