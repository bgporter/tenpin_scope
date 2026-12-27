// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "endpointPairing.h"

namespace endpointPairing
{

Result pair (const std::vector<Summary>& endpoints, int endpointIndex)
{
    const Summary* self = nullptr;
    for (const auto& e : endpoints)
        if (e.endpointIndex == endpointIndex)
            self = &e;
    if (self == nullptr)
        return {};
    if (!self->isHalf ())
        return { self->byteStream ? DeviceKind::midi1Single : DeviceKind::ump, -1 };

    int sameDirection     = 0;
    int oppositeDirection = 0;
    int partner           = -1;
    for (const auto& e : endpoints)
    {
        if (e.endpointIndex == endpointIndex || !e.isHalf () || e.name != self->name)
            continue;
        if (e.hasSource == self->hasSource)
            ++sameDirection;
        else
        {
            ++oppositeDirection;
            partner = e.endpointIndex;
        }
    }

    // more than one other port by this name: which goes with which can't be told
    if (sameDirection + oppositeDirection > 1)
        return { DeviceKind::midi1Ambiguous, -1 };
    if (oppositeDirection == 0)
        return { DeviceKind::midi1Unpaired, -1 };
    return { DeviceKind::midi1Paired, partner };
}

} // namespace endpointPairing

#if RUN_UNIT_TESTS
#include "test/test_EndpointPairing.inl"
#endif
