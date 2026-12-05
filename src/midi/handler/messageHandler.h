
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

#include "midi/handler/handlerResult.h"
#include "midi/ci/peMessage.h"
#include "midi/message/message.h"

namespace scope
{

/**
 * @brief Base class for code that acts on messages (other than MIDI-CI) by type.
 *
 * A hook that returns notHandled (the default) falls back to onMessage (); the two text hooks fall back to
 * onTextMessage () first.
 */
class MessageHandler
{
public:
    virtual ~MessageHandler () = default;

    Handler::Result handle (const Message& message);
    virtual Handler::Result handle (const Message& message, void* /*ctx*/) { return handle (message); }

protected:
    Handler::Result defaultResult { Handler::Result::notHandled };

    virtual Handler::Result preDispatch (const Message&) { return Handler::Result::ok; }
    virtual Handler::Result postDispatch (const Message&, Handler::Result pendingResult) { return pendingResult; }

    virtual Handler::Result onSysex7Message (const Sysex7Message&) { return defaultResult; }
    virtual Handler::Result onSysex8Message (const Sysex8Message&) { return defaultResult; }
    virtual Handler::Result onMixedDataSetMessage (const MixedDataSetMessage&) { return defaultResult; }
    virtual Handler::Result onFlexDataTextMessage (const TextMessage&) { return defaultResult; }
    virtual Handler::Result onStreamTextMessage (const TextMessage&) { return defaultResult; }
    virtual Handler::Result onTextMessage (const TextMessage&) { return defaultResult; }
    virtual Handler::Result onPeMessage (const PeMessage&) { return defaultResult; }
    virtual Handler::Result onMessage (const Message&) { return defaultResult; }
};

} // namespace scope
