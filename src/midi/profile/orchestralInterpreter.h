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
 * @brief The Note On Orchestral Articulation Profile (M2-123): a Note On whose Attribute Type is 0x10 to 0x1F names
 * an articulation, the Attribute Type being its classification (section 5.1) and the top four bits of the
 * Attribute field its subclass (section 4.1, Figure 1; the names are in section 5.2).
 *
 * Interpretation::classification is the Attribute Type and subclass the subclass; value is the whole Attribute
 * field, which a custom classification may use as it likes. Another Attribute Type, and every Note Off (whose
 * attribute the profile does not use for this), means nothing here.
 */
class OrchestralArticulationInterpreter : public ProfileInterpreter
{
public:
    static constexpr uint8_t firstClassification = 0x10;
    /// 0x18 and 0x19 are reserved (Table 7); 0x1A to 0x1F are custom.
    static constexpr uint8_t lastReservedClassification = 0x19;
    static constexpr uint8_t lastClassification         = 0x1F;

    std::optional<Interpretation> interpret (const Packet& packet, const EnabledProfile& profile) override;
    std::string describe (const Interpretation& interpretation) const override;
};

} // namespace scope
