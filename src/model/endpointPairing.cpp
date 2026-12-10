/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to do so, subject to the following conditions:

 The above copyright notice and this permission notice shall be included in all
 copies or substantial portions of the Software.

 THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 SOFTWARE.
 */

#include "endpointPairing.h"

namespace endpointPairing
{

Result pair (const std::vector<Summary>& endpoints, int endpointIndex)
{
    const Summary* self = nullptr;
    for (const auto& e : endpoints)
        if (e.endpointIndex == endpointIndex)
            self = &e;
    if (self == nullptr || !self->isHalf ())
        return {};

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
