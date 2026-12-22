// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <array>
#include <optional>

#include "profileRegistry.h"
#include "rpnState.h"

namespace scope
{

/**
 * @brief The General MIDI 2 Profiles: the Function Block profile (M2-118), which applies GM2 to each group of its
 * function block, and the Single Channel profile (M2-119), a Melody Channel only.
 *
 * A Program Change and a Rhythm Channel's notes depend on the bank last sent on the channel, which is this
 * interpreter's state: the GM2 defaults when the app heard the profile switched on, unknown when it found it on.
 *
 * Interpretation::classification is the Kind; subclass the program (timbre, drum set, unknownProgram), the drum
 * set's program (percussion), the control change number (controller), the RPN's LSB (rpn) or which of Bank
 * Select's halves was sent (bankSelect); value the bank LSB (timbre), the note (percussion) or both halves of the
 * bank (bankSelect).
 */
class Gm2Interpreter : public ProfileInterpreter
{
public:
    enum class Mode : uint8_t
    {
        melodyAndRhythm,
        melodyOnly,
    };

    explicit Gm2Interpreter (Mode theMode)
    : mode { theMode }
    {
    }

    enum class Kind : uint8_t
    {
        timbre,
        drumSet,
        percussion,
        unknownProgram,
        unknownNote,
        bankSelect,
        controller,
        rpn,
        rpnSelect,
        pitchBend,
        channelPressure,
    };

    std::optional<Interpretation> interpret (const Packet& packet, const EnabledProfile& profile) override;
    std::string describe (const Interpretation& interpretation) const override;

private:
    /// What is known of one channel.
    struct Channel
    {
        /// The bank last sent; -1 if not known.
        int bankMsb { -1 };
        int bankLsb { -1 };
        /// Set by a Program Change; empty if not known.
        std::optional<bool> rhythm;
        /// A Rhythm Channel's drum set.
        int program { 0 };
        RpnState rpn;
    };

    /// The channel of a group, set to its defaults, or to nothing known, the first time it is asked for.
    Channel& channelState (int group, int channel, const EnabledProfile& profile);
    std::optional<Interpretation> programChange (Channel& state, int program);
    std::optional<Interpretation> note (const Channel& state, int number) const;
    std::optional<Interpretation> controlChange (Channel& state, int number, int value, bool midi1);
    std::optional<Interpretation> bankSelect (Channel& state, bool msb, int value) const;

    Mode mode;
    std::array<std::optional<Channel>, 16 * 16> states;
};

} // namespace scope
