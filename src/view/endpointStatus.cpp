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

#include "endpointStatus.h"

EndpointDirection effectiveDirection (bool receiveAlive, bool sendAlive, bool seenReceiving, bool seenSending)
{
    const bool alive    = receiveAlive || sendAlive;
    const bool receives = alive ? receiveAlive : seenReceiving;
    const bool sends    = alive ? sendAlive : seenSending;
    if (receives && sends)
        return EndpointDirection::receiveAndSend;
    if (receives)
        return EndpointDirection::receiveOnly;
    if (sends)
        return EndpointDirection::sendOnly;
    return EndpointDirection::unknown;
}

namespace
{
juce::String directionText (EndpointDirection direction)
{
    switch (direction)
    {
        case EndpointDirection::receiveOnly: return "Receive only";
        case EndpointDirection::sendOnly: return "Send only";
        case EndpointDirection::receiveAndSend: return "Receive and send";
        case EndpointDirection::unknown: break;
    }
    return {};
}

juce::String protocolText (const EndpointStatus& status)
{
    return status.midi1 ? "MIDI 1.0" : "MIDI 2.0";
}
} // namespace

juce::String endpointStatusText (const EndpointStatus& status)
{
    if (!status.published)
        return "Not published";
    juce::StringArray parts { protocolText (status) };
    const bool muted = status.muted || status.mutedBySolo;
    if (status.disconnected)
        parts.add ("Disconnected");
    else if (muted)
    {
        parts.add (status.muted ? "Muted" : status.paused ? "Muted" : "Muted by solo");
        // muted by a solo and paused: the dimmed M shows why, and there is no room for both
        if (status.paused && status.muted)
            parts.add ("Paused");
    }
    else if (status.paused)
        parts.add ("Paused");
    else
        parts.add (directionText (status.direction));
    parts.removeEmptyStrings ();
    return parts.joinIntoString (juce::String::fromUTF8 (" \xc2\xb7 "));
}

bool showsReceived (EndpointDirection direction)
{
    return direction != EndpointDirection::sendOnly;
}

bool showsSent (EndpointDirection direction)
{
    return direction != EndpointDirection::receiveOnly;
}

juce::String endpointDescription (const EndpointStatus& status)
{
    if (!status.published)
        return "Not published";
    juce::StringArray parts { protocolText (status) };
    if (status.disconnected)
        parts.add ("disconnected");
    parts.add (directionText (status.direction).toLowerCase ());
    if (status.muted)
        parts.add ("muted");
    else if (status.mutedBySolo)
        parts.add ("muted by solo");
    if (status.paused)
        parts.add ("paused");
    if (showsReceived (status.direction))
        parts.add ("received " + juce::String (status.received));
    if (showsSent (status.direction))
        parts.add ("sent " + juce::String (status.sent));
    parts.removeEmptyStrings ();
    return parts.joinIntoString (", ");
}

#if RUN_UNIT_TESTS
#include "test/test_EndpointStatus.inl"
#endif
