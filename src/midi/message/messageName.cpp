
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
