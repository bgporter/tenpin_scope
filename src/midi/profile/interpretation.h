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
