// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#pragma once

#include "midi/handler/messageHandler.h"

namespace scope
{
struct Capture;
}
class RowBuilder;
struct RenderSettings;

/**
 * @brief Renders into a Row the fields of an assembled message (sysex, mixed data set, text or a joined
 * Property Exchange message).
 */
class EventListViewMsgHandler : public scope::MessageHandler
{
public:
    explicit EventListViewMsgHandler (const scope::Capture& theCapture);
    ~EventListViewMsgHandler () override;

    using scope::MessageHandler::handle;
    Handler::Result handle (const scope::Message& m, void* ctx) override;

private:
    Handler::Result preDispatch (const scope::Message& m) override;

    Handler::Result onSysex7Message (const scope::Sysex7Message& m) override;
    Handler::Result onSysex8Message (const scope::Sysex8Message& m) override;
    Handler::Result onMixedDataSetMessage (const scope::MixedDataSetMessage& m) override;
    Handler::Result onFlexDataTextMessage (const scope::TextMessage& m) override;
    Handler::Result onStreamTextMessage (const scope::TextMessage& m) override;
    Handler::Result onPeMessage (const scope::PeMessage& m) override;

    /// Adds the payload bytes, up to the configured maximum.
    void addData (std::span<const uint8_t> bytes);

    const scope::Capture& capture;
    // Set only while handle () runs.
    RowBuilder* row { nullptr };
    const RenderSettings* settings { nullptr };
};
