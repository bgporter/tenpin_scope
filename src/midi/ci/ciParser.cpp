
/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to so, subject to the following conditions:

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

#include <JuceHeader.h>

#include "ciParser.h"

namespace scope
{
std::optional<Message> classifyCi (const Message& sysex7)
{
    if (sysex7.type != MessageType::sysex7 || sysex7.incomplete || !CiMessage::isCi (sysex7.payload))
        return std::nullopt;
    Message ci { sysex7 };
    ci.type = MessageType::ci;
    return ci;
}
} // namespace scope

#if RUN_UNIT_TESTS
#include "midi/assembly/sysex7Assembler.h"
#include "midi/ump/sysex7.h"
#include "management.h"
#include "profile.h"
#include "test/test_CiParser.inl"
#endif
