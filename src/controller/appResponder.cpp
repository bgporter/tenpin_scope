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

#include "appResponder.h"

AppResponder::AppResponder (Hooks theHooks, CiResponder theResponder)
: hooks { std::move (theHooks) }
, responder { std::move (theResponder) }
{
}

void AppResponder::receive (int endpointIndex, const scope::Packet& packet)
{
    assemblers[endpointIndex].process (packet,
                                       [&] (const scope::Message& m)
                                       {
                                           // the message only views the assembler's bytes: kept as a copy
                                           if (!m.incomplete && scope::CiMessage::isCi (m.payload))
                                               arrived.push_back ({ endpointIndex, m.group, { m.payload.begin (), m.payload.end () } });
                                       });
}

void AppResponder::answerAll ()
{
    // what the hooks do may send, and so hear more: that waits for the next pass
    const auto toAnswer = std::exchange (arrived, {});
    for (const auto& one : toAnswer)
    {
        const scope::Message message { scope::MessageType::ci, one.group, one.bytes };
        // on its own endpoint the app is that endpoint's Function Block 0; elsewhere it is no block of the device's
        const int block   = one.endpointIndex == ownEndpoint ? 0 : scope::CiDeviceId::functionBlock;
        const auto answer = responder.answer (message, appMuid (), block);
        // a collision's Invalidate goes out from the MUID it is about, before we drop it
        for (const auto& reply : answer.replies)
            if (hooks.reply)
                hooks.reply (one.endpointIndex, scope::Message { scope::MessageType::ci, reply.group, reply.bytes });
        if (answer.deviceLeft && hooks.deviceLeft)
            hooks.deviceLeft (*answer.deviceLeft);
        if (answer.deviceDiscovery && hooks.deviceDiscovered)
            hooks.deviceDiscovered (one.endpointIndex, scope::CiDiscoveryInquiry { message });
        if (answer.renewMuid)
        {
            renewAppMuid ();
            if (hooks.muidChanged)
                hooks.muidChanged ();
        }
    }
}

#if RUN_UNIT_TESTS
#include "midi/ci/management.h"
#include "test/test_AppResponder.inl"
#endif
