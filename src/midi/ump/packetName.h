// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include "midi/packet.h"

namespace scope
{

/// Display name for a packet, worked out from its message type and status bits.
const char* packetName (const Packet& packet);

} // namespace scope
