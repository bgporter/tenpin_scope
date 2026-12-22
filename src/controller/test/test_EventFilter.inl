// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/ump/channelVoice1.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/systemCommon.h"
#include "midi/ump/utility.h"
#include "midi/ump/sysex7.h"
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex8.h"
#include "midi/ci/ciMessage.h"
#include "midi/ci/peMessage.h"
#include "midi/ci/management.h"
#include "midi/capture/ingest.h"

class Test_EventFilter : public TestSuite
{
public:
    Test_EventFilter ()
    : TestSuite ("EventFilter", "!!! category !!!")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        setup (
            [this] ()
            {
                filter   = std::make_unique<EventFilter> ();
                settings = FilterSettings {};
            });

        tearDown (
            [this] ()
            {
                filter = nullptr;
            });

        test ("note on/off - passes by default",
              [&] ()
              {
                  expect (shows (scope::Midi2NoteOn (1, 1, 60, uint16_t (32768))));
                  expect (shows (scope::Midi2NoteOff (1, 1, 60, uint16_t (32768))));
              });

        test ("note on/off - showNoteOnOff blocks notes",
              [&] ()
              {
                  settings.set (Toggle::noteOnOff, false);
                  expect (!shows (scope::Midi2NoteOn (1, 1, 60, uint16_t (32768))));
                  expect (!shows (scope::Midi2NoteOff (1, 1, 60, uint16_t (32768))));
              });

        test ("showChannelVoice blocks all channel voice events",
              [&] ()
              {
                  settings.set (Toggle::channelVoice, false);
                  expect (!shows (scope::Midi2NoteOn (1, 1, 60, uint16_t (32768))));
                  expect (!shows (scope::Midi2NoteOff (1, 1, 60, uint16_t (32768))));
                  expect (!shows (scope::Midi2PolyPressure (1, 1, 60, uint32_t (0))));
                  expect (!shows (scope::Midi2ControlChange (1, 1, 7, uint32_t (0))));
                  expect (!shows (scope::Midi2ProgramChange (1, 1, 0)));
                  expect (!shows (scope::Midi2ChannelPressure (1, 1, uint32_t (0))));
                  expect (!shows (scope::Midi2PitchBend (1, 1, int32_t (0))));
              });

        test ("per-note events - passes by default",
              [&] ()
              {
                  expect (shows (scope::Midi2PolyPressure (1, 1, 60, uint32_t (0))));
                  expect (shows (scope::Midi2PerNotePitchBend (1, 1, 60, int32_t (0))));
                  expect (shows (scope::Midi2PerNoteManagement (1, 1, 60, true, false)));
                  expect (shows (scope::Midi2RegisteredPerNoteController (1, 1, 60, 0, uint32_t (0))));
                  expect (shows (scope::Midi2AssignablePerNoteController (1, 1, 60, 0, uint32_t (0))));
              });

        test ("per-note events - showPerNoteEvents blocks all per-note types",
              [&] ()
              {
                  settings.set (Toggle::perNote, false);
                  expect (!shows (scope::Midi2PolyPressure (1, 1, 60, uint32_t (0))));
                  expect (!shows (scope::Midi2PerNotePitchBend (1, 1, 60, int32_t (0))));
                  expect (!shows (scope::Midi2PerNoteManagement (1, 1, 60, true, false)));
                  expect (!shows (scope::Midi2RegisteredPerNoteController (1, 1, 60, 0, uint32_t (0))));
                  expect (!shows (scope::Midi2AssignablePerNoteController (1, 1, 60, 0, uint32_t (0))));
              });

        test ("control change - passes by default",
              [&] ()
              {
                  expect (shows (scope::Midi2ControlChange (1, 1, 7, uint32_t (0))));
                  expect (shows (scope::Midi2RegisteredController (1, 1, 0, 7, uint32_t (0))));
                  expect (shows (scope::Midi2AssignableController (1, 1, 0, 7, uint32_t (0))));
                  expect (shows (scope::Midi2RelativeRegisteredController (1, 1, 0, 7, int32_t (0))));
                  expect (shows (scope::Midi2RelativeAssignableController (1, 1, 0, 7, int32_t (0))));
              });

        test ("control change - showControlChange blocks all controller types",
              [&] ()
              {
                  settings.set (Toggle::controlChange, false);
                  expect (!shows (scope::Midi2ControlChange (1, 1, 7, uint32_t (0))));
                  expect (!shows (scope::Midi2RegisteredController (1, 1, 0, 7, uint32_t (0))));
                  expect (!shows (scope::Midi2AssignableController (1, 1, 0, 7, uint32_t (0))));
                  expect (!shows (scope::Midi2RelativeRegisteredController (1, 1, 0, 7, int32_t (0))));
                  expect (!shows (scope::Midi2RelativeAssignableController (1, 1, 0, 7, int32_t (0))));
              });

        test ("program change - passes by default",
              [&] () { expect (shows (scope::Midi2ProgramChange (1, 1, 0))); });

        test ("program change - showProgramChange blocks program change",
              [&] ()
              {
                  settings.set (Toggle::programChange, false);
                  expect (!shows (scope::Midi2ProgramChange (1, 1, 0)));
              });

        test ("channel pressure - passes by default",
              [&] () { expect (shows (scope::Midi2ChannelPressure (1, 1, uint32_t (0)))); });

        test ("channel pressure - showChannelPressure blocks channel pressure",
              [&] ()
              {
                  settings.set (Toggle::channelPressure, false);
                  expect (!shows (scope::Midi2ChannelPressure (1, 1, uint32_t (0))));
              });

        test ("pitch bend - passes by default",
              [&] () { expect (shows (scope::Midi2PitchBend (1, 1, int32_t (0)))); });

        test ("pitch bend - showPitchBend blocks pitch bend",
              [&] ()
              {
                  settings.set (Toggle::pitchBend, false);
                  expect (!shows (scope::Midi2PitchBend (1, 1, int32_t (0))));
              });

        // ---- data 8 ----------------------------------------------------------------------------------------

        test ("data 8 - parent toggle hides sysex 8 and mixed data packets",
              [&] ()
              {
                  const auto sx8 = sysex8Packet ();
                  const auto mds = mdsHeaderPacket ();
                  expect (shows (sx8));
                  expect (shows (mds));
                  settings.set (Toggle::data8, false);
                  expect (!shows (sx8));
                  expect (!shows (mds));
              });

        test ("data 8 - sysex 8 and mixed data packets have their own toggles",
              [&] ()
              {
                  settings.set (Toggle::mixedData, false);
                  expect (shows (sysex8Packet ()));
                  expect (!shows (mdsHeaderPacket ()));
                  settings.set (Toggle::mixedData, true);
                  settings.set (Toggle::sysex8Packets, false);
                  expect (!shows (sysex8Packet ()));
                  expect (shows (mdsHeaderPacket ()));
              });

        // ---- packets and messages are independent ---------------------------------------------------------

        test ("packet toggles do not hide messages",
              [&] ()
              {
                  settings.set (Toggle::sysex7, false);
                  settings.set (Toggle::packets, false);
                  expect (!shows (scope::Midi2NoteOn (1, 1, 60, uint16_t (1))));
                  expect (shows (sysex7Message ()));
                  expect (shows (ciMessage (scope::CiType::discoveryInquiry)));
              });

        test ("message toggles do not hide packets",
              [&] ()
              {
                  settings.set (Toggle::sysex7Message, false);
                  settings.set (Toggle::messages, false);
                  expect (!shows (sysex7Message ()));
                  expect (shows (scope::Midi2NoteOn (1, 1, 60, uint16_t (1))));
              });

        test ("message types - each has its own toggle",
              [&] ()
              {
                  const auto sx7  = sysex7Message ();
                  const auto sx8  = messageOf (scope::MessageType::sysex8);
                  const auto mds  = messageOf (scope::MessageType::mixedDataSet);
                  const auto flex = flexTextMessage (0, 0, FlexDataAddress::group);
                  const auto strm = messageOf (scope::MessageType::streamText);

                  expect (shows (sx7) && shows (sx8) && shows (mds) && shows (flex) && shows (strm));

                  settings.set (Toggle::sysex7Message, false);
                  expect (!shows (sx7) && shows (sx8));
                  settings.set (Toggle::sysex8Message, false);
                  expect (!shows (sx8) && shows (mds));
                  settings.set (Toggle::mixedDataSetMessage, false);
                  expect (!shows (mds) && shows (flex));
                  settings.set (Toggle::flexDataTextMessage, false);
                  expect (!shows (flex) && shows (strm));
                  settings.set (Toggle::streamTextMessage, false);
                  expect (!shows (strm));
              });

        test ("MIDI-CI - PE chunks and PE messages nest under CI, each with its own toggle",
              [&] ()
              {
                  const auto discovery = ciMessage (scope::CiType::discoveryInquiry);
                  const auto chunk     = ciMessage (scope::CiType::peGetPropertyDataInquiry);
                  const auto payload   = scope::PeMessage::make ("{}", "");
                  const scope::PeMessage joined { 0, {}, payload };

                  settings.set (Toggle::peChunks, false);
                  expect (shows (discovery));
                  expect (!shows (chunk));
                  expect (shows (joined));

                  settings.set (Toggle::peChunks, true);
                  settings.set (Toggle::peMessages, false);
                  expect (shows (chunk));
                  expect (!shows (joined));

                  settings.set (Toggle::peMessages, true);
                  settings.set (Toggle::midiCi, false);
                  expect (!shows (discovery));
                  expect (!shows (chunk));
                  expect (!shows (joined));
              });

        test ("MIDI-CI - received CI shows as its SysEx 7 message, as CI, or both, as the toggles choose",
              [&] ()
              {
                  scope::CaptureLog log;
                  scope::Ingest ingest { log };
                  const auto bytes = scope::CiInvalidateMuid::make (1, 0x100, 0x200);
                  for (const auto& s : scope::makeSysex7Packets (1_gr, bytes))
                      ingest.receive (scope::Packet { s });
                  // the message rows shown, oldest first: 's' for SysEx 7, 'c' for MIDI-CI
                  const auto shownMessages = [&] ()
                  {
                      filter->setSettings (settings);
                      std::string shown;
                      for (auto seq = log.firstSequence (); seq < log.endSequence (); ++seq)
                          if (log.kind (seq) == scope::RecordKind::message && filter->accepts (log, seq))
                              shown += log.message (seq).type == scope::MessageType::ci ? 'c' : 's';
                      return shown;
                  };

                  expectEquals (juce::String (shownMessages ()), juce::String ("sc"));

                  settings.set (Toggle::midiCi, false);
                  expectEquals (juce::String (shownMessages ()), juce::String ("s"));

                  settings.set (Toggle::midiCi, true);
                  settings.set (Toggle::sysex7Message, false);
                  expectEquals (juce::String (shownMessages ()), juce::String ("c"));
              });

        test ("MIDI-CI - a PE message's device ID counts as its channel",
              [&] ()
              {
                  const auto payload = scope::PeMessage::make ("{}", "");
                  const scope::PeMessage channel3 { 0, { scope::CiType::peNotify, 2, 2, 1, 2, 0 }, payload };
                  const scope::PeMessage block { 0, { scope::CiType::peNotify, 2, 0x7F, 1, 2, 0 }, payload };
                  settings.channelMask = 0xFFFF & ~(1 << 2);
                  expect (!shows (channel3));
                  expect (shows (block));
              });

        // ---- direction and endpoints -----------------------------------------------------------------------

        test ("direction - RX and TX toggles",
              [&] ()
              {
                  auto rx      = scope::Packet { scope::Midi2NoteOn (1, 1, 60, uint16_t (1)) };
                  auto tx      = rx;
                  tx.direction = scope::Direction::tx;
                  auto txMsg   = sysex7Message ();
                  txMsg.direction = scope::Direction::tx;

                  settings.set (Toggle::tx, false);
                  expect (shows (rx));
                  expect (!shows (tx));
                  expect (!shows (txMsg));
                  settings.set (Toggle::tx, true);
                  settings.set (Toggle::rx, false);
                  expect (!shows (rx));
                  expect (shows (tx));
              });

        test ("muted endpoints",
              [&] ()
              {
                  auto first           = scope::Packet { scope::Midi2NoteOn (1, 1, 60, uint16_t (1)) };
                  first.endpointIndex  = 0;
                  auto second          = first;
                  second.endpointIndex = 1;
                  auto secondMsg          = sysex7Message ();
                  secondMsg.endpointIndex = 1;

                  expect (!filter->isNarrowed ());
                  filter->setEndpointMuted (1, true);
                  expect (filter->isNarrowed ());
                  expect (shows (first));
                  expect (!shows (second));
                  expect (!shows (secondMsg));
                  filter->setEndpointMuted (1, false);
                  expect (shows (second));
                  expect (!filter->isNarrowed ());
              });

        // ---- groups and channels ---------------------------------------------------------------------------

        test ("group filter - tests records with a group",
              [&] ()
              {
                  settings.groupMask = 1 << 1; // group 2 only
                  expect (shows (scope::Midi2NoteOn (2, 1, 60, uint16_t (1))));
                  expect (!shows (scope::Midi2NoteOn (1, 1, 60, uint16_t (1))));
                  expect (!shows (scope::TimingClock (1)));
                  expect (shows (scope::TimingClock (2)));
                  expect (!shows (sysex7Message (0)));
                  expect (shows (sysex7Message (1)));
              });

        test ("group filter - groupless records pass",
              [&] ()
              {
                  settings.groupMask = 0;
                  expect (shows (scope::NoOp ()));
                  expect (shows (scope::EndpointDiscovery (1, 1, true, true, true, true, true)));
                  expect (shows (messageOf (scope::MessageType::streamText)));
              });

        test ("channel filter - tests records with a channel",
              [&] ()
              {
                  settings.channelMask = 1 << 4; // channel 5 only
                  expect (shows (scope::Midi2NoteOn (1, 5, 60, uint16_t (1))));
                  expect (!shows (scope::Midi2NoteOn (1, 3, 60, uint16_t (1))));
                  expect (shows (flexPacket (FlexDataAddress::channel, 4)));
                  expect (!shows (flexPacket (FlexDataAddress::channel, 2)));
                  expect (shows (flexTextMessage (0, 4, FlexDataAddress::channel)));
                  expect (!shows (flexTextMessage (0, 2, FlexDataAddress::channel)));
              });

        test ("channel filter - records without a channel pass",
              [&] ()
              {
                  settings.channelMask = 0;
                  expect (shows (scope::TimingClock (1)));
                  expect (shows (sysex8Packet ()));
                  expect (shows (flexPacket (FlexDataAddress::group, 2)));
                  expect (shows (flexTextMessage (0, 2, FlexDataAddress::group)));
                  expect (shows (sysex7Message ()));
                  expect (shows (scope::NoOp ()));
              });

        test ("channel filter - a CI device ID counts as a channel",
              [&] ()
              {
                  settings.channelMask = 1 << 4; // channel 5 only
                  expect (shows (ciMessage (scope::CiType::discoveryInquiry, 4)));
                  expect (!shows (ciMessage (scope::CiType::discoveryInquiry, 2)));
                  expect (shows (ciMessage (scope::CiType::discoveryInquiry, scope::CiDeviceId::group)));
                  expect (shows (ciMessage (scope::CiType::discoveryInquiry, scope::CiDeviceId::functionBlock)));
              });

        // ---- narrowed --------------------------------------------------------------------------------------

        test ("isNarrowed - reports narrowed settings and muted endpoints",
              [&] ()
              {
                  expect (!filter->isNarrowed ());

                  settings.set (Toggle::peMessages, false);
                  filter->setSettings (settings);
                  expect (filter->isNarrowed ());

                  settings = FilterSettings {};
                  settings.channelMask = 0xFFFE;
                  filter->setSettings (settings);
                  expect (filter->isNarrowed ());

                  filter->setSettings (FilterSettings {});
                  expect (!filter->isNarrowed ());
                  filter->setEndpointMuted (0, true);
                  expect (filter->isNarrowed ());
              });

        // ---- reserved packet types -------------------------------------------------------------------------

        test ("undefined - every reserved packet type answers to Undefined",
              [&] ()
              {
                  for (int type : { 0x6, 0x7, 0x8, 0x9, 0xA, 0xB, 0xC, 0xE })
                  {
                      const auto packet = reservedPacket (type);
                      expect (shows (packet), juce::String (type));
                      settings.set (Toggle::undefined, false);
                      expect (!shows (packet), juce::String (type));
                      settings.set (Toggle::undefined, true);
                  }
              });

        // ---- toggleFor -------------------------------------------------------------------------------------

        test ("toggleFor - each packet message type",
              [&] ()
              {
                  expectToggle (scope::NoOp (), Toggle::utility);
                  expectToggle (scope::TimingClock (1), Toggle::systemCommonRealtime);
                  expectToggle (scope::Midi1NoteOn (MidiGroup (1), MidiChannel (1), MidiByte (60), MidiByte (1)),
                                Toggle::noteOnOff);
                  expectToggle (scope::Sysex7 (MidiGroup (1), SysexStatus::complete, 0), Toggle::sysex7);
                  expectToggle (scope::Midi2NoteOn (1, 1, 60, uint16_t (1)), Toggle::noteOnOff);
                  expectToggle (sysex8Packet (), Toggle::sysex8Packets);
                  expectToggle (flexPacket (FlexDataAddress::group, 0), Toggle::flexData);
                  expectToggle (scope::EndpointDiscovery (1, 1, true, true, true, true, true), Toggle::streamData);
                  for (int type : { 0x6, 0x7, 0x8, 0x9, 0xA, 0xB, 0xC, 0xE })
                      expectToggle (reservedPacket (type), Toggle::undefined);
              });

        test ("toggleFor - each channel voice status group, MIDI 1 and MIDI 2",
              [&] ()
              {
                  using namespace scope;
                  const MidiGroup g (1);
                  const MidiChannel c (1);
                  expectToggle (Midi1NoteOff (g, c, MidiByte (60), MidiByte (0)), Toggle::noteOnOff);
                  expectToggle (Midi1PolyPressure (g, c, MidiByte (60), MidiByte (0)), Toggle::perNote);
                  expectToggle (Midi1ControlChange (g, c, MidiByte (7), MidiByte (0)), Toggle::controlChange);
                  expectToggle (Midi1ProgramChange (g, c, MidiByte (0)), Toggle::programChange);
                  expectToggle (Midi1ChannelPressure (g, c, MidiByte (0)), Toggle::channelPressure);
                  expectToggle (Midi1PitchBend (g, c, MidiWord (0)), Toggle::pitchBend);

                  expectToggle (Midi2NoteOff (1, 1, 60, uint16_t (0)), Toggle::noteOnOff);
                  expectToggle (Midi2PolyPressure (1, 1, 60, uint32_t (0)), Toggle::perNote);
                  expectToggle (Midi2PerNotePitchBend (1, 1, 60, int32_t (0)), Toggle::perNote);
                  expectToggle (Midi2PerNoteManagement (1, 1, 60, true, false), Toggle::perNote);
                  expectToggle (Midi2RegisteredPerNoteController (1, 1, 60, 0, uint32_t (0)), Toggle::perNote);
                  expectToggle (Midi2AssignablePerNoteController (1, 1, 60, 0, uint32_t (0)), Toggle::perNote);
                  expectToggle (Midi2ControlChange (1, 1, 7, uint32_t (0)), Toggle::controlChange);
                  expectToggle (Midi2RegisteredController (1, 1, 0, 7, uint32_t (0)), Toggle::controlChange);
                  expectToggle (Midi2AssignableController (1, 1, 0, 7, uint32_t (0)), Toggle::controlChange);
                  expectToggle (Midi2RelativeRegisteredController (1, 1, 0, 7, int32_t (0)), Toggle::controlChange);
                  expectToggle (Midi2RelativeAssignableController (1, 1, 0, 7, int32_t (0)), Toggle::controlChange);
                  expectToggle (Midi2ProgramChange (1, 1, 0), Toggle::programChange);
                  expectToggle (Midi2ChannelPressure (1, 1, uint32_t (0)), Toggle::channelPressure);
                  expectToggle (Midi2PitchBend (1, 1, int32_t (0)), Toggle::pitchBend);
              });

        test ("toggleFor - sysex 8 vs mixed data set packets",
              [&] ()
              {
                  expectToggle (sysex8Packet (), Toggle::sysex8Packets);
                  expectToggle (mdsHeaderPacket (), Toggle::mixedData);
                  expectToggle (scope::MixedDataSetPayload (1, 0, {}), Toggle::mixedData);
              });

        test ("toggleFor - each message type",
              [&] ()
              {
                  expectToggle (sysex7Message (), Toggle::sysex7Message);
                  expectToggle (messageOf (scope::MessageType::sysex8), Toggle::sysex8Message);
                  expectToggle (messageOf (scope::MessageType::mixedDataSet), Toggle::mixedDataSetMessage);
                  expectToggle (flexTextMessage (0, 0, FlexDataAddress::group), Toggle::flexDataTextMessage);
                  expectToggle (messageOf (scope::MessageType::streamText), Toggle::streamTextMessage);
              });

        test ("toggleFor - CI outside 0x30-0x3F is MIDI-CI, inside is a PE chunk; joined PE is a PE message",
              [&] ()
              {
                  expectToggle (ciMessage (scope::CiType::discoveryInquiry), Toggle::midiCi);
                  expectToggle (ciMessage (0x2F), Toggle::midiCi);
                  expectToggle (ciMessage (0x30), Toggle::peChunks);
                  expectToggle (ciMessage (scope::CiType::peGetPropertyDataInquiry), Toggle::peChunks);
                  expectToggle (ciMessage (0x3F), Toggle::peChunks);
                  expectToggle (ciMessage (0x40), Toggle::midiCi);

                  const auto payload = scope::PeMessage::make ("{}", "");
                  expectToggle (scope::PeMessage { 0, {}, payload }, Toggle::peMessages);
              });
    }

private:
    void expectToggle (const scope::Packet& packet, Toggle expected)
    {
        expect (EventFilter::toggleFor (packet) == expected,
                specOf (EventFilter::toggleFor (packet)).id + juce::String (" for packet ")
                    + juce::String::toHexString (static_cast<int> (packet.word (0))));
    }

    void expectToggle (const scope::Message& message, Toggle expected)
    {
        expect (EventFilter::toggleFor (message) == expected,
                specOf (EventFilter::toggleFor (message)).id + juce::String (" for message type ")
                    + juce::String (static_cast<int> (message.type)));
    }

    /// A one-word packet of a reserved message type.
    static scope::Packet reservedPacket (int type)
    {
        return scope::Packet { scope::Packet::Words { static_cast<uint32_t> (type) << 28, 0, 0, 0 } };
    }

    bool shows (const scope::Packet& packet)
    {
        filter->setSettings (settings);
        return filter->filterPacket (packet);
    }

    bool shows (const scope::Message& message)
    {
        filter->setSettings (settings);
        return filter->filterMessage (message);
    }

    static scope::Packet sysex8Packet ()
    {
        const std::array<uint8_t, 4> data { 1, 2, 3, 4 };
        return scope::makeSysex8Packets (1, 0, data).front ();
    }

    static scope::Packet mdsHeaderPacket () { return scope::MixedDataSetHeader (1, 0, 16, 1, 1, 0, 0, 0, 0); }

    static scope::Packet flexPacket (FlexDataAddress address, int channel)
    {
        scope::FlexData flex { scope::SetTempo (1, 120.0) };
        flex.address (address);
        flex.channel (channel);
        return flex;
    }

    /// A message of any type, with no payload: enough for the type, group and direction tests.
    static scope::Message messageOf (scope::MessageType type, int group = 0)
    {
        return scope::Message { type, group, {} };
    }

    static scope::Message sysex7Message (int group = 0) { return messageOf (scope::MessageType::sysex7, group); }

    static scope::Message flexTextMessage (int group, int channel, FlexDataAddress address)
    {
        return scope::TextMessage (group, channel, static_cast<int> (address), 0, 0, {});
    }

    /// A CI message; its payload lives in \c ciPayload, so it is valid until the next call.
    scope::Message ciMessage (int ciType, int deviceId = scope::CiDeviceId::functionBlock)
    {
        ciPayload = scope::CiWriter (ciType, scope::ciMessageFormatLatest, 1, scope::ciBroadcastMuid, deviceId).take ();
        return scope::Message { scope::MessageType::ci, 0, ciPayload };
    }

    std::vector<uint8_t> ciPayload;
    FilterSettings settings;
    std::unique_ptr<EventFilter> filter;
};

static Test_EventFilter testEventFilter;
