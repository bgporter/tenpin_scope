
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
