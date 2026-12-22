// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <JuceHeader.h>

#include "messageName.h"

#include <iterator>

#include "midi/ci/ciParser.h"
#include "midi/ci/peMessage.h"
#include "midi/umpConstants.h"

namespace scope
{
namespace
{
const char* flexTextName (int statusBank, int status)
{
    if (statusBank == static_cast<int> (FlexDataStatusBank::metadataText))
    {
        static const char* const names[] { "Unknown Text",      "Project Name",           "Composition Name",
                                           "MIDI Clip Name",    "Copyright Notice",       "Composer Name",
                                           "Lyricist Name",     "Arranger Name",          "Publisher Name",
                                           "Primary Performer", "Accompanying Performer", "Recording Date",
                                           "Recording Location" };
        if (status >= 0 && status < static_cast<int> (std::size (names)))
            return names[status];
    }
    else if (statusBank == static_cast<int> (FlexDataStatusBank::performanceText))
    {
        static const char* const names[] { "Unknown Text", "Lyrics", "Lyrics Language", "Ruby", "Ruby Language" };
        if (status >= 0 && status < static_cast<int> (std::size (names)))
            return names[status];
    }
    return "Flex Data Text";
}

const char* streamTextName (int status)
{
    switch (status)
    {
        case StreamStatus::endpointNameNotification: return "Endpoint Name";
        case StreamStatus::productInstanceId: return "Product Instance ID";
        case StreamStatus::functionBlockNameNotification: return "Function Block Name";
        default: return "Stream Text";
    }
}
} // namespace

const char* messageName (const Message& m)
{
    switch (m.type)
    {
        case MessageType::sysex7: return "Sysex7 Message";
        case MessageType::sysex8: return "Sysex8 Message";
        case MessageType::mixedDataSet: return "MDS Message";
        case MessageType::flexDataText:
        {
            const TextMessage t { m };
            return flexTextName (t.statusBank (), t.status ());
        }
        case MessageType::streamText: return streamTextName (TextMessage (m).status ());
        case MessageType::ci:
        {
            const auto* name = ciTypeName (CiMessage (m).ciType ());
            return name != nullptr ? name : "MIDI-CI Message";
        }
        case MessageType::propertyExchange: return peTypeName (PeMessage (m).ciType ());
    }
    return "Message";
}
} // namespace scope

#if RUN_UNIT_TESTS
#include "test/test_MessageName.inl"
#endif
