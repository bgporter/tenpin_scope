// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include "message.h"

namespace scope
{

/// The display name of a message's type, e.g. "Sysex7 Message" or, for text, "Composer Name".
const char* messageName (const Message& message);

} // namespace scope
