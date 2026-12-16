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

#include "parameterNumber.h"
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
    std::array<ParameterNumber, 16> selected;
};

} // namespace scope
