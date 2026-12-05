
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

#include "midi/handler/handlerResult.h"
#include "midi/ump/channelVoice1.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex7.h"
#include "midi/ump/sysex8.h"
#include "midi/ump/systemCommon.h"
#include "midi/ump/utility.h"

namespace scope
{

/**
 * @brief Base class for code that acts on packets by type: override only the hooks you need.
 *
 * handle () calls preDispatch (), then the most specific hook for the packet. A hook that returns notHandled (the
 * default) falls back to its family hook (onMidi2Note, then onMidi2ChannelVoice, for example) and finally to
 * onPacket (). postDispatch () sees the final result.
 */
class PacketHandler
{
public:
    virtual ~PacketHandler () = default;

    Handler::Result handle (const Packet& packet);
    /// Override to take a context passed through Dispatcher::dispatch (); the default ignores it.
    virtual Handler::Result handle (const Packet& packet, void* /*ctx*/) { return handle (packet); }

protected:
    Handler::Result defaultResult { Handler::Result::notHandled };

    virtual Handler::Result preDispatch (const Packet&) { return Handler::Result::ok; }
    virtual Handler::Result postDispatch (const Packet&, Handler::Result pendingResult) { return pendingResult; }

    /// The last fallback for every packet.
    virtual Handler::Result onPacket (const Packet&) { return defaultResult; }

    /// @name Utility
    ///@{
    virtual Handler::Result onUtility (const Utility&) { return defaultResult; }
    virtual Handler::Result onNoOp (const NoOp&) { return defaultResult; }
    virtual Handler::Result onJrClock (const JrClock&) { return defaultResult; }
    virtual Handler::Result onJrTimestamp (const JrTimestamp&) { return defaultResult; }
    virtual Handler::Result onDeltaTicksPerQuarter (const DeltaTicksPerQuarter&) { return defaultResult; }
    virtual Handler::Result onDeltaTicksSinceLast (const DeltaTicksSinceLast&) { return defaultResult; }
    ///@}

    /// @name System common and real time
    ///@{
    virtual Handler::Result onSystemCommon (const SystemCommon&) { return defaultResult; }
    virtual Handler::Result onMidiTimeCode (const MidiTimeCode&) { return defaultResult; }
    virtual Handler::Result onSongPositionPointer (const SongPositionPointer&) { return defaultResult; }
    virtual Handler::Result onSongSelect (const SongSelect&) { return defaultResult; }
    virtual Handler::Result onTuneRequest (const TuneRequest&) { return defaultResult; }
    virtual Handler::Result onTimingClock (const TimingClock&) { return defaultResult; }
    virtual Handler::Result onStart (const Start&) { return defaultResult; }
    virtual Handler::Result onContinue (const Continue&) { return defaultResult; }
    virtual Handler::Result onStop (const Stop&) { return defaultResult; }
    virtual Handler::Result onActiveSensing (const ActiveSensing&) { return defaultResult; }
    virtual Handler::Result onSystemReset (const SystemReset&) { return defaultResult; }
    ///@}

    /// @name MIDI 1.0 channel voice
    ///@{
    virtual Handler::Result onMidi1ChannelVoice (const Midi1ChannelVoice&) { return defaultResult; }
    virtual Handler::Result onMidi1Note (const Midi1Note&) { return defaultResult; }
    virtual Handler::Result onMidi1NoteOff (const Midi1NoteOff&) { return defaultResult; }
    virtual Handler::Result onMidi1NoteOn (const Midi1NoteOn&) { return defaultResult; }
    virtual Handler::Result onMidi1PolyPressure (const Midi1PolyPressure&) { return defaultResult; }
    virtual Handler::Result onMidi1ControlChange (const Midi1ControlChange&) { return defaultResult; }
    virtual Handler::Result onMidi1ProgramChange (const Midi1ProgramChange&) { return defaultResult; }
    virtual Handler::Result onMidi1ChannelPressure (const Midi1ChannelPressure&) { return defaultResult; }
    virtual Handler::Result onMidi1PitchBend (const Midi1PitchBend&) { return defaultResult; }
    ///@}

    /// @name MIDI 2.0 channel voice
    ///@{
    virtual Handler::Result onMidi2ChannelVoice (const Midi2ChannelVoice&) { return defaultResult; }
    virtual Handler::Result onMidi2Note (const Midi2Note&) { return defaultResult; }
    virtual Handler::Result onMidi2NoteOff (const Midi2NoteOff&) { return defaultResult; }
    virtual Handler::Result onMidi2NoteOn (const Midi2NoteOn&) { return defaultResult; }
    virtual Handler::Result onMidi2PerNote (const Midi2PerNote&) { return defaultResult; }
    virtual Handler::Result onMidi2RegisteredPerNoteController (const Midi2RegisteredPerNoteController&)
    {
        return defaultResult;
    }
    virtual Handler::Result onMidi2AssignablePerNoteController (const Midi2AssignablePerNoteController&)
    {
        return defaultResult;
    }
    virtual Handler::Result onMidi2PerNotePitchBend (const Midi2PerNotePitchBend&) { return defaultResult; }
    virtual Handler::Result onMidi2PerNoteManagement (const Midi2PerNoteManagement&) { return defaultResult; }
    virtual Handler::Result onMidi2PolyPressure (const Midi2PolyPressure&) { return defaultResult; }
    virtual Handler::Result onMidi2ControlChange (const Midi2ControlChange&) { return defaultResult; }
    virtual Handler::Result onMidi2ProgramChange (const Midi2ProgramChange&) { return defaultResult; }
    virtual Handler::Result onMidi2ChannelPressure (const Midi2ChannelPressure&) { return defaultResult; }
    virtual Handler::Result onMidi2PitchBend (const Midi2PitchBend&) { return defaultResult; }
    virtual Handler::Result onMidi2Controller (const Midi2Controller&) { return defaultResult; }
    virtual Handler::Result onMidi2RegisteredController (const Midi2RegisteredController&) { return defaultResult; }
    virtual Handler::Result onMidi2AssignableController (const Midi2AssignableController&) { return defaultResult; }
    virtual Handler::Result onMidi2RelativeController (const Midi2RelativeController&) { return defaultResult; }
    virtual Handler::Result onMidi2RelativeRegisteredController (const Midi2RelativeRegisteredController&)
    {
        return defaultResult;
    }
    virtual Handler::Result onMidi2RelativeAssignableController (const Midi2RelativeAssignableController&)
    {
        return defaultResult;
    }
    ///@}

    /// @name Sysex7, sysex8 and mixed data set packets
    ///@{
    virtual Handler::Result onSysex7 (const Sysex7&) { return defaultResult; }
    virtual Handler::Result onSysex7Complete (const Sysex7&) { return defaultResult; }
    virtual Handler::Result onSysex7Start (const Sysex7&) { return defaultResult; }
    virtual Handler::Result onSysex7Continue (const Sysex7&) { return defaultResult; }
    virtual Handler::Result onSysex7End (const Sysex7&) { return defaultResult; }
    virtual Handler::Result onSysex8 (const Sysex8&) { return defaultResult; }
    virtual Handler::Result onSysex8Complete (const Sysex8&) { return defaultResult; }
    virtual Handler::Result onSysex8Start (const Sysex8&) { return defaultResult; }
    virtual Handler::Result onSysex8Continue (const Sysex8&) { return defaultResult; }
    virtual Handler::Result onSysex8End (const Sysex8&) { return defaultResult; }
    virtual Handler::Result onMixedDataSetHeader (const MixedDataSetHeader&) { return defaultResult; }
    virtual Handler::Result onMixedDataSetPayload (const MixedDataSetPayload&) { return defaultResult; }
    ///@}

    /// @name Flex data
    ///@{
    virtual Handler::Result onFlexData (const FlexData&) { return defaultResult; }
    virtual Handler::Result onSetTempo (const SetTempo&) { return defaultResult; }
    virtual Handler::Result onSetTimeSignature (const SetTimeSignature&) { return defaultResult; }
    virtual Handler::Result onSetMetronome (const SetMetronome&) { return defaultResult; }
    virtual Handler::Result onSetKeySignature (const SetKeySignature&) { return defaultResult; }
    virtual Handler::Result onSetChord (const SetChord&) { return defaultResult; }
    virtual Handler::Result onMetadataText (const FlexDataText&) { return defaultResult; }
    virtual Handler::Result onPerformanceText (const FlexDataText&) { return defaultResult; }
    ///@}

    /// @name UMP stream
    ///@{
    virtual Handler::Result onStream (const Stream&) { return defaultResult; }
    virtual Handler::Result onEndpointDiscovery (const EndpointDiscovery&) { return defaultResult; }
    virtual Handler::Result onEndpointInfoNotification (const EndpointInfoNotification&) { return defaultResult; }
    virtual Handler::Result onDeviceIdentityNotification (const DeviceIdentityNotification&) { return defaultResult; }
    virtual Handler::Result onEndpointNameNotification (const StreamText&) { return defaultResult; }
    virtual Handler::Result onProductInstanceId (const StreamText&) { return defaultResult; }
    virtual Handler::Result onStreamConfigurationRequest (const StreamConfigurationRequest&) { return defaultResult; }
    virtual Handler::Result onStreamConfigurationNotification (const StreamConfigurationNotification&)
    {
        return defaultResult;
    }
    virtual Handler::Result onFunctionBlockDiscovery (const FunctionBlockDiscovery&) { return defaultResult; }
    virtual Handler::Result onFunctionBlockInfoNotification (const FunctionBlockInfoNotification&)
    {
        return defaultResult;
    }
    virtual Handler::Result onFunctionBlockNameNotification (const StreamText&) { return defaultResult; }
    virtual Handler::Result onStartOfClip (const StartOfClip&) { return defaultResult; }
    virtual Handler::Result onEndOfClip (const EndOfClip&) { return defaultResult; }
    ///@}

private:
    Handler::Result dispatchUtility (const Packet&);
    Handler::Result dispatchSystemCommon (const Packet&);
    Handler::Result dispatchMidi1 (const Packet&);
    Handler::Result dispatchMidi2 (const Packet&);
    Handler::Result dispatchSysex7 (const Packet&);
    Handler::Result dispatchSysex8 (const Packet&);
    Handler::Result dispatchFlexData (const Packet&);
    Handler::Result dispatchStream (const Packet&);
};

} // namespace scope
