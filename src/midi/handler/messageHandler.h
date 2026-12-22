// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
