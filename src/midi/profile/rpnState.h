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

#include <cstdint>
#include <optional>

#include "midi/midiTypes.h"

namespace scope
{

/**
 * @brief What the MIDI 1.0 Protocol's control changes make of one channel's Registered Controllers: CC 101 and 100
 * select an RPN, Data Entry (CC 6 and 38) sets it, and CC 96 and 97 step it.
 */
class RpnState
{
public:
    enum class Kind : uint8_t
    {
        /// Data Entry MSB: the value so far, its low half taken as zero.
        dataMsb,
        /// Data Entry LSB: the whole 14-bit value.
        dataLsb,
        /// Data Increment or Decrement: the value is no longer known.
        step,
    };

    struct Change
    {
        int bank;
        int index;
        Kind kind;
        /// In 32 bits; 0 for a step.
        uint32_t value;
    };

    /// Hears a control change of the channel. Returns the change it makes to the selected Registered Controller.
    std::optional<Change> controlChange (int number, int value)
    {
        enum : int
        {
            dataEntryMsb        = 6,
            dataEntryLsb        = 38,
            dataIncrement       = 96,
            dataDecrement       = 97,
            nrpnLsb             = 98,
            nrpnMsb             = 99,
            rpnSelectLsb        = 100,
            rpnSelectMsb        = 101,
            resetAllControllers = 121,
        };
        switch (number)
        {
            case rpnSelectMsb: rpnMsb = value; dataMsb = -1; break;
            case rpnSelectLsb: rpnLsb = value; dataMsb = -1; break;
            case nrpnMsb:
            case nrpnLsb:
            case resetAllControllers: rpnMsb = rpnLsb = dataMsb = -1; break;
            case dataIncrement:
            case dataDecrement:
            {
                if (rpnMsb < 0 || rpnLsb < 0)
                    break;
                // the value of the Data Entry it changes is no longer known
                dataMsb = -1;
                return Change { rpnMsb, rpnLsb, Kind::step, 0 };
            }
            case dataEntryMsb:
            case dataEntryLsb:
            {
                if (number == dataEntryMsb)
                    dataMsb = value;
                if (rpnMsb < 0 || rpnLsb < 0 || dataMsb < 0)
                    break;
                const bool lsb = number == dataEntryLsb;
                const auto raw = static_cast<uint32_t> (dataMsb << 7 | (lsb ? value : 0));
                return Change { rpnMsb, rpnLsb, lsb ? Kind::dataLsb : Kind::dataMsb, scaleUp (raw, 14) };
            }
            default: break;
        }
        return std::nullopt;
    }

    /// True if RPN NULL (7FH, 7FH) is selected.
    bool isNull () const { return rpnMsb == 0x7F && rpnLsb == 0x7F; }

private:
    /// The selected RPN and the Data Entry MSB given for it; -1 for none.
    int rpnMsb { -1 };
    int rpnLsb { -1 };
    int dataMsb { -1 };
};

} // namespace scope
