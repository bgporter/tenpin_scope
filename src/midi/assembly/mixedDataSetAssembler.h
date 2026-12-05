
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
#include <utility>

#include "assembler.h"

namespace scope
{

/**
 * @brief Joins Mixed Data Set header and payload packets into MixedDataSetMessages, one in progress per group
 * and MDS ID.
 *
 * A header that arrives while a message is in progress on the same group and MDS ID ends that message: it is
 * emitted with \c incomplete set. Payloads with no header in progress are ignored.
 */
class MixedDataSetAssembler
{
public:
    void process (const Packet& packet, const EmitMessage& emit);
    void reset () { inProgress.clear (); }

private:
    struct InProgress
    {
        MessageInProgress message;
        int numChunks { 0 };
        int numValidBytes { 0 };
        int chunksReceived { 0 };
    };
    using Key = std::pair<int, int>; // group, MDS ID
    std::map<Key, InProgress> inProgress;
};

} // namespace scope
