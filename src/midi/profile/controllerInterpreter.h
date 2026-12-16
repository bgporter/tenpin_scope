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

#include <span>

#include "profileRegistry.h"

namespace scope
{

/// How the value of a controller reads, where its profile's spec gives it a meaning.
enum class ControlReading : uint8_t
{
    /// The spec gives the value no meaning beyond the number: the controller is named only.
    none,
    offOn,
    softPedal,
    legato,
    /// 0 is off and 127 on; anything between means nothing.
    localControl,
    /// The number of channels of Mono Mode On.
    monoChannels,
    /// 40 log10 of the value over its maximum, in dB (M2-121 section 5.1.3, M2-113 Appendix B).
    gain,
    /// One of the nine settings of a drawbar (M2-121 Table 6).
    drawbar,
    vibratoType,
    normalSoft,
    slowFast,
    harmonic,
    rotateStop,
    /// Hard left, center and hard right; nothing in between.
    pan,
    /// Where it is from slowest to fastest, for a speed or a time.
    slowestToFastest,
    /// A share of the controller's whole range.
    percent,
};

/// A controller a profile defines.
struct ProfileControl
{
    /// The bank of a Registered Controller, or controlChange.
    int bank;
    /// The control change number, or the Registered Controller's index.
    int number;
    const char* name;
    ControlReading reading { ControlReading::none };
    /// Only a device at level 2 or above has it.
    bool optional { false };

    static constexpr int controlChange = -1;
};

/// The controllers of the Default Control Change Mapping Profile (M2-113 Appendix A): those it gives a function.
std::span<const ProfileControl> defaultControlChangeControls ();
/// The controllers of the Drawbar Organ Profile (M2-121 sections 5 and 6).
std::span<const ProfileControl> drawbarOrganControls ();
/// The controllers of the Rotary Speaker Profile (M2-122 section 3.2).
std::span<const ProfileControl> rotarySpeakerControls ();

/**
 * @brief A profile that says what controllers mean: names those in its table, with the value where the spec
 * defines its scale. A controller that is not in the table means nothing here.
 *
 * In the MIDI 1.0 Protocol a value is scaled up to the MIDI 2.0 range (M2-115), and a Registered Controller arrives
 * as an RPN: CC 101 and 100 select it, and Data Entry (CC 6 and 38) sets it, or CC 96
 * and 97 step it. The selection is this interpreter's
 * running state.
 *
 * Interpretation::subclass is the row of the table, classification 1 for a relative change or a step (which has no setting),
 * and value the controller's value in 32 bits.
 */
class ControllerInterpreter : public ProfileInterpreter
{
public:
    explicit ControllerInterpreter (std::span<const ProfileControl> theControls)
    : controls { theControls }
    {
    }

    std::optional<Interpretation> interpret (const Packet& packet, const EnabledProfile& profile) override;
    std::string describe (const Interpretation& interpretation) const override;

private:
    std::optional<Interpretation> find (int bank, int number, uint32_t value, const EnabledProfile& profile) const;
    std::optional<Interpretation> controlChange (int number, uint32_t value, const EnabledProfile& profile);
    /// What the MIDI 1.0 RPN messages make of a control change: the Registered Controller Data Entry sets.
    std::optional<Interpretation> parameterNumber (int number, int value, const EnabledProfile& profile);

    std::span<const ProfileControl> controls;
    /// The selected RPN and the Data Entry MSB given for it; -1 for none.
    int rpnMsb { -1 };
    int rpnLsb { -1 };
    int dataMsb { -1 };
};

} // namespace scope
