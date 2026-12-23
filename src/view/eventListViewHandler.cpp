// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include "eventListViewHandler.h"

#include "midi/address.h"
#include "midi/capture/capture.h"
#include "midi/ump/channelVoice1.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex7.h"
#include "midi/ump/sysex8.h"
#include "midi/ump/systemCommon.h"
#include "midi/ump/packetName.h"
#include "midi/ump/utility.h"

#include "recordRenderer.h"

namespace
{
/// The first \c count data bytes of a packet that has operator[].
template <typename P> std::vector<uint8_t> bytesOf (const P& packet, int count)
{
    std::vector<uint8_t> out;
    for (int i = 0; i < count; ++i)
        out.push_back (static_cast<uint8_t> (packet[i]));
    return out;
}
} // namespace

EventListViewHandler::EventListViewHandler (const scope::Capture& theCapture)
: capture { theCapture }
{
}

EventListViewHandler::~EventListViewHandler () = default;

Handler::Result EventListViewHandler::handle (const scope::Packet& event, void* ctx)
{
    if (ctx == nullptr)
        return Handler::Result::notHandled;

    auto* target = static_cast<RecordRenderer::Target*> (ctx);
    row          = &target->row;
    settings     = &target->settings;
    row->setStyle (rowStyleFor (event), false);

    const auto result = scope::PacketHandler::handle (event);

    row      = nullptr;
    settings = nullptr;
    return result;
}

Handler::Result EventListViewHandler::preDispatch (const scope::Packet& event)
{
    row->setTime (fmt::time ((double) event.timestamp));

    row->setEndpoint (fmt::endpoint (capture, event));

    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::postDispatch (const scope::Packet& event, Handler::Result pendingResult)
{
    if (pendingResult == Handler::Result::ok)
    {
        if (settings->showProfileInterpretation)
            if (const auto made = capture.log.interpretation (event.sequence))
                if (const auto words = capture.ingest.profileRegistry ().describe (*made); !words.empty ())
                {
                    // on a line of its own, and with no label: the words begin with the profile's name
                    if (row->hasData ())
                        row->addLine ();
                    row->addWords ({}, juce::String::fromUTF8 (words.c_str ()));
                }

        if (settings->umpShowRawData || !settings->umpShowParsedData)
        {
            // add a newline iff we've already displayed parsed data (e.g., do NOT
            // add a line break for a NOOP message!)
            if (row->hasData ())
                row->addLine ();

            row->addValue ("ump", rawWords (event));
        }

        addUmpSpecProblems (*row, event, *settings);
    }
    return pendingResult;
}

Handler::Result EventListViewHandler::addSystemCommonNoDataValues (const scope::SystemCommon& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onSystemCommon (const scope::SystemCommon& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("status", fmt::identifier ((uint32_t) e.status (), 8));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onMidiTimeCode (const scope::MidiTimeCode& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("type", fmt::mtcType (e.mtcType ()));
    row->addValue ("data", fmt::number ((int) e.mtcData ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onSongPositionPointer (const scope::SongPositionPointer& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("pos", fmt::number ((int) e.value ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onSongSelect (const scope::SongSelect& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("song", fmt::number ((int) e.song ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onTuneRequest (const scope::TuneRequest& e)
{
    return addSystemCommonNoDataValues (e);
}

Handler::Result EventListViewHandler::onTimingClock (const scope::TimingClock& e)
{
    return addSystemCommonNoDataValues (e);
}

Handler::Result EventListViewHandler::onStart (const scope::Start& e)
{
    return addSystemCommonNoDataValues (e);
}

Handler::Result EventListViewHandler::onContinue (const scope::Continue& e)
{
    return addSystemCommonNoDataValues (e);
}

Handler::Result EventListViewHandler::onStop (const scope::Stop& e)
{
    return addSystemCommonNoDataValues (e);
}

Handler::Result EventListViewHandler::onActiveSensing (const scope::ActiveSensing& e)
{
    return addSystemCommonNoDataValues (e);
}

Handler::Result EventListViewHandler::onSystemReset (const scope::SystemReset& e)
{
    return addSystemCommonNoDataValues (e);
}

Handler::Result EventListViewHandler::onNoOp (const scope::NoOp& e)
{
    row->setEvent (scope::packetName (e));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onJrClock (const scope::JrClock& e)
{
    return addJrTicksValues (e);
}

Handler::Result EventListViewHandler::onJrTimestamp (const scope::JrTimestamp& e)
{
    return addJrTicksValues (e);
}

Handler::Result EventListViewHandler::onDeltaTicksPerQuarter (const scope::DeltaTicksPerQuarter& e)
{
    return addUtilityTicksValues (e);
}

Handler::Result EventListViewHandler::onDeltaTicksSinceLast (const scope::DeltaTicksSinceLast& e)
{
    return addUtilityTicksValues (e);
}

Handler::Result EventListViewHandler::onMidi1NoteOff (const scope::Midi1NoteOff& e)
{
    return addMidi1NoteValues (e);
}

Handler::Result EventListViewHandler::onMidi1NoteOn (const scope::Midi1NoteOn& e)
{
    return addMidi1NoteValues (e);
}

Handler::Result EventListViewHandler::onMidi1Note (const scope::Midi1Note& e)
{
    return addMidi1NoteValues (e);
}

Handler::Result EventListViewHandler::onMidi1PolyPressure (const scope::Midi1PolyPressure& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("note", fmt::note ((int) e.note (), settings->format.octave));
    row->addValue ("val", fmt::quantity ((uint32_t) e.pressure (), 7, fmt::Scale::unipolar, settings->format));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onMidi1ControlChange (const scope::Midi1ControlChange& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("ctrl", fmt::controller ((int) e.controller ()));
    row->addValue ("val", fmt::quantity ((uint32_t) e.value (), 7, fmt::Scale::unipolar, settings->format));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onMidi1ProgramChange (const scope::Midi1ProgramChange& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("prog", fmt::number ((int) e.program ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onMidi1ChannelPressure (const scope::Midi1ChannelPressure& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("val", fmt::quantity ((uint32_t) e.pressure (), 7, fmt::Scale::unipolar, settings->format));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onMidi1PitchBend (const scope::Midi1PitchBend& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("val", fmt::quantity ((uint32_t) e.value (), 14, fmt::Scale::bipolar, settings->format));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onMidi1ChannelVoice (const scope::Midi1ChannelVoice& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::addMidi2NoteValues (const scope::Midi2Note& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("note", fmt::note ((int) e.note (), settings->format.octave));
    row->addValue ("vel", fmt::quantity ((uint32_t) e.velocity (), 16, fmt::Scale::unipolar, settings->format));
    if (e.attributeType () != 0)
    {
        row->addValue ("attribute", fmt::noteAttribute ((int) e.attributeType (), settings->format));
        const bool isPitch = e.attributeType () == UmpValues::ChannelVoice::pitch79AttributeType;
        row->addValue ("attribute value", isPitch ? fmt::pitch79 ((uint16_t) e.attributeValue (), settings->format)
                                                 : fmt::integer ((uint32_t) e.attributeValue (), 16, settings->format));
    }
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::addUtilityTicksValues (const scope::Utility16T& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("ticks", fmt::number ((int) e.ticks ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::addJrTicksValues (const scope::Utility16T& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("ticks", fmt::jrTicks ((int) e.ticks ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::addUtilityTicksValues (const scope::DeltaTicksSinceLast& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("ticks", fmt::number ((int) e.ticks ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::addMidi1NoteValues (const scope::Midi1Note& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("note", fmt::note ((int) e.note (), settings->format.octave));
    row->addValue ("vel", fmt::quantity ((uint32_t) e.velocity (), 7, fmt::Scale::unipolar, settings->format));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::addMidi2PerNoteValues (const scope::Midi2PerNote& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("note", fmt::note ((int) e.note (), settings->format.octave));
    const bool registered = (int) e.status () == UmpValues::ChannelVoice::registeredPerNoteController;
    row->addValue ("ctrl", registered ? fmt::registeredPerNoteController ((int) e.controller ())
                                      : fmt::number ((int) e.controller ()));
    row->addValue ("val", fmt::quantity ((uint32_t) e.value (), 32, fmt::Scale::unipolar, settings->format));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::addMidi2ControllerValues (const scope::Midi2Controller& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("bank", fmt::number ((int) e.bank ()));
    const bool registered = (int) e.status () == UmpValues::ChannelVoice::registeredController;
    row->addValue ("ctrl", registered ? fmt::registeredController ((int) e.bank (), (int) e.controller ())
                                      : fmt::number ((int) e.controller ()));
    row->addValue ("val", fmt::quantity ((uint32_t) e.value (), 32, fmt::Scale::unipolar, settings->format));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::addMidi2RelativeControllerValues (const scope::Midi2RelativeController& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("bank", fmt::number ((int) e.bank ()));
    const bool registered = (int) e.status () == UmpValues::ChannelVoice::relativeRegisteredController;
    row->addValue ("ctrl", registered ? fmt::registeredController ((int) e.bank (), (int) e.controller ())
                                      : fmt::number ((int) e.controller ()));
    row->addValue ("val", fmt::relative (e.value (), settings->format));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onMidi2NoteOff (const scope::Midi2NoteOff& e)
{
    return addMidi2NoteValues (e);
}

Handler::Result EventListViewHandler::onMidi2NoteOn (const scope::Midi2NoteOn& e)
{
    return addMidi2NoteValues (e);
}

Handler::Result EventListViewHandler::onMidi2Note (const scope::Midi2Note& e)
{
    return addMidi2NoteValues (e);
}

Handler::Result EventListViewHandler::onMidi2RegisteredPerNoteController (const scope::Midi2RegisteredPerNoteController& e)
{
    return addMidi2PerNoteValues (e);
}

Handler::Result EventListViewHandler::onMidi2AssignablePerNoteController (const scope::Midi2AssignablePerNoteController& e)
{
    return addMidi2PerNoteValues (e);
}

Handler::Result EventListViewHandler::onMidi2PerNote (const scope::Midi2PerNote& e)
{
    return addMidi2PerNoteValues (e);
}

Handler::Result EventListViewHandler::onMidi2PerNotePitchBend (const scope::Midi2PerNotePitchBend& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("note", fmt::note ((int) e.note (), settings->format.octave));
    row->addValue ("val", fmt::quantity ((uint32_t) e.value (), 32, fmt::Scale::bipolar, settings->format));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onMidi2ControlChange (const scope::Midi2ControlChange& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("ctrl", fmt::controller ((int) e.controller ()));
    row->addValue ("val", fmt::quantity ((uint32_t) e.value (), 32, fmt::Scale::unipolar, settings->format));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onMidi2ProgramChange (const scope::Midi2ProgramChange& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("prog", fmt::number ((int) e.program ()));
    if ((bool) e.bankValid ())
        row->addValue ("bank", fmt::number ((int) e.bank ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onMidi2PerNoteManagement (const scope::Midi2PerNoteManagement& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("note", fmt::note ((int) e.note (), settings->format.octave));
    row->addValue ("detach", fmt::flag ((bool) e.detach ()));
    row->addValue ("reset", fmt::flag ((bool) e.reset ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onMidi2PolyPressure (const scope::Midi2PolyPressure& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("note", fmt::note ((int) e.note (), settings->format.octave));
    row->addValue ("val", fmt::quantity ((uint32_t) e.value (), 32, fmt::Scale::unipolar, settings->format));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onMidi2ChannelPressure (const scope::Midi2ChannelPressure& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("val", fmt::quantity ((uint32_t) e.value (), 32, fmt::Scale::unipolar, settings->format));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onMidi2PitchBend (const scope::Midi2PitchBend& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    row->addValue ("val", fmt::quantity ((uint32_t) e.value (), 32, fmt::Scale::bipolar, settings->format));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onMidi2RegisteredController (const scope::Midi2RegisteredController& e)
{
    return addMidi2ControllerValues (e);
}

Handler::Result EventListViewHandler::onMidi2AssignableController (const scope::Midi2AssignableController& e)
{
    return addMidi2ControllerValues (e);
}

Handler::Result EventListViewHandler::onMidi2Controller (const scope::Midi2Controller& e)
{
    return addMidi2ControllerValues (e);
}

Handler::Result EventListViewHandler::onMidi2RelativeRegisteredController (const scope::Midi2RelativeRegisteredController& e)
{
    return addMidi2RelativeControllerValues (e);
}

Handler::Result EventListViewHandler::onMidi2RelativeAssignableController (const scope::Midi2RelativeAssignableController& e)
{
    return addMidi2RelativeControllerValues (e);
}

Handler::Result EventListViewHandler::onMidi2RelativeController (const scope::Midi2RelativeController& e)
{
    return addMidi2RelativeControllerValues (e);
}

Handler::Result EventListViewHandler::onMidi2ChannelVoice (const scope::Midi2ChannelVoice& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("ch", fmt::number ((int) e.userChannel ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::addSysex7DataValues (const scope::Sysex7& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("status", fmt::sysexStatus (e.status ()));
    if (const int n = std::clamp ((int) e.numBytes (), 0, scope::Sysex7::maxDataBytes); n > 0)
        row->addData ("data", bytesOf (e, n), settings->format, RowBuilder::Wrap::whole);
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onSysex7Complete (const scope::Sysex7& e)
{
    return addSysex7DataValues (e);
}

Handler::Result EventListViewHandler::onSysex7Start (const scope::Sysex7& e)
{
    return addSysex7DataValues (e);
}

Handler::Result EventListViewHandler::onSysex7Continue (const scope::Sysex7& e)
{
    return addSysex7DataValues (e);
}

Handler::Result EventListViewHandler::onSysex7End (const scope::Sysex7& e)
{
    return addSysex7DataValues (e);
}

Handler::Result EventListViewHandler::onSysex7 (const scope::Sysex7& e)
{
    return addSysex7DataValues (e);
}

Handler::Result EventListViewHandler::addSysex8DataValues (const scope::Sysex8& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;

    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("status", fmt::sysexStatus (e.status ()));
    row->addValue ("stream ID", fmt::number ((int) e.streamId ()));

    // numBytes includes the stream ID; actual data byte count is numBytes - 1,
    // clamped to 0–13. The special unknown-quality value (0xF) produces 14 here
    // and is intentionally skipped.
    if (const int n = std::min ((int) e.numBytes () - 1, scope::Sysex8::maxDataBytes); n > 0)
        row->addData ("data", bytesOf (e, n), settings->format, RowBuilder::Wrap::whole);

    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onSysex8Complete (const scope::Sysex8& e)
{
    return addSysex8DataValues (e);
}

Handler::Result EventListViewHandler::onSysex8Start (const scope::Sysex8& e)
{
    return addSysex8DataValues (e);
}

Handler::Result EventListViewHandler::onSysex8Continue (const scope::Sysex8& e)
{
    return addSysex8DataValues (e);
}

Handler::Result EventListViewHandler::onSysex8End (const scope::Sysex8& e)
{
    return addSysex8DataValues (e);
}

Handler::Result EventListViewHandler::onSysex8 (const scope::Sysex8& e)
{
    return addSysex8DataValues (e);
}

Handler::Result EventListViewHandler::onMixedDataSetHeader (const scope::MixedDataSetHeader& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("MDS ID", fmt::number ((int) e.mdsId ()));
    row->addValue ("bytes", fmt::number ((int) e.numValidBytes ()));
    row->addValue ("chunk", fmt::chunkOf ((int) e.chunkNumber (), (int) e.numChunks ()));
    row->addValue ("manufacturer", fmt::manufacturerId16 ((int) e.manufacturerId ()));
    row->addValue ("device ID", fmt::identifier ((uint32_t) e.deviceId (), 16));
    row->addValue ("sub ID 1", fmt::identifier ((uint32_t) e.subId1 (), 16));
    row->addValue ("sub ID 2", fmt::identifier ((uint32_t) e.subId2 (), 16));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onMixedDataSetPayload (const scope::MixedDataSetPayload& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    row->addValue ("MDS ID", fmt::number ((int) e.mdsId ()));
    row->addData ("data", bytesOf (e, scope::MixedDataSetPayload::maxDataBytes), settings->format, RowBuilder::Wrap::whole);
    return Handler::Result::ok;
}

void EventListViewHandler::addFlexDataAddress (const scope::FlexData& e)
{
    row->addValue ("grp", fmt::number ((int) e.userGroup ()));
    if (const auto channel = scope::channelOf (e))
        row->addValue ("ch", fmt::number (*channel + 1));
}

Handler::Result EventListViewHandler::onSetTempo (const scope::SetTempo& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    addFlexDataAddress (e);
    const uint32_t tenNs = e.tenNsPerQuarterNote ();
    const double bpm     = scope::tenNsToBpm (tenNs);
    row->addValue ("tempo", juce::String (bpm, 3) + " bpm (" + juce::String (static_cast<juce::uint64> (tenNs))
                                + juce::String::fromUTF8 (" \u00d7 10 ns)"));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onSetTimeSignature (const scope::SetTimeSignature& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    addFlexDataAddress (e);
    row->addValue ("time", fmt::timeSignature (e.numerator (), e.denominatorPower ()));
    row->addValue ("1/32 notes per 24 clocks", fmt::number ((int) e.num32ndNotes ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onSetMetronome (const scope::SetMetronome& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    addFlexDataAddress (e);
    row->addValue ("clocks per click", fmt::number ((int) e.numClocksPerPrimaryClick ()));

    juce::String accentStr = fmt::number ((int) e.barAccentPart1 ());
    if (const int p2 = e.barAccentPart2 (); p2 != 0)
    {
        accentStr += "+" + fmt::number (p2);
        if (const int p3 = e.barAccentPart3 (); p3 != 0)
            accentStr += "+" + fmt::number (p3);
    }
    row->addValue ("bar accents", accentStr);

    if (const int s1 = e.numSubdivisionClicks1 (); s1 != 0)
        row->addValue ("subdivisions 1", fmt::number (s1));
    if (const int s2 = e.numSubdivisionClicks2 (); s2 != 0)
        row->addValue ("subdivisions 2", fmt::number (s2));

    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onSetKeySignature (const scope::SetKeySignature& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    addFlexDataAddress (e);
    row->addValue ("key", fmt::keySignature (e.sharpsFlats ()));
    row->addValue ("tonic", fmt::keyTonic (static_cast<int> (e.tonicNote ()), e.sharpsFlats ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onMetadataText (const scope::FlexDataText& e)
{
    return handleTextEvent (e);
}

Handler::Result EventListViewHandler::onPerformanceText (const scope::FlexDataText& e)
{
    return handleTextEvent (e);
}

Handler::Result EventListViewHandler::handleTextEvent (const scope::Packet& event)
{
    scope::FlexDataText e (event);
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;

    addFlexDataAddress (e);
    row->addValue ("part", fmt::textFormat (static_cast<int> (e.format ())));
    if (const auto bytes = bytesOf (e, scope::FlexDataText::maxBytes); !bytes.empty () && bytes.front () != 0)
        row->addValue ("text", fmt::text (bytes));

    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onSetChord (const scope::SetChord& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    addFlexDataAddress (e);

    row->addValue ("chord", fmt::tonic (static_cast<int> (e.chordTonic ()), e.chordSharpsFlats ()) + " "
                                + fmt::chordType (e.chordType ()));

    auto showAlter = [&] (AlterationType t, int deg, const juce::String& label)
    {
        if (t != AlterationType::none)
            row->addValue (label, fmt::alteration (t, deg));
    };
    showAlter (e.alter1Type (), e.alter1Degree (), "alt1");
    showAlter (e.alter2Type (), e.alter2Degree (), "alt2");
    showAlter (e.alter3Type (), e.alter3Degree (), "alt3");
    showAlter (e.alter4Type (), e.alter4Degree (), "alt4");

    if (e.bassSharpsFlats () != -8)
    {
        auto bassStr = fmt::tonic (static_cast<int> (e.bassNote ()), e.bassSharpsFlats ());
        if (e.bassChordType () != ChordType::noChord)
            bassStr += " / " + fmt::chordType (e.bassChordType ());
        row->addValue ("bass", bassStr);
    }

    return Handler::Result::ok;
}

// ---------------------------------------------------------------------------
// Stream event handlers

void EventListViewHandler::addNames (const juce::String& label, std::initializer_list<NamedFlag> flags)
{
    juce::StringArray names;
    for (const auto& flag : flags)
        if (flag.set)
            names.add (flag.name);
    if (names.isEmpty ())
        names.add ("none");
    // each but the last keeps its comma, so that a row can wrap after it
    for (int i = 0; i < names.size () - 1; ++i)
        names.getReference (i) << ",";
    row->addPieces (label, names);
}

Handler::Result EventListViewHandler::onEndpointDiscovery (const scope::EndpointDiscovery& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("UMP version", fmt::number ((int) e.umpVersionMajor ()) + "." + fmt::number ((int) e.umpVersionMinor ()));
    addNames ("requests", { { e.requestEndpointInfo (), "endpoint info" },
                            { e.requestDeviceIdentity (), "device identity" },
                            { e.requestEndpointName (), "endpoint name" },
                            { e.requestProductInstanceId (), "product instance ID" },
                            { e.requestStreamConfig (), "stream config" } });
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onEndpointInfoNotification (const scope::EndpointInfoNotification& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("UMP version", fmt::number ((int) e.umpVersionMajor ()) + "." + fmt::number ((int) e.umpVersionMinor ()));
    row->addValue ("function blocks", fmt::number ((int) e.numFunctionBlocks ())
                                          + ((bool) e.staticFunctionBlocks () ? " (static)" : " (dynamic)"));
    addNames ("protocols", { { e.midi1Protocol (), "MIDI 1.0" }, { e.midi2Protocol (), "MIDI 2.0" } });
    addNames ("JR timestamps", { { e.rxJrTimestamp (), "receive" }, { e.txJrTimestamp (), "transmit" } });
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onDeviceIdentityNotification (const scope::DeviceIdentityNotification& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    const uint8_t mfr[] { (uint8_t) e.mfrId1 (), (uint8_t) e.mfrId2 (), (uint8_t) e.mfrId3 () };
    row->addValue ("manufacturer", fmt::identifierBytes (mfr));
    row->addValue ("family", fmt::identifier ((uint32_t) e.deviceFamily (), 14));
    row->addValue ("model", fmt::identifier ((uint32_t) e.modelNumber (), 14));
    const uint8_t rev[] { (uint8_t) e.swRev1 (), (uint8_t) e.swRev2 (), (uint8_t) e.swRev3 (), (uint8_t) e.swRev4 () };
    row->addValue ("software revision", fmt::identifierBytes (rev));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::addStreamTextValues (const scope::StreamText& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    if (e.status () == StreamStatus::functionBlockNameNotification)
        row->addValue ("function block", fmt::number ((int) e.functionBlockNumber ()));
    row->addValue ("part", fmt::textFormat (static_cast<int> (e.format ())));
    if (const auto bytes = bytesOf (e, e.textSize ()); !bytes.empty () && bytes.front () != 0)
        row->addValue ("text", fmt::text (bytes));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onEndpointNameNotification (const scope::StreamText& e)
{
    return addStreamTextValues (e);
}

Handler::Result EventListViewHandler::onProductInstanceId (const scope::StreamText& e)
{
    return addStreamTextValues (e);
}

Handler::Result EventListViewHandler::addStreamConfigValues (const scope::Packet& event)
{
    scope::StreamConfigurationRequest e (event);
    row->setEvent (scope::packetName (event));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("protocol", fmt::protocol ((int) e.protocol ()));
    addNames ("JR timestamps", { { e.rxJrTimestamp (), "receive" }, { e.txJrTimestamp (), "transmit" } });
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onStreamConfigurationRequest (const scope::StreamConfigurationRequest& e)
{
    return addStreamConfigValues (e);
}

Handler::Result EventListViewHandler::onStreamConfigurationNotification (const scope::StreamConfigurationNotification& e)
{
    return addStreamConfigValues (e);
}

Handler::Result EventListViewHandler::onFunctionBlockDiscovery (const scope::FunctionBlockDiscovery& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    const int fb = e.functionBlockNumber ();
    row->addValue ("function block", fb == 0xFF ? juce::String ("all") : fmt::number (fb));
    addNames ("requests", { { e.requestInfo (), "info" }, { e.requestName (), "name" } });
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onFunctionBlockInfoNotification (const scope::FunctionBlockInfoNotification& e)
{
    row->setEvent (scope::packetName (e));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    row->addValue ("active", fmt::flag ((bool) e.active ()));
    row->addValue ("function block", fmt::number ((int) e.functionBlockNumber ()));
    row->addValue ("direction", fmt::direction ((int) e.direction ()));
    row->addValue ("UI hint", fmt::uiHint ((int) e.uiHint ()));
    row->addValue ("MIDI 1.0 port", fmt::midi1Port ((int) e.midi1 ()));
    const int fg        = e.firstGroup ();
    const int ng        = e.numGroups ();
    juce::String grpStr = fmt::number (fg + 1);
    if (ng > 1)
        grpStr += "-" + fmt::number (fg + ng);
    row->addValue ("groups", grpStr);
    row->addValue ("MIDI-CI", fmt::ciVersion ((int) e.midiCiVersion ()));
    row->addValue ("SysEx 8 streams", fmt::number ((int) e.maxSysex8Streams ()));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onFunctionBlockNameNotification (const scope::StreamText& e)
{
    return addStreamTextValues (e);
}

Handler::Result EventListViewHandler::onStartOfClip (const scope::StartOfClip& e)
{
    row->setEvent (scope::packetName (e));
    return Handler::Result::ok;
}

Handler::Result EventListViewHandler::onEndOfClip (const scope::EndOfClip& e)
{
    row->setEvent (scope::packetName (e));
    return Handler::Result::ok;
}

// ---------------------------------------------------------------------------

Handler::Result EventListViewHandler::onPacket (const scope::Packet& event)
{
    // no specific display for this packet
    row->markFallback ();
    row->setEvent (scope::packetName (event));
    if (!settings->umpShowParsedData)
        return Handler::Result::ok;
    const uint32_t w[] { event.word (0), event.size () > 1 ? event.word (1) : 0u };
    row->addValue ("d0", fmt::words ({ w, 1 }));
    row->addValue ("d1", fmt::words ({ w + 1, 1 }));
    return Handler::Result::ok;
}
