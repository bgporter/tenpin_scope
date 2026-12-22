// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include <memory>

#include "ciHandler.h"
#include "messageHandler.h"
#include "midi/capture/captureLog.h"
#include "packetHandler.h"

namespace scope
{

/// Routes records to the packet, message or CI handler by record kind and message type.
class Dispatcher
{
public:
    Dispatcher (std::unique_ptr<PacketHandler> packets, std::unique_ptr<MessageHandler> messages,
                std::unique_ptr<CiHandler> ci);

    Handler::Result dispatch (const CaptureLog& log, uint64_t sequence, void* ctx = nullptr);
    Handler::Result dispatch (const Packet& packet, void* ctx = nullptr);
    Handler::Result dispatch (const Message& message, void* ctx = nullptr);

private:
    std::unique_ptr<PacketHandler> packetHandler;
    std::unique_ptr<MessageHandler> messageHandler;
    std::unique_ptr<CiHandler> ciHandler;
};

} // namespace scope
