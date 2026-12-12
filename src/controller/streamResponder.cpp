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


#include "streamResponder.h"

#include "midi/ump/stream.h"
#include "model/appEndpointSettings.h"

namespace
{
/// The Stream Configuration protocol value for the MIDI 2.0 protocol (M2-104-UM §7.1.8).
constexpr int kMidi2Protocol { 0x02 };
/// A Function Block Discovery for every block.
constexpr int kAllBlocks { 0xFF };

void append (std::vector<scope::Packet>& out, const std::vector<scope::StreamText>& texts)
{
    out.insert (out.end (), texts.begin (), texts.end ());
}

void appendText (std::vector<scope::Packet>& out, int status, int block, const juce::String& text)
{
    append (out, scope::makeStreamTextPackets (status, block, text.toStdString ()));
}
} // namespace

StreamResponder::StreamResponder (StreamDescription theSelf)
: self { std::move (theSelf) }
{
}

std::vector<scope::Packet> StreamResponder::answer (const scope::Packet& received) const
{
    using namespace scope;
    std::vector<Packet> out;
    if (received.messageType () != MessageTypes::stream)
        return out;
    const auto config = [&] { out.push_back (StreamConfigurationNotification (kMidi2Protocol, false, false)); };

    switch (Stream (received).status ())
    {
        case StreamStatus::endpointDiscovery:
        {
            const EndpointDiscovery discovery { received };
            if (discovery.requestEndpointInfo ())
                out.push_back (EndpointInfoNotification (1, 1, true, 1, true, false, false, false));
            if (discovery.requestDeviceIdentity ())
            {
                const auto& id = self.identity;
                out.push_back (DeviceIdentityNotification (id.manufacturer[0], id.manufacturer[1], id.manufacturer[2],
                                                           id.family, id.model, id.revision[0], id.revision[1],
                                                           id.revision[2], id.revision[3]));
            }
            if (discovery.requestEndpointName ())
                appendText (out, StreamStatus::endpointNameNotification, 0,
                            appEndpoint::cutToBytes (self.name, appEndpoint::maxNameBytes));
            if (discovery.requestProductInstanceId ())
                appendText (out, StreamStatus::productInstanceId, 0, self.productInstanceId);
            if (discovery.requestStreamConfig ())
                config ();
            break;
        }
        case StreamStatus::functionBlockDiscovery:
        {
            const FunctionBlockDiscovery discovery { received };
            if (discovery.functionBlockNumber () != 0 && discovery.functionBlockNumber () != kAllBlocks)
                break;
            // active, sender and receiver, not MIDI 1.0, groups 1 to 16, MIDI-CI 1.2, no SysEx8 streams
            if (discovery.requestInfo ())
                out.push_back (FunctionBlockInfoNotification (true, 0, 3, 0, 3, 0, 16, 2, 0));
            if (discovery.requestName ())
                appendText (out, StreamStatus::functionBlockNameNotification, 0, appEndpoint::blockName (self.name));
            break;
        }
        // a switch is refused by restating what it has
        case StreamStatus::streamConfigRequest: config (); break;
        default: break;
    }
    return out;
}

#if RUN_UNIT_TESTS
#include "test/test_StreamResponder.inl"
#endif
