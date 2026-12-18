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

#include <string>
#include <vector>

#include "midi/packet.h"

namespace scope
{

/**
 * @brief One way a packet breaks a rule of the UMP format: a reserved bit that is set, or a field holding a value it
 * may not hold.
 */
struct UmpSpecProblem
{
    /// The offending bits, word for word.
    Packet::Words bits {};
    /// What is wrong, in a few words: "reserved bits set".
    std::string what;
    /// The section of M2-104 with the rule, such as "7.6".
    std::string section;
};

/**
 * @brief Every spec problem in a packet's words; empty if there is none. Each packet is judged on its own, so rules
 * about the order of packets are not checked. Message types whose fields are not yet checked report nothing.
 */
std::vector<UmpSpecProblem> umpSpecProblems (const Packet& packet);

} // namespace scope
