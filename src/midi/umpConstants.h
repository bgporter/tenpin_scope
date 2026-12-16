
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

#include <cstdint>

/// UMP message types, status values and field enums, shared by every packet type.

namespace MessageTypes
{
constexpr int utility           = 0x0;
constexpr int systemCommon      = 0x1;
constexpr int midi1ChannelVoice = 0x2;
constexpr int sysex7            = 0x3;
constexpr int midi2ChannelVoice = 0x4;
constexpr int sysex8            = 0x5;
constexpr int reserved_6        = 0x6;
constexpr int reserved_7        = 0x7;
constexpr int reserved_8        = 0x8;
constexpr int reserved_9        = 0x9;
constexpr int reserved_a        = 0xa;
constexpr int reserved_b        = 0xb;
constexpr int reserved_c        = 0xc;
constexpr int flexData          = 0xd;
constexpr int reserved_e        = 0xe;
constexpr int stream            = 0xf;
} // namespace MessageTypes

namespace UmpValues
{

namespace Utility
{
constexpr int noop                          = 0x0;
constexpr int jrClock                       = 0x1;
constexpr int jrTimestamp                   = 0x2;
constexpr int deltaClockstampTPQ            = 0x3;
constexpr int deltaClockstampSinceLastEvent = 0x4;
} // namespace Utility

namespace ChannelVoice
{
/// @brief Channel voice status values
constexpr int registeredPerNoteController  = 0x0;
constexpr int assignablePerNoteController  = 0x1;
constexpr int registeredController         = 0x2;
constexpr int assignableController         = 0x3;
constexpr int relativeRegisteredController = 0x4;
constexpr int relativeAssignableController = 0x5;
constexpr int perNotePitchBend             = 0x6;
constexpr int noteOff                      = 0x8;
constexpr int noteOn                       = 0x9;
constexpr int polyPressure                 = 0xA;
constexpr int controlChange                = 0xB;
constexpr int programChange                = 0xC;
constexpr int channelPressure              = 0xD;
constexpr int pitchBend                    = 0xE;
constexpr int perNoteManagement            = 0xF;
/// A MIDI 2.0 note's attribute type whose attribute is its pitch: 7 bits of note number, 9 of fraction.
constexpr int pitch79AttributeType         = 0x3;
} // namespace ChannelVoice

/// @brief  @brief UMP common realtime message status values
namespace SystemCommon
{
// constexpr int reserved            = 0xF0;
// constexpr int reserved2           = 0xF4;
// constexpr int reserved3           = 0xF5;
// constexpr int reserved4           = 0xF7;
// constexpr int reserved5           = 0xF9;

constexpr int midiTimeCode        = 0xF1;
constexpr int songPositionPointer = 0xF2;
constexpr int songSelect          = 0xF3;
constexpr int tuneRequest         = 0xF6;
constexpr int timingClock         = 0xF8;
constexpr int start               = 0xFA;
constexpr int continue_           = 0xFB;
constexpr int stop                = 0xFC;
constexpr int activeSensing       = 0xFE;
constexpr int systemReset         = 0xFF;
} // namespace SystemCommon
} // namespace UmpValues

enum class MtcMessageType
{
    frameCountLsb    = 0,
    frameCountMsb    = 1,
    secondsCountLsb  = 2,
    secondsCountMsb  = 3,
    minutesCountLsb  = 4,
    minutesCountMsb  = 5,
    hoursCountLsb    = 6,
    hoursAndSmpteType = 7,
};

enum class SysexStatus
{
    complete   = 0,
    start      = 1,
    continue_  = 2,
    end        = 3,
    mdsHeader  = 8,
    mdsPayload = 9,
};

namespace StreamStatus
{
constexpr int endpointDiscovery             = 0x00;
constexpr int endpointInfoNotification      = 0x01;
constexpr int deviceIdentityNotification    = 0x02;
constexpr int endpointNameNotification      = 0x03;
constexpr int productInstanceId             = 0x04;
constexpr int streamConfigRequest           = 0x05;
constexpr int streamConfigNotification      = 0x06;
constexpr int functionBlockDiscovery        = 0x10;
constexpr int functionBlockInfoNotification = 0x11;
constexpr int functionBlockNameNotification = 0x12;
constexpr int startOfClip                   = 0x20;
constexpr int endOfClip                     = 0x21;
} // namespace StreamStatus

enum class StreamFormat
{
    complete  = 0,
    start     = 1,
    continue_ = 2,
    end       = 3,
};

enum class FlexDataFormat
{
    complete  = 0,
    start     = 1,
    continue_ = 2,
    end       = 3,
};

enum class FlexDataAddress
{
    channel = 0,
    group   = 1,
};

enum class FlexDataStatusBank
{
    setupAndPerformance = 0x00,
    metadataText        = 0x01,
    performanceText     = 0x02,
};

enum class SetupAndPerformanceStatus
{
    setTempo         = 0x00,
    setTimeSignature = 0x01,
    setMetronome     = 0x02,
    setKeySignature  = 0x05,
    setChord         = 0x06,
};

enum class ChordType : uint8_t
{
    noChord           = 0x00,
    major             = 0x01,
    major6th          = 0x02,
    major7th          = 0x03,
    major9th          = 0x04,
    major11th         = 0x05,
    major13th         = 0x06,
    minor             = 0x07,
    minor6th          = 0x08,
    minor7th          = 0x09,
    minor9th          = 0x0A,
    minor11th         = 0x0B,
    minor13th         = 0x0C,
    dominant          = 0x0D,
    dominant9th       = 0x0E,
    dominant11th      = 0x0F,
    dominant13th      = 0x10,
    augmented         = 0x11,
    augmented7th      = 0x12,
    diminished        = 0x13,
    diminished7th     = 0x14,
    halfDiminished    = 0x15,
    majorMinor        = 0x16,
    pedal             = 0x17,
    power             = 0x18,
    suspended2nd      = 0x19,
    suspended4th      = 0x1A,
    sevenSuspended4th = 0x1B,
};

enum class AlterationType : uint8_t
{
    none     = 0,
    add      = 1,
    subtract = 2,
    raise    = 3,
    lower    = 4,
};

enum class MetadataTextStatus : uint8_t
{
    unknown               = 0x00,
    projectName           = 0x01,
    compositionName       = 0x02,
    midiClipName          = 0x03,
    copyrightNotice       = 0x04,
    composerName          = 0x05,
    lyricistName          = 0x06,
    arrangerName          = 0x07,
    publisherName         = 0x08,
    primaryPerformer      = 0x09,
    accompanyingPerformer = 0x0A,
    recordingDate         = 0x0B,
    recordingLocation     = 0x0C,
};

enum class PerformanceTextStatus : uint8_t
{
    unknown        = 0x00,
    lyrics         = 0x01,
    lyricsLanguage = 0x02,
    ruby           = 0x03,
    rubyLanguage   = 0x04,
};

enum class TonicNote
{
    unknown = 0x0,
    a       = 0x1,
    b       = 0x2,
    c       = 0x3,
    d       = 0x4,
    e       = 0x5,
    f       = 0x6,
    g       = 0x7,
};
