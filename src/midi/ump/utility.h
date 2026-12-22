// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <algorithm>

#include "midi/packet.h"

namespace scope
{

/// UMP message type 0x0: utility messages (NOOP, jitter reduction, delta clockstamps).
struct Utility : public Packet
{
    explicit Utility (const Packet& p)
    : Packet (p)
    {
    }

    explicit Utility (int theStatus)
    {
        messageType (MessageTypes::utility);
        status (theStatus);
    }

    SCOPE_FIELD (int, status, 0, 4, 20)
};

struct NoOp : public Utility
{
    explicit NoOp (const Packet& p)
    : Utility (p)
    {
    }
    NoOp ()
    : Utility (UmpValues::Utility::noop)
    {
    }
};

/// Utility messages that carry a 16-bit tick value.
struct Utility16T : public Utility
{
    using Utility::Utility;
    SCOPE_FIELD (int, ticks, 0, 16, 0)

protected:
    Utility16T (int theStatus, int theTicks)
    : Utility (theStatus)
    {
        ticks (std::clamp (theTicks, 0, 0xFFFF));
    }
};

struct JrClock : public Utility16T
{
    explicit JrClock (const Packet& p)
    : Utility16T (p)
    {
    }
    explicit JrClock (int timestampTicks)
    : Utility16T (UmpValues::Utility::jrClock, timestampTicks)
    {
    }
};

struct JrTimestamp : public Utility16T
{
    explicit JrTimestamp (const Packet& p)
    : Utility16T (p)
    {
    }
    explicit JrTimestamp (int timestampTicks)
    : Utility16T (UmpValues::Utility::jrTimestamp, timestampTicks)
    {
    }
};

struct DeltaTicksPerQuarter : public Utility16T
{
    explicit DeltaTicksPerQuarter (const Packet& p)
    : Utility16T (p)
    {
    }
    explicit DeltaTicksPerQuarter (int ticksPerQuarter)
    : Utility16T (UmpValues::Utility::deltaClockstampTPQ, ticksPerQuarter)
    {
    }
};

struct DeltaTicksSinceLast : public Utility
{
    explicit DeltaTicksSinceLast (const Packet& p)
    : Utility (p)
    {
    }
    explicit DeltaTicksSinceLast (int ticksSinceLast)
    : Utility (UmpValues::Utility::deltaClockstampSinceLastEvent)
    {
        ticks (std::clamp (ticksSinceLast, 0, 0xFFFFF));
    }

    SCOPE_FIELD (int, ticks, 0, 20, 0)
};

} // namespace scope
