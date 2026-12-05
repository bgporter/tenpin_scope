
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

#include "packetHandler.h"

namespace scope
{

namespace
{
using Result = Handler::Result;
constexpr auto notHandled = Result::notHandled;

/// Calls each hook in turn until one handles the packet.
template <typename... Hooks> Result firstHandled (Hooks&&... hooks)
{
    Result result = notHandled;
    ((result == notHandled ? (void) (result = hooks ()) : (void) 0), ...);
    return result;
}
} // namespace

Result PacketHandler::handle (const Packet& p)
{
    Result result = preDispatch (p);
    if (result == Result::ok)
    {
        switch (p.messageType ())
        {
            case MessageTypes::utility: result = dispatchUtility (p); break;
            case MessageTypes::systemCommon: result = dispatchSystemCommon (p); break;
            case MessageTypes::midi1ChannelVoice: result = dispatchMidi1 (p); break;
            case MessageTypes::sysex7: result = dispatchSysex7 (p); break;
            case MessageTypes::midi2ChannelVoice: result = dispatchMidi2 (p); break;
            case MessageTypes::sysex8: result = dispatchSysex8 (p); break;
            case MessageTypes::flexData: result = dispatchFlexData (p); break;
            case MessageTypes::stream: result = dispatchStream (p); break;
            default: result = defaultResult; break;
        }
        if (result == notHandled)
            result = onPacket (p);
    }
    return postDispatch (p, result);
}

Result PacketHandler::dispatchUtility (const Packet& p)
{
    Result result = notHandled;
    switch (Utility (p).status ())
    {
        case UmpValues::Utility::noop: result = onNoOp (NoOp (p)); break;
        case UmpValues::Utility::jrClock: result = onJrClock (JrClock (p)); break;
        case UmpValues::Utility::jrTimestamp: result = onJrTimestamp (JrTimestamp (p)); break;
        case UmpValues::Utility::deltaClockstampTPQ: result = onDeltaTicksPerQuarter (DeltaTicksPerQuarter (p)); break;
        case UmpValues::Utility::deltaClockstampSinceLastEvent:
            result = onDeltaTicksSinceLast (DeltaTicksSinceLast (p));
            break;
        default: break;
    }
    return result == notHandled ? onUtility (Utility (p)) : result;
}

Result PacketHandler::dispatchSystemCommon (const Packet& p)
{
    namespace S   = UmpValues::SystemCommon;
    Result result = notHandled;
    switch (SystemCommon (p).status ())
    {
        case S::midiTimeCode: result = onMidiTimeCode (MidiTimeCode (p)); break;
        case S::songPositionPointer: result = onSongPositionPointer (SongPositionPointer (p)); break;
        case S::songSelect: result = onSongSelect (SongSelect (p)); break;
        case S::tuneRequest: result = onTuneRequest (TuneRequest (p)); break;
        case S::timingClock: result = onTimingClock (TimingClock (p)); break;
        case S::start: result = onStart (Start (p)); break;
        case S::continue_: result = onContinue (Continue (p)); break;
        case S::stop: result = onStop (Stop (p)); break;
        case S::activeSensing: result = onActiveSensing (ActiveSensing (p)); break;
        case S::systemReset: result = onSystemReset (SystemReset (p)); break;
        default: break;
    }
    return result == notHandled ? onSystemCommon (SystemCommon (p)) : result;
}

Result PacketHandler::dispatchMidi1 (const Packet& p)
{
    namespace CV  = UmpValues::ChannelVoice;
    Result result = notHandled;
    switch (Midi1ChannelVoice (p).status ())
    {
        case CV::noteOff:
            result = firstHandled ([&] { return onMidi1NoteOff (Midi1NoteOff (p)); },
                                   [&] { return onMidi1Note (Midi1Note (p)); });
            break;
        case CV::noteOn:
            result = firstHandled ([&] { return onMidi1NoteOn (Midi1NoteOn (p)); },
                                   [&] { return onMidi1Note (Midi1Note (p)); });
            break;
        case CV::polyPressure: result = onMidi1PolyPressure (Midi1PolyPressure (p)); break;
        case CV::controlChange: result = onMidi1ControlChange (Midi1ControlChange (p)); break;
        case CV::programChange: result = onMidi1ProgramChange (Midi1ProgramChange (p)); break;
        case CV::channelPressure: result = onMidi1ChannelPressure (Midi1ChannelPressure (p)); break;
        case CV::pitchBend: result = onMidi1PitchBend (Midi1PitchBend (p)); break;
        default: break;
    }
    return result == notHandled ? onMidi1ChannelVoice (Midi1ChannelVoice (p)) : result;
}

Result PacketHandler::dispatchMidi2 (const Packet& p)
{
    namespace CV  = UmpValues::ChannelVoice;
    Result result = notHandled;
    switch (Midi2ChannelVoice (p).status ())
    {
        case CV::registeredPerNoteController:
            result = firstHandled ([&] { return onMidi2RegisteredPerNoteController (Midi2RegisteredPerNoteController (p)); },
                                   [&] { return onMidi2PerNote (Midi2PerNote (p)); });
            break;
        case CV::assignablePerNoteController:
            result = firstHandled ([&] { return onMidi2AssignablePerNoteController (Midi2AssignablePerNoteController (p)); },
                                   [&] { return onMidi2PerNote (Midi2PerNote (p)); });
            break;
        case CV::registeredController:
            result = firstHandled ([&] { return onMidi2RegisteredController (Midi2RegisteredController (p)); },
                                   [&] { return onMidi2Controller (Midi2Controller (p)); });
            break;
        case CV::assignableController:
            result = firstHandled ([&] { return onMidi2AssignableController (Midi2AssignableController (p)); },
                                   [&] { return onMidi2Controller (Midi2Controller (p)); });
            break;
        case CV::relativeRegisteredController:
            result = firstHandled (
                [&] { return onMidi2RelativeRegisteredController (Midi2RelativeRegisteredController (p)); },
                [&] { return onMidi2RelativeController (Midi2RelativeController (p)); });
            break;
        case CV::relativeAssignableController:
            result = firstHandled (
                [&] { return onMidi2RelativeAssignableController (Midi2RelativeAssignableController (p)); },
                [&] { return onMidi2RelativeController (Midi2RelativeController (p)); });
            break;
        case CV::perNotePitchBend: result = onMidi2PerNotePitchBend (Midi2PerNotePitchBend (p)); break;
        case CV::noteOff:
            result = firstHandled ([&] { return onMidi2NoteOff (Midi2NoteOff (p)); },
                                   [&] { return onMidi2Note (Midi2Note (p)); });
            break;
        case CV::noteOn:
            result = firstHandled ([&] { return onMidi2NoteOn (Midi2NoteOn (p)); },
                                   [&] { return onMidi2Note (Midi2Note (p)); });
            break;
        case CV::polyPressure: result = onMidi2PolyPressure (Midi2PolyPressure (p)); break;
        case CV::controlChange: result = onMidi2ControlChange (Midi2ControlChange (p)); break;
        case CV::programChange: result = onMidi2ProgramChange (Midi2ProgramChange (p)); break;
        case CV::channelPressure: result = onMidi2ChannelPressure (Midi2ChannelPressure (p)); break;
        case CV::pitchBend: result = onMidi2PitchBend (Midi2PitchBend (p)); break;
        case CV::perNoteManagement: result = onMidi2PerNoteManagement (Midi2PerNoteManagement (p)); break;
        default: break;
    }
    return result == notHandled ? onMidi2ChannelVoice (Midi2ChannelVoice (p)) : result;
}

Result PacketHandler::dispatchSysex7 (const Packet& p)
{
    const Sysex7 s { p };
    Result result = notHandled;
    switch (s.status ())
    {
        case SysexStatus::complete: result = onSysex7Complete (s); break;
        case SysexStatus::start: result = onSysex7Start (s); break;
        case SysexStatus::continue_: result = onSysex7Continue (s); break;
        case SysexStatus::end: result = onSysex7End (s); break;
        case SysexStatus::mdsHeader:
        case SysexStatus::mdsPayload:
        default: break;
    }
    return result == notHandled ? onSysex7 (s) : result;
}

Result PacketHandler::dispatchSysex8 (const Packet& p)
{
    const Sysex8 s { p };
    Result result = notHandled;
    switch (s.status ())
    {
        case SysexStatus::complete: result = onSysex8Complete (s); break;
        case SysexStatus::start: result = onSysex8Start (s); break;
        case SysexStatus::continue_: result = onSysex8Continue (s); break;
        case SysexStatus::end: result = onSysex8End (s); break;
        case SysexStatus::mdsHeader: result = onMixedDataSetHeader (MixedDataSetHeader (p)); break;
        case SysexStatus::mdsPayload: result = onMixedDataSetPayload (MixedDataSetPayload (p)); break;
        default: break;
    }
    return result == notHandled ? onSysex8 (s) : result;
}

Result PacketHandler::dispatchFlexData (const Packet& p)
{
    const FlexData f { p };
    Result result = notHandled;
    switch (f.statusBank ())
    {
        case FlexDataStatusBank::setupAndPerformance:
            switch (static_cast<SetupAndPerformanceStatus> (f.status ()))
            {
                case SetupAndPerformanceStatus::setTempo: result = onSetTempo (SetTempo (p)); break;
                case SetupAndPerformanceStatus::setTimeSignature: result = onSetTimeSignature (SetTimeSignature (p)); break;
                case SetupAndPerformanceStatus::setMetronome: result = onSetMetronome (SetMetronome (p)); break;
                case SetupAndPerformanceStatus::setKeySignature: result = onSetKeySignature (SetKeySignature (p)); break;
                case SetupAndPerformanceStatus::setChord: result = onSetChord (SetChord (p)); break;
                default: break;
            }
            break;
        case FlexDataStatusBank::metadataText: result = onMetadataText (FlexDataText (p)); break;
        case FlexDataStatusBank::performanceText: result = onPerformanceText (FlexDataText (p)); break;
        default: break;
    }
    return result == notHandled ? onFlexData (f) : result;
}

Result PacketHandler::dispatchStream (const Packet& p)
{
    const Stream s { p };
    Result result = notHandled;
    switch (s.status ())
    {
        case StreamStatus::endpointDiscovery: result = onEndpointDiscovery (EndpointDiscovery (p)); break;
        case StreamStatus::endpointInfoNotification:
            result = onEndpointInfoNotification (EndpointInfoNotification (p));
            break;
        case StreamStatus::deviceIdentityNotification:
            result = onDeviceIdentityNotification (DeviceIdentityNotification (p));
            break;
        case StreamStatus::endpointNameNotification: result = onEndpointNameNotification (StreamText (p)); break;
        case StreamStatus::productInstanceId: result = onProductInstanceId (StreamText (p)); break;
        case StreamStatus::streamConfigRequest:
            result = onStreamConfigurationRequest (StreamConfigurationRequest (p));
            break;
        case StreamStatus::streamConfigNotification:
            result = onStreamConfigurationNotification (StreamConfigurationNotification (p));
            break;
        case StreamStatus::functionBlockDiscovery: result = onFunctionBlockDiscovery (FunctionBlockDiscovery (p)); break;
        case StreamStatus::functionBlockInfoNotification:
            result = onFunctionBlockInfoNotification (FunctionBlockInfoNotification (p));
            break;
        case StreamStatus::functionBlockNameNotification:
            result = onFunctionBlockNameNotification (StreamText (p));
            break;
        case StreamStatus::startOfClip: result = onStartOfClip (StartOfClip (p)); break;
        case StreamStatus::endOfClip: result = onEndOfClip (EndOfClip (p)); break;
        default: break;
    }
    return result == notHandled ? onStream (s) : result;
}

} // namespace scope
