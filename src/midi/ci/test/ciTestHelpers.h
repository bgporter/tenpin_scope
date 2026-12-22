// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <vector>

#include "midi/ci/ciMessage.h"

/// A typed CI view over bytes the caller keeps alive.
template <typename View> View ciView (const std::vector<uint8_t>& bytes, int group = 0)
{
    return View { scope::Message { scope::MessageType::ci, group, bytes } };
}
