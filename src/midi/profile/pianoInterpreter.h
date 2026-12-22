// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include "profileRegistry.h"

namespace scope
{

/**
 * @brief The Piano Profile (M2-126): a Note On's Attribute Type 0x04 carries a 16-bit Key Velocity in its Attribute
 * field (section 8.1). Any other Attribute Type, and every Note Off (whose attribute the profile leaves
 * undefined), means nothing here.
 *
 * Interpretation::value is the key velocity.
 */
class PianoInterpreter : public ProfileInterpreter
{
public:
    static constexpr uint8_t keyVelocityAttributeType = 0x04;

    std::optional<Interpretation> interpret (const Packet& packet, const EnabledProfile& profile) override;
    std::string describe (const Interpretation& interpretation) const override;
};

} // namespace scope
