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

#include "midi/message/message.h"
#include "midi/packet.h"

namespace scope
{

/**
 * @brief The zero-based group a packet carries, if it has one. Utility and stream packets have no group.
 */
std::optional<int> groupOf (const Packet& packet);

/**
 * @brief The zero-based channel a packet carries, if it has one: a MIDI 1 or MIDI 2 channel voice packet's
 * channel, or a flex data packet's channel when it is channel-addressed.
 */
std::optional<int> channelOf (const Packet& packet);

/**
 * @brief The zero-based group a message carries, if it has one. Stream text messages have no group.
 */
std::optional<int> groupOf (const Message& message);

/**
 * @brief The zero-based channel a message carries, if it has one: a channel-addressed flex data text message's
 * channel, or a MIDI-CI or Property Exchange message's device ID when it is 0-15.
 */
std::optional<int> channelOf (const Message& message);

/// Where a record is addressed: its zero-based group and channel, each only if it carries one.
struct Address
{
    std::optional<int> group;
    std::optional<int> channel;
};

/// A packet's groupOf () and channelOf () together.
Address addressOf (const Packet& packet);

/// A message's groupOf () and channelOf () together.
Address addressOf (const Message& message);

} // namespace scope
