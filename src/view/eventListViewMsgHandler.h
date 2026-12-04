
/*
 MIT License

 Copyright (c) 2026 Brett g Porter

 Permission is hereby granted, free of charge, to any person obtaining a copy
 of this software and associated documentation files (the "Software"), to deal
 in the Software without restriction, including without limitation the rights
 to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 copies of the Software, and to permit persons to whom the Software is
 furnished to so, subject to the following conditions:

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

#include "midi/handler/messageHandler.h"
#include "model/appContext.h"
#include "model/persistentContext.h"

class EventView;

/**
 * @brief Fills an EventView with the fields of an assembled message (sysex, mixed data set, text or a joined
 * Property Exchange message).
 */
class EventListViewMsgHandler : public scope::MessageHandler
{
public:
    EventListViewMsgHandler (AppContext& theAppContext);
    ~EventListViewMsgHandler () override;

    using scope::MessageHandler::handle;
    Handler::Result handle (const scope::Message& m, void* ctx) override;

private:
    Handler::Result preDispatch (const scope::Message& m) override;
    Handler::Result postDispatch (const scope::Message& m, Handler::Result pendingResult) override;

    Handler::Result onSysex7Message (const scope::Sysex7Message& m) override;
    Handler::Result onSysex8Message (const scope::Sysex8Message& m) override;
    Handler::Result onMixedDataSetMessage (const scope::MixedDataSetMessage& m) override;
    Handler::Result onFlexDataTextMessage (const scope::TextMessage& m) override;
    Handler::Result onStreamTextMessage (const scope::TextMessage& m) override;
    Handler::Result onPeMessage (const scope::PeMessage& m) override;

    /// Adds a PE message's body: compact JSON cut to a line, or a summary of non-JSON or undecodable data.
    void addPeBody (const scope::PeMessage& m);

    /// Adds the payload bytes, up to the configured maximum.
    void addData (std::span<const uint8_t> bytes);

    AppContext appContext;
    PersistentContext pc;
    EventView* eventView { nullptr };
    int currentWidth { 0 };
};
