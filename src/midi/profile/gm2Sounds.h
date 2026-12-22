// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

namespace scope::gm2
{

/// The name of the timbre of a Melody Channel (Appendix A of General MIDI 2 v1.2a) for a program (0-127) in bank
/// 79H/\c bankLsb, or nullptr if the bank does not define one.
const char* timbreName (int program, int bankLsb);

/// The name of the drum set a program (0-127) selects on a Rhythm Channel, or nullptr if it selects none.
const char* drumSetName (int program);

/// What a note sounds in the drum set of a program (Appendix B): the instrument, "no sound", or nullptr for a note
/// the appendix does not list. A program that selects no drum set sounds the Standard Set.
const char* percussionName (int drumSet, int note);

} // namespace scope::gm2
