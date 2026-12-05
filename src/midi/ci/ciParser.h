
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

#include <optional>

#include "ciMessage.h"

namespace scope
{

/**
 * @brief Recognises a complete sysex7 message as MIDI-CI.
 *
 * Returns a copy of the message with type MessageType::ci, viewing the same payload and packet range, or nothing if
 * the message is not a complete sysex7 universal message with the MIDI-CI sub-ID and a full common header. The CI
 * message type (CiMessage::ciType) then selects the typed view to read it with.
 */
std::optional<Message> classifyCi (const Message& sysex7);

/// The display name of a MIDI-CI message type, e.g. "CI Discovery Inquiry", or nullptr for a type it doesn't know.
const char* ciTypeName (int ciType);

} // namespace scope
