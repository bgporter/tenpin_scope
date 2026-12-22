// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include "profileRegistry.h"

namespace scope
{

/**
 * @brief The Note On Orchestral Articulation Profile (M2-123): a Note On whose Attribute Type is 0x10 to 0x1F names
 * an articulation, the Attribute Type being its classification (section 5.1) and the top four bits of the
 * Attribute field its subclass (section 4.1, Figure 1; the names are in section 5.2).
 *
 * Interpretation::classification is the Attribute Type and subclass the subclass; value is the whole Attribute
 * field, which a custom classification may use as it likes. Another Attribute Type, and every Note Off (whose
 * attribute the profile does not use for this), means nothing here.
 */
class OrchestralArticulationInterpreter : public ProfileInterpreter
{
public:
    static constexpr uint8_t firstClassification = 0x10;
    /// 0x18 and 0x19 are reserved (Table 7); 0x1A to 0x1F are custom.
    static constexpr uint8_t lastReservedClassification = 0x19;
    static constexpr uint8_t lastClassification         = 0x1F;

    std::optional<Interpretation> interpret (const Packet& packet, const EnabledProfile& profile) override;
    std::string describe (const Interpretation& interpretation) const override;
};

} // namespace scope
