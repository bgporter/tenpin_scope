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

#include "midi/check/specProblem.h"
#include "midi/message/message.h"

namespace scope
{

/**
 * @brief Every spec problem in a MIDI-CI message (M2-101, and M2-102 for Profiles): in the header all of them share,
 * and in the fields of a Discovery, management or Profile Configuration message. The fields of Property Exchange and
 * Process Inquiry messages are not checked here. None for a message that is not MIDI-CI.
 *
 * Each message is judged on its own, so rules about replies matching what was asked are not checked. A version later
 * than the one described here may define what is reserved now and append fields, so neither is a problem in one.
 */
SpecProblems ciSpecProblems (const Message& message);

} // namespace scope
