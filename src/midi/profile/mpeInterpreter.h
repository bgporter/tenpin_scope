// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <array>

#include "rpnState.h"
#include "profileRegistry.h"

namespace scope
{

/**
 * @brief The MIDI Polyphonic Expression Profile (M2-120): a multi-channel profile whose address is its Manager
 * Channel; the other channels it covers are its Member Channels.
 *
 * Interpretation::classification is the Role, with valueKnown set if value holds the Control's value in 32 bits, and
 * subclass the Control the record sets, if the profile names it. A bipolar RPN's value is known only once both
 * halves of its data have arrived (section 4.9).
 */
class MpeInterpreter : public ProfileInterpreter
{
public:
    enum class Role : uint8_t
    {
        manager,
        member,
    };

    /// What of the profile's expression controls (M2-120 Table 9) a record sets.
    enum class Control : uint8_t
    {
        none,
        pitchBend,
        pressure,
        thirdDimension,
        bipolarPressure,
        bipolarThirdDimension,
        pitchBendSensitivity,
    };

    static constexpr uint8_t valueKnown = 0x80;

    std::optional<Interpretation> interpret (const Packet& packet, const EnabledProfile& profile) override;
    std::string describe (const Interpretation& interpretation) const override;

private:
    /// Each channel's RPN selection, for the MIDI 1.0 Protocol.
    std::array<RpnState, 16> selected;
};

} // namespace scope
