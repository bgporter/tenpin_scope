// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
