// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <array>
#include <cstdint>

#include "midi/ci/ciMessage.h"

namespace scope
{

/**
 * @brief What an enabled profile says one channel voice record means: the profile, and a few fields of its own.
 *
 * It is worked out when the record arrives and kept with it (CaptureLog::interpretation), so it is plain data: the
 * words shown for it are made from it when a row is drawn (ProfileRegistry::describe), not stored.
 * The fields mean what the profile that made them says; they are zero when it has nothing to put there.
 */
struct Interpretation
{
    ProfileId profile;
    /// The profile's own class of what it found (an articulation family, for example).
    uint8_t classification { 0 };
    /// The profile's own kind within the classification.
    uint8_t subclass { 0 };
    /// A number the profile found in the record (an articulation parameter, or a controller's 32-bit value).
    uint32_t value { 0 };

    bool operator== (const Interpretation&) const = default;
};

} // namespace scope
