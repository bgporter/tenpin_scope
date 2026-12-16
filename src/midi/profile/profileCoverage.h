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

#pragma once

#include <algorithm>

#include "midi/ci/ciMessage.h"

namespace scope
{

/// What addresses a profile reaches. Which of these a profile is comes from the registry, not from its address.
enum class ProfileKind : uint8_t
{
    /// Addressed by a channel (0x00-0x0F): that channel only.
    singleChannel,
    /// Addressed by a channel (0x00-0x0F), its Manager Channel: that channel and the ones above it that it was enabled on.
    multiChannel,
    /// Addressed as a group (0x7E): all 16 channels of its group.
    group,
    /// Addressed as a function block (0x7F): every channel of every group of the function block.
    functionBlock,
};

/// A profile a device has switched on, and where, as the app heard it.
struct EnabledProfile
{
    ProfileId id;
    /// The CI device ID it is at: a channel (0x00-0x0F), CiDeviceId::group or CiDeviceId::functionBlock.
    int address { CiDeviceId::functionBlock };
    /// The zero-based group the report came on: the profile's group, and the lowest group of a multi-channel one.
    int group { 0 };
    /// The channels it was enabled on, as its report said; 0 if it never said (a format 1 message has no count).
    int channels { 0 };
    /// The groups of the function block it is at, for a function block profile: the first, and how many. The
    /// profile's own group alone if the app did not know the function block.
    int firstGroup { 0 };
    int numGroups { 1 };
    /// True if the app first heard of it as already on (a Profile Inquiry Reply), not as it was switched on, so
    /// whatever the profile has been sent since is not known.
    bool foundOn { false };
};

/**
 * @brief True if an enabled profile of this kind covers the channel \c channel (zero-based) of the group \c group.
 *
 * A profile whose address does not fit its kind (a single-channel profile reported for a group, say) covers nothing.
 * A multi-channel profile of unknown count covers its Manager Channel only.
 */
inline bool covers (ProfileKind kind, const EnabledProfile& profile, int group, int channel)
{
    switch (kind)
    {
        case ProfileKind::singleChannel:
            return CiDeviceId::isChannel (profile.address) && group == profile.group && channel == profile.address;
        case ProfileKind::multiChannel:
        {
            if (! CiDeviceId::isChannel (profile.address) || group != profile.group)
                return false;
            const int last = std::min (15, profile.address + std::max (1, profile.channels) - 1);
            return channel >= profile.address && channel <= last;
        }
        case ProfileKind::group: return profile.address == CiDeviceId::group && group == profile.group;
        case ProfileKind::functionBlock:
            return profile.address == CiDeviceId::functionBlock && group >= profile.firstGroup
                   && group < profile.firstGroup + std::max (1, profile.numGroups);
    }
    return false;
}

} // namespace scope
