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
