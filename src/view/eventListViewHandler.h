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

#include <JuceHeader.h>

#include "eventNameUtils.h"
#include "eventView.h"
#include "midi/handler/packetHandler.h"
#include "view/dispatchContext.h"
#include "model/appContext.h"


class EventListViewHandler : public scope::PacketHandler
{
public:
    EventListViewHandler (AppContext& theAppContext);
    ~EventListViewHandler () override;

    Handler::Result handle (const scope::Packet& event, void* ctx) override;

private:
    Handler::Result preDispatch (const scope::Packet& event) override;
    Handler::Result postDispatch (const scope::Packet& event, Handler::Result pendingResult) override;
    /**
     * @name SysEx 7 Message Handlers
     */
    ///@{
    Handler::Result onSysex7Complete (const scope::Sysex7& e) override;
    Handler::Result onSysex7Start (const scope::Sysex7& e) override;
    Handler::Result onSysex7Continue (const scope::Sysex7& e) override;
    Handler::Result onSysex7End (const scope::Sysex7& e) override;
    Handler::Result onSysex7 (const scope::Sysex7& e) override;
    ///@}

    /**
     * @name SysEx 8 Message Handlers
     */
    ///@{
    Handler::Result onSysex8Complete (const scope::Sysex8& e) override;
    Handler::Result onSysex8Start (const scope::Sysex8& e) override;
    Handler::Result onSysex8Continue (const scope::Sysex8& e) override;
    Handler::Result onSysex8End (const scope::Sysex8& e) override;
    Handler::Result onSysex8 (const scope::Sysex8& e) override;
    Handler::Result onMixedDataSetHeader (const scope::MixedDataSetHeader& e) override;
    Handler::Result onMixedDataSetPayload (const scope::MixedDataSetPayload& e) override;
    Handler::Result onSetTempo (const scope::SetTempo& e) override;
    Handler::Result onSetTimeSignature (const scope::SetTimeSignature& e) override;
    Handler::Result onSetMetronome (const scope::SetMetronome& e) override;
    Handler::Result onSetKeySignature (const scope::SetKeySignature& e) override;
    Handler::Result onSetChord (const scope::SetChord& e) override;
    Handler::Result onMetadataText (const scope::FlexDataText& e) override;
    Handler::Result onPerformanceText (const scope::FlexDataText& e) override;
    ///@}

    /**
     * @name System Common Message Handlers
     */
    ///@{
    Handler::Result onSystemCommon (const scope::SystemCommon& e) override;
    Handler::Result onMidiTimeCode (const scope::MidiTimeCode& e) override;
    Handler::Result onSongPositionPointer (const scope::SongPositionPointer& e) override;
    Handler::Result onSongSelect (const scope::SongSelect& e) override;
    Handler::Result onTuneRequest (const scope::TuneRequest& e) override;
    Handler::Result onTimingClock (const scope::TimingClock& e) override;
    Handler::Result onStart (const scope::Start& e) override;
    Handler::Result onContinue (const scope::Continue& e) override;
    Handler::Result onStop (const scope::Stop& e) override;
    Handler::Result onActiveSensing (const scope::ActiveSensing& e) override;
    Handler::Result onSystemReset (const scope::SystemReset& e) override;
    ///@}

    /**
     * @name Utility Message Handlers
     */
    ///@{
    Handler::Result onNoOp (const scope::NoOp& e) override;
    Handler::Result onJrClock (const scope::JrClock& e) override;
    Handler::Result onJrTimestamp (const scope::JrTimestamp& e) override;
    Handler::Result onDeltaTicksPerQuarter (const scope::DeltaTicksPerQuarter& e) override;
    Handler::Result onDeltaTicksSinceLast (const scope::DeltaTicksSinceLast& e) override;
    ///@}

    /**
     * @name MIDI 1.0 Channel Voice Message Handlers
     */
    ///@{
    Handler::Result onMidi1NoteOff (const scope::Midi1NoteOff& e) override;
    Handler::Result onMidi1NoteOn (const scope::Midi1NoteOn& e) override;
    Handler::Result onMidi1Note (const scope::Midi1Note& e) override;
    Handler::Result onMidi1PolyPressure (const scope::Midi1PolyPressure& e) override;
    Handler::Result onMidi1ControlChange (const scope::Midi1ControlChange& e) override;
    Handler::Result onMidi1ProgramChange (const scope::Midi1ProgramChange& e) override;
    Handler::Result onMidi1ChannelPressure (const scope::Midi1ChannelPressure& e) override;
    Handler::Result onMidi1PitchBend (const scope::Midi1PitchBend& e) override;
    Handler::Result onMidi1ChannelVoice (const scope::Midi1ChannelVoice& e) override;
    ///@}

    /**
     * @name MIDI 2.0 Channel Voice Message Handlers
     */
    ///@{
    Handler::Result onMidi2NoteOff (const scope::Midi2NoteOff& e) override;
    Handler::Result onMidi2NoteOn (const scope::Midi2NoteOn& e) override;
    Handler::Result onMidi2Note (const scope::Midi2Note& e) override;
    Handler::Result onMidi2RegisteredPerNoteController (const scope::Midi2RegisteredPerNoteController& e) override;
    Handler::Result onMidi2AssignablePerNoteController (const scope::Midi2AssignablePerNoteController& e) override;
    Handler::Result onMidi2PerNote (const scope::Midi2PerNote& e) override;
    Handler::Result onMidi2PerNotePitchBend (const scope::Midi2PerNotePitchBend& e) override;
    Handler::Result onMidi2ControlChange (const scope::Midi2ControlChange& e) override;
    Handler::Result onMidi2ProgramChange (const scope::Midi2ProgramChange& e) override;
    Handler::Result onMidi2PerNoteManagement (const scope::Midi2PerNoteManagement& e) override;
    Handler::Result onMidi2PolyPressure (const scope::Midi2PolyPressure& e) override;
    Handler::Result onMidi2ChannelPressure (const scope::Midi2ChannelPressure& e) override;
    Handler::Result onMidi2PitchBend (const scope::Midi2PitchBend& e) override;
    Handler::Result onMidi2RegisteredController (const scope::Midi2RegisteredController& e) override;
    Handler::Result onMidi2AssignableController (const scope::Midi2AssignableController& e) override;
    Handler::Result onMidi2Controller (const scope::Midi2Controller& e) override;
    Handler::Result onMidi2RelativeRegisteredController (const scope::Midi2RelativeRegisteredController& e) override;
    Handler::Result onMidi2RelativeAssignableController (const scope::Midi2RelativeAssignableController& e) override;
    Handler::Result onMidi2RelativeController (const scope::Midi2RelativeController& e) override;
    Handler::Result onMidi2ChannelVoice (const scope::Midi2ChannelVoice& e) override;
    Handler::Result onPacket (const scope::Packet& e) override;
    ///@}

    /**
     * @name UMP Stream Message Handlers
     */
    ///@{
    Handler::Result onEndpointDiscovery (const scope::EndpointDiscovery& e) override;
    Handler::Result onEndpointInfoNotification (const scope::EndpointInfoNotification& e) override;
    Handler::Result onDeviceIdentityNotification (const scope::DeviceIdentityNotification& e) override;
    Handler::Result onEndpointNameNotification (const scope::StreamText& e) override;
    Handler::Result onProductInstanceId (const scope::StreamText& e) override;
    Handler::Result onStreamConfigurationRequest (const scope::StreamConfigurationRequest& e) override;
    Handler::Result onStreamConfigurationNotification (const scope::StreamConfigurationNotification& e) override;
    Handler::Result onFunctionBlockDiscovery (const scope::FunctionBlockDiscovery& e) override;
    Handler::Result onFunctionBlockInfoNotification (const scope::FunctionBlockInfoNotification& e) override;
    Handler::Result onFunctionBlockNameNotification (const scope::StreamText& e) override;
    Handler::Result onStartOfClip (const scope::StartOfClip& e) override;
    Handler::Result onEndOfClip (const scope::EndOfClip& e) override;
    ///@}

    Handler::Result handleTextEvent (const scope::Packet& event);
    Handler::Result addSysex7DataValues (const scope::Sysex7& e);
    Handler::Result addSysex8DataValues (const scope::Sysex8& e);
    Handler::Result addSystemCommonNoDataValues (const scope::SystemCommon& e);
    Handler::Result addUtilityTicksValues (const scope::Utility16T& e);
    Handler::Result addUtilityTicksValues (const scope::DeltaTicksSinceLast& e);
    Handler::Result addMidi1NoteValues (const scope::Midi1Note& e);
    Handler::Result addMidi2NoteValues (const scope::Midi2Note& e);
    Handler::Result addMidi2PerNoteValues (const scope::Midi2PerNote& e);
    Handler::Result addMidi2ControllerValues (const scope::Midi2Controller& e);
    Handler::Result addMidi2RelativeControllerValues (const scope::Midi2RelativeController& e);
    Handler::Result addStreamTextValues (const scope::StreamText& e);
    Handler::Result addStreamConfigValues (const scope::Packet& event, int theStatus);

    AppContext appContext;
    PersistentContext pc;
    EventView* eventView { nullptr };
    int currentIndex { -1 };
    int currentWidth { 0 };
};
