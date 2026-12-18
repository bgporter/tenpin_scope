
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

#include <map>
#include <tuple>
#include <utility>

#include "assembler.h"

namespace scope
{

/**
 * @brief Joins flex data text and stream text packets into TextMessages.
 *
 * Flex data text is keyed by group, channel, status bank and status; stream text by status and function block
 * number. A Start or Complete packet discards any unfinished text with the same key; only cutOff () emits one.
 */
class TextAssembler
{
public:
    void process (const Packet& packet, const EmitMessage& emit);
    /// Emits each text in progress as incomplete and forgets it: nothing more is added to it.
    void cutOff (const EmitMessage& emit);
    void reset ()
    {
        flexInProgress.clear ();
        streamInProgress.clear ();
    }

private:
    void processFlex (const Packet& packet, const EmitMessage& emit);
    void processStream (const Packet& packet, const EmitMessage& emit);

    using FlexKey   = std::tuple<int, int, int, int>; // group, channel, status bank, status
    using StreamKey = std::pair<int, int>;            // status, function block number
    std::map<FlexKey, MessageInProgress> flexInProgress;
    std::map<StreamKey, MessageInProgress> streamInProgress;
};

} // namespace scope
