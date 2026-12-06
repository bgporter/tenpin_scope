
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

#include <algorithm>
#include <string_view>
#include <vector>

#include "midi/packet.h"
#include "midi/midiTypes.h"

namespace scope
{

/// UMP message type 0xF: UMP stream messages (endpoint and function block discovery, clips).
struct Stream : public Packet
{
    explicit Stream (const Packet& p)
    : Packet (p)
    {
    }

    SCOPE_FIELD (StreamFormat, format, 0, 2, 26)
    SCOPE_FIELD (int, status, 0, 10, 16)

protected:
    Stream (StreamFormat theFormat, int theStatus)
    {
        messageType (MessageTypes::stream);
        format (theFormat);
        status (theStatus);
    }
};

struct EndpointDiscovery : public Stream
{
    explicit EndpointDiscovery (const Packet& p)
    : Stream (p)
    {
    }
    EndpointDiscovery (int theUmpVersionMajor, int theUmpVersionMinor, bool theRequestEndpointInfo, bool theRequestDeviceIdentity, bool theRequestEndpointName, bool theRequestProductInstanceId, bool theRequestStreamConfig)
    : Stream (StreamFormat::complete, StreamStatus::endpointDiscovery)
    {
        umpVersionMajor (theUmpVersionMajor);
        umpVersionMinor (theUmpVersionMinor);
        requestEndpointInfo (theRequestEndpointInfo);
        requestDeviceIdentity (theRequestDeviceIdentity);
        requestEndpointName (theRequestEndpointName);
        requestProductInstanceId (theRequestProductInstanceId);
        requestStreamConfig (theRequestStreamConfig);
    }

    SCOPE_FIELD (int, umpVersionMajor, 0, 8, 8)
    SCOPE_FIELD (int, umpVersionMinor, 0, 8, 0)
    SCOPE_FIELD (bool, requestEndpointInfo, 1, 1, 0)
    SCOPE_FIELD (bool, requestDeviceIdentity, 1, 1, 1)
    SCOPE_FIELD (bool, requestEndpointName, 1, 1, 2)
    SCOPE_FIELD (bool, requestProductInstanceId, 1, 1, 3)
    SCOPE_FIELD (bool, requestStreamConfig, 1, 1, 4)
};

struct EndpointInfoNotification : public Stream
{
    explicit EndpointInfoNotification (const Packet& p)
    : Stream (p)
    {
    }
    EndpointInfoNotification (int theUmpVersionMajor, int theUmpVersionMinor, bool theStaticFunctionBlocks, int theNumFunctionBlocks, bool theMidi2Protocol, bool theMidi1Protocol, bool theRxJrTimestamp, bool theTxJrTimestamp)
    : Stream (StreamFormat::complete, StreamStatus::endpointInfoNotification)
    {
        umpVersionMajor (theUmpVersionMajor);
        umpVersionMinor (theUmpVersionMinor);
        staticFunctionBlocks (theStaticFunctionBlocks);
        numFunctionBlocks (theNumFunctionBlocks);
        midi2Protocol (theMidi2Protocol);
        midi1Protocol (theMidi1Protocol);
        rxJrTimestamp (theRxJrTimestamp);
        txJrTimestamp (theTxJrTimestamp);
    }

    SCOPE_FIELD (int, umpVersionMajor, 0, 8, 8)
    SCOPE_FIELD (int, umpVersionMinor, 0, 8, 0)
    SCOPE_FIELD (bool, staticFunctionBlocks, 1, 1, 31)
    SCOPE_FIELD (int, numFunctionBlocks, 1, 7, 24)
    SCOPE_FIELD (bool, midi2Protocol, 1, 1, 9)
    SCOPE_FIELD (bool, midi1Protocol, 1, 1, 8)
    SCOPE_FIELD (bool, rxJrTimestamp, 1, 1, 1)
    SCOPE_FIELD (bool, txJrTimestamp, 1, 1, 0)
};

struct DeviceIdentityNotification : public Stream
{
    explicit DeviceIdentityNotification (const Packet& p)
    : Stream (p)
    {
    }
    DeviceIdentityNotification (MidiByte theMfrId1, MidiByte theMfrId2, MidiByte theMfrId3, MidiWord theDeviceFamily,
                                MidiWord theModelNumber, MidiByte theSwRev1, MidiByte theSwRev2, MidiByte theSwRev3,
                                MidiByte theSwRev4)
    : Stream (StreamFormat::complete, StreamStatus::deviceIdentityNotification)
    {
        mfrId1 (theMfrId1);
        mfrId2 (theMfrId2);
        mfrId3 (theMfrId3);
        deviceFamily (theDeviceFamily);
        modelNumber (theModelNumber);
        swRev1 (theSwRev1);
        swRev2 (theSwRev2);
        swRev3 (theSwRev3);
        swRev4 (theSwRev4);
    }

    SCOPE_FIELD (int, mfrId1, 1, 7, 16)
    SCOPE_FIELD (int, mfrId2, 1, 7, 8)
    SCOPE_FIELD (int, mfrId3, 1, 7, 0)
    SCOPE_FIELD (int, swRev1, 3, 7, 24)
    SCOPE_FIELD (int, swRev2, 3, 7, 16)
    SCOPE_FIELD (int, swRev3, 3, 7, 8)
    SCOPE_FIELD (int, swRev4, 3, 7, 0)

    /// 14-bit device family, sent LSB first.
    int deviceFamily () const { return (familyMsb () << 7) | familyLsb (); }
    void deviceFamily (int value)
    {
        familyLsb (value & 0x7F);
        familyMsb ((value >> 7) & 0x7F);
    }

    /// 14-bit model number, sent LSB first.
    int modelNumber () const { return (modelMsb () << 7) | modelLsb (); }
    void modelNumber (int value)
    {
        modelLsb (value & 0x7F);
        modelMsb ((value >> 7) & 0x7F);
    }

private:
    SCOPE_FIELD (int, familyLsb, 2, 7, 24)
    SCOPE_FIELD (int, familyMsb, 2, 7, 16)
    SCOPE_FIELD (int, modelLsb, 2, 7, 8)
    SCOPE_FIELD (int, modelMsb, 2, 7, 0)
};

struct StreamConfigurationRequest : public Stream
{
    explicit StreamConfigurationRequest (const Packet& p)
    : Stream (p)
    {
    }
    StreamConfigurationRequest (int theProtocol, bool theRxJrTimestamp, bool theTxJrTimestamp)
    : Stream (StreamFormat::complete, StreamStatus::streamConfigRequest)
    {
        protocol (theProtocol);
        rxJrTimestamp (theRxJrTimestamp);
        txJrTimestamp (theTxJrTimestamp);
    }

    SCOPE_FIELD (int, protocol, 0, 8, 8)
    SCOPE_FIELD (bool, rxJrTimestamp, 0, 1, 1)
    SCOPE_FIELD (bool, txJrTimestamp, 0, 1, 0)
};

struct StreamConfigurationNotification : public Stream
{
    explicit StreamConfigurationNotification (const Packet& p)
    : Stream (p)
    {
    }
    StreamConfigurationNotification (int theProtocol, bool theRxJrTimestamp, bool theTxJrTimestamp)
    : Stream (StreamFormat::complete, StreamStatus::streamConfigNotification)
    {
        protocol (theProtocol);
        rxJrTimestamp (theRxJrTimestamp);
        txJrTimestamp (theTxJrTimestamp);
    }

    SCOPE_FIELD (int, protocol, 0, 8, 8)
    SCOPE_FIELD (bool, rxJrTimestamp, 0, 1, 1)
    SCOPE_FIELD (bool, txJrTimestamp, 0, 1, 0)
};

struct FunctionBlockDiscovery : public Stream
{
    explicit FunctionBlockDiscovery (const Packet& p)
    : Stream (p)
    {
    }
    FunctionBlockDiscovery (int theFunctionBlockNumber, bool theRequestInfo, bool theRequestName)
    : Stream (StreamFormat::complete, StreamStatus::functionBlockDiscovery)
    {
        functionBlockNumber (theFunctionBlockNumber);
        requestInfo (theRequestInfo);
        requestName (theRequestName);
    }

    SCOPE_FIELD (int, functionBlockNumber, 0, 8, 8)
    SCOPE_FIELD (bool, requestInfo, 0, 1, 0)
    SCOPE_FIELD (bool, requestName, 0, 1, 1)
};

struct FunctionBlockInfoNotification : public Stream
{
    explicit FunctionBlockInfoNotification (const Packet& p)
    : Stream (p)
    {
    }
    FunctionBlockInfoNotification (bool theActive, int theFunctionBlockNumber, int theUiHint, int theMidi1, int theDirection, int theFirstGroup, int theNumGroups, int theMidiCiVersion, int theMaxSysex8Streams)
    : Stream (StreamFormat::complete, StreamStatus::functionBlockInfoNotification)
    {
        active (theActive);
        functionBlockNumber (theFunctionBlockNumber);
        uiHint (theUiHint);
        midi1 (theMidi1);
        direction (theDirection);
        firstGroup (theFirstGroup);
        numGroups (theNumGroups);
        midiCiVersion (theMidiCiVersion);
        maxSysex8Streams (theMaxSysex8Streams);
    }

    SCOPE_FIELD (bool, active, 0, 1, 15)
    SCOPE_FIELD (int, functionBlockNumber, 0, 7, 8)
    // word 0 bits 7-6 are reserved
    SCOPE_FIELD (int, uiHint, 0, 2, 4)
    SCOPE_FIELD (int, midi1, 0, 2, 2)
    SCOPE_FIELD (int, direction, 0, 2, 0)
    SCOPE_FIELD (int, firstGroup, 1, 8, 24)
    SCOPE_FIELD (int, numGroups, 1, 8, 16)
    /// The MIDI-CI message version/format the block supports: 0 means none or unknown, 1 is MIDI-CI 1.1, 2 is 1.2.
    SCOPE_FIELD (int, midiCiVersion, 1, 8, 8)
    SCOPE_FIELD (int, maxSysex8Streams, 1, 8, 0)
};

struct StartOfClip : public Stream
{
    explicit StartOfClip (const Packet& p)
    : Stream (p)
    {
    }
    StartOfClip ()
    : Stream (StreamFormat::complete, StreamStatus::startOfClip)
    {
    }
};

struct EndOfClip : public Stream
{
    explicit EndOfClip (const Packet& p)
    : Stream (p)
    {
    }
    EndOfClip ()
    : Stream (StreamFormat::complete, StreamStatus::endOfClip)
    {
    }
};

/**
 * @brief One packet of an endpoint name, product instance ID or function block name notification.
 *
 * Per UMP 1.1 (sections 7.1.6, 7.1.7 and 7.1.10), endpoint name and product instance ID text starts at byte 2,
 * giving 14 bytes per packet. A function block name carries the block number in byte 2 and its text starts at
 * byte 3, giving 13 bytes per packet.
 */
struct StreamText : public Stream
{
    /// The most text bytes any stream text packet carries.
    static constexpr int maxBytes = 14;

    /// Text bytes per packet for a stream text status.
    static constexpr int textSize (int theStatus)
    {
        return theStatus == StreamStatus::functionBlockNameNotification ? 13 : 14;
    }

    explicit StreamText (const Packet& p)
    : Stream (p)
    {
    }

    StreamText (StreamFormat theFormat, int theStatus, int theFunctionBlockNumber, const uint8_t* data, int count)
    : Stream (theFormat, theStatus)
    {
        if (isFunctionBlockName ())
            byte (2, static_cast<uint8_t> (theFunctionBlockNumber));
        for (int i = 0; i < std::min (count, textSize ()); ++i)
            byte (textOffset () + i, data[i]);
    }

    bool isFunctionBlockName () const { return status () == StreamStatus::functionBlockNameNotification; }

    /// The function block a name belongs to; 0 for endpoint name and product instance ID.
    int functionBlockNumber () const { return isFunctionBlockName () ? byte (2) : 0; }

    /// Text bytes this packet can carry.
    int textSize () const { return textSize (status ()); }

    /// Text byte \c index (0 to textSize () - 1); unused bytes and indexes past the end are zero.
    uint8_t operator[] (int index) const
    {
        return (index >= 0 && index < textSize ()) ? byte (textOffset () + index) : uint8_t { 0 };
    }

private:
    int textOffset () const { return isFunctionBlockName () ? 3 : 2; }
};

/// Splits UTF-8 text into stream text packets (Complete, or Start / Continue... / End).
inline std::vector<StreamText> makeStreamTextPackets (int theStatus, int theFunctionBlockNumber,
                                                      std::string_view utf8Text)
{
    std::vector<StreamText> packets;
    const auto* data = reinterpret_cast<const uint8_t*> (utf8Text.data ());
    const int total  = static_cast<int> (utf8Text.size ());
    if (total == 0)
    {
        packets.emplace_back (StreamFormat::complete, theStatus, theFunctionBlockNumber, nullptr, 0);
        return packets;
    }
    const int perPacket  = StreamText::textSize (theStatus);
    const int numPackets = (total + perPacket - 1) / perPacket;
    for (int p = 0; p < numPackets; ++p)
    {
        StreamFormat fmt;
        if (numPackets == 1)
            fmt = StreamFormat::complete;
        else if (p == 0)
            fmt = StreamFormat::start;
        else if (p == numPackets - 1)
            fmt = StreamFormat::end;
        else
            fmt = StreamFormat::continue_;
        const int offset = p * perPacket;
        packets.emplace_back (fmt, theStatus, theFunctionBlockNumber, data + offset,
                              std::min (perPacket, total - offset));
    }
    return packets;
}

} // namespace scope
