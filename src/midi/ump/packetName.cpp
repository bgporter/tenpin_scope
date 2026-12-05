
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

#include "packetName.h"

// clang-format off

namespace scope
{
namespace
{
    const char* utilityName (int status)
    {
        switch (status)
        {
            case UmpValues::Utility::noop:                          return "Utility: NoOp";
            case UmpValues::Utility::jrClock:                       return "Utility: JR Clock";
            case UmpValues::Utility::jrTimestamp:                   return "Utility: JR Timestamp";
            case UmpValues::Utility::deltaClockstampTPQ:            return "Utility: Delta Ticks Per Quarter";
            case UmpValues::Utility::deltaClockstampSinceLastEvent: return "Utility: Delta Ticks Since Last Event";
            default:                                                return "Utility";
        }
    }

    const char* systemCommonName (int status)
    {
        switch (status)
        {
            case UmpValues::SystemCommon::midiTimeCode:        return "System Common: MIDI Time Code";
            case UmpValues::SystemCommon::songPositionPointer: return "System Common: Song Position Pointer";
            case UmpValues::SystemCommon::songSelect:          return "System Common: Song Select";
            case UmpValues::SystemCommon::tuneRequest:         return "System Common: Tune Request";
            case UmpValues::SystemCommon::timingClock:         return "System Common: Timing Clock";
            case UmpValues::SystemCommon::start:               return "System Common: Start";
            case UmpValues::SystemCommon::continue_:           return "System Common: Continue";
            case UmpValues::SystemCommon::stop:                return "System Common: Stop";
            case UmpValues::SystemCommon::activeSensing:       return "System Common: Active Sensing";
            case UmpValues::SystemCommon::systemReset:         return "System Common: System Reset";
            default:                                           return "System Common";
        }
    }

    const char* midi1Name (int status)
    {
        namespace CV = UmpValues::ChannelVoice;
        switch (status)
        {
            case CV::noteOff:         return "MIDI 1 Note Off";
            case CV::noteOn:          return "MIDI 1 Note On";
            case CV::polyPressure:    return "MIDI 1 Poly Pressure";
            case CV::controlChange:   return "MIDI 1 Control Change";
            case CV::programChange:   return "MIDI 1 Program Change";
            case CV::channelPressure: return "MIDI 1 Channel Pressure";
            case CV::pitchBend:       return "MIDI 1 Pitch Bend";
            default:                  return "MIDI 1 Channel Voice";
        }
    }

    const char* midi2Name (int status)
    {
        namespace CV = UmpValues::ChannelVoice;
        switch (status)
        {
            case CV::registeredPerNoteController:  return "MIDI 2 Registered Per Note Controller";
            case CV::assignablePerNoteController:  return "MIDI 2 Assignable Per Note Controller";
            case CV::registeredController:         return "MIDI 2 Registered Controller";
            case CV::assignableController:         return "MIDI 2 Assignable Controller";
            case CV::relativeRegisteredController: return "MIDI 2 Relative Registered Controller";
            case CV::relativeAssignableController: return "MIDI 2 Relative Assignable Controller";
            case CV::perNotePitchBend:             return "MIDI 2 Per Note Pitch Bend";
            case CV::noteOff:                      return "MIDI 2 Note Off";
            case CV::noteOn:                       return "MIDI 2 Note On";
            case CV::polyPressure:                 return "MIDI 2 Poly Pressure";
            case CV::controlChange:                return "MIDI 2 Control Change";
            case CV::programChange:                return "MIDI 2 Program Change";
            case CV::channelPressure:              return "MIDI 2 Channel Pressure";
            case CV::pitchBend:                    return "MIDI 2 Pitch Bend";
            case CV::perNoteManagement:            return "MIDI 2 Per Note Management";
            default:                               return "MIDI 2 Channel Voice";
        }
    }

    const char* sysex8Name (int status)
    {
        if (status == static_cast<int> (SysexStatus::mdsHeader))
            return "MDS Header";
        if (status == static_cast<int> (SysexStatus::mdsPayload))
            return "MDS Payload";
        return "SysEx 8";
    }

    const char* flexDataName (int bank, int status)
    {
        switch (static_cast<FlexDataStatusBank> (bank))
        {
            case FlexDataStatusBank::setupAndPerformance:
                switch (static_cast<SetupAndPerformanceStatus> (status))
                {
                    case SetupAndPerformanceStatus::setTempo:         return "Flex Data: Set Tempo";
                    case SetupAndPerformanceStatus::setTimeSignature: return "Flex Data: Set Time Signature";
                    case SetupAndPerformanceStatus::setMetronome:     return "Flex Data: Set Metronome";
                    case SetupAndPerformanceStatus::setKeySignature:  return "Flex Data: Set Key Signature";
                    case SetupAndPerformanceStatus::setChord:         return "Flex Data: Set Chord";
                    default:                                          return "Flex Data";
                }
            case FlexDataStatusBank::metadataText:
                switch (static_cast<MetadataTextStatus> (status))
                {
                    case MetadataTextStatus::projectName:           return "Flex Data: Project Name";
                    case MetadataTextStatus::compositionName:       return "Flex Data: Composition Name";
                    case MetadataTextStatus::midiClipName:          return "Flex Data: MIDI Clip Name";
                    case MetadataTextStatus::copyrightNotice:       return "Flex Data: Copyright Notice";
                    case MetadataTextStatus::composerName:          return "Flex Data: Composer Name";
                    case MetadataTextStatus::lyricistName:          return "Flex Data: Lyricist Name";
                    case MetadataTextStatus::arrangerName:          return "Flex Data: Arranger Name";
                    case MetadataTextStatus::publisherName:         return "Flex Data: Publisher Name";
                    case MetadataTextStatus::primaryPerformer:      return "Flex Data: Primary Performer";
                    case MetadataTextStatus::accompanyingPerformer: return "Flex Data: Accompanying Performer";
                    case MetadataTextStatus::recordingDate:         return "Flex Data: Recording/Concert Date";
                    case MetadataTextStatus::recordingLocation:     return "Flex Data: Recording/Concert Location";
                    case MetadataTextStatus::unknown:
                    default:                                        return "Flex Data: Unknown Metadata Text";
                }
            case FlexDataStatusBank::performanceText:
                switch (static_cast<PerformanceTextStatus> (status))
                {
                    case PerformanceTextStatus::lyrics:         return "Flex Data: Lyrics";
                    case PerformanceTextStatus::lyricsLanguage: return "Flex Data: Lyrics Language";
                    case PerformanceTextStatus::ruby:           return "Flex Data: Ruby";
                    case PerformanceTextStatus::rubyLanguage:   return "Flex Data: Ruby Language";
                    case PerformanceTextStatus::unknown:
                    default:                                    return "Flex Data: Unknown Performance Text";
                }
            default:
                return "Flex Data";
        }
    }

    const char* streamName (int status)
    {
        switch (status)
        {
            case StreamStatus::endpointDiscovery:             return "Stream: Endpoint Discovery";
            case StreamStatus::endpointInfoNotification:      return "Stream: Endpoint Info Notification";
            case StreamStatus::deviceIdentityNotification:    return "Stream: Device Identity Notification";
            case StreamStatus::endpointNameNotification:      return "Stream: Endpoint Name Notification";
            case StreamStatus::productInstanceId:             return "Stream: Product Instance Id";
            case StreamStatus::streamConfigRequest:           return "Stream: Stream Configuration Request";
            case StreamStatus::streamConfigNotification:      return "Stream: Stream Configuration Notification";
            case StreamStatus::functionBlockDiscovery:        return "Stream: Function Block Discovery";
            case StreamStatus::functionBlockInfoNotification: return "Stream: Function Block Info Notification";
            case StreamStatus::functionBlockNameNotification: return "Stream: Function Block Name Notification";
            case StreamStatus::startOfClip:                   return "Stream: Start of Clip";
            case StreamStatus::endOfClip:                     return "Stream: End of Clip";
            default:                                          return "Stream";
        }
    }
} // namespace

const char* packetName (const Packet& packet)
{
    const auto w0 = packet.word (0);
    switch (packet.messageType ())
    {
        case MessageTypes::utility:           return utilityName ((w0 >> 20) & 0xF);
        case MessageTypes::systemCommon:      return systemCommonName ((w0 >> 16) & 0xFF);
        case MessageTypes::midi1ChannelVoice: return midi1Name ((w0 >> 20) & 0xF);
        case MessageTypes::sysex7:            return "SysEx 7";
        case MessageTypes::midi2ChannelVoice: return midi2Name ((w0 >> 20) & 0xF);
        case MessageTypes::sysex8:            return sysex8Name ((w0 >> 20) & 0xF);
        case MessageTypes::flexData:          return flexDataName ((w0 >> 8) & 0xFF, w0 & 0xFF);
        case MessageTypes::stream:            return streamName ((w0 >> 16) & 0x3FF);
        default:                              return "Unknown Packet";
    }
}
} // namespace scope
// clang-format on

#if RUN_UNIT_TESTS
#include "channelVoice1.h"
#include "channelVoice2.h"
#include "flexData.h"
#include "stream.h"
#include "sysex7.h"
#include "sysex8.h"
#include "systemCommon.h"
#include "utility.h"
#include "test/test_PacketName.inl"
#endif
