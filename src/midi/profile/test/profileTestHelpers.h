// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include "midi/profile/profileRegistry.h"

namespace profile_test
{
/// A profile that says what it was given, for the seam tests.
class EchoInterpreter : public scope::ProfileInterpreter
{
public:
    std::optional<scope::Interpretation> interpret (const scope::Packet& packet,
                                                    const scope::EnabledProfile& profile) override
    {
        scope::Interpretation i;
        i.profile        = profile.id;
        i.classification = static_cast<uint8_t> (packet.group ());
        i.subclass       = static_cast<uint8_t> (++seen);
        return i;
    }

    std::string describe (const scope::Interpretation& i) const override
    {
        return "class " + std::to_string (i.classification) + " sub " + std::to_string (i.subclass);
    }

private:
    int seen { 0 };
};
} // namespace profile_test
