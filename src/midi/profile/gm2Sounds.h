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
