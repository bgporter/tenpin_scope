

#include <juce_core/juce_core.h>

#include "model/appContext.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/systemCommon.h"
#include "midi/ump/utility.h"
#include "midi/ump/sysex7.h"
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex8.h"
#include "midi/ci/ciMessage.h"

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
                context = std::make_unique<AppContext> (juce::File ());
                filter  = std::make_unique<EventFilter> (*context);
                PersistentContext pc { *context };
                evc = std::make_unique<EventViewContext> (pc);
            });

        tearDown (
            [this] ()
            {
                evc     = nullptr;
                filter  = nullptr;
                context = nullptr;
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
                  evc->showNoteOnOff = false;
                  expect (!shows (scope::Midi2NoteOn (1, 1, 60, uint16_t (32768))));
                  expect (!shows (scope::Midi2NoteOff (1, 1, 60, uint16_t (32768))));
              });

        test ("showChannelVoice blocks all channel voice events",
              [&] ()
              {
                  evc->showChannelVoice = false;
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
                  evc->showPerNoteEvents = false;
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
                  evc->showControlChange = false;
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
                  evc->showProgramChange = false;
                  expect (!shows (scope::Midi2ProgramChange (1, 1, 0)));
              });

        test ("channel pressure - passes by default",
              [&] () { expect (shows (scope::Midi2ChannelPressure (1, 1, uint32_t (0)))); });

        test ("channel pressure - showChannelPressure blocks channel pressure",
              [&] ()
              {
                  evc->showChannelPressure = false;
                  expect (!shows (scope::Midi2ChannelPressure (1, 1, uint32_t (0))));
              });

        test ("pitch bend - passes by default",
              [&] () { expect (shows (scope::Midi2PitchBend (1, 1, int32_t (0)))); });

        test ("pitch bend - showPitchBend blocks pitch bend",
              [&] ()
              {
                  evc->showPitchBend = false;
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
                  evc->showSysex8 = false;
                  expect (!shows (sx8));
                  expect (!shows (mds));
              });

        test ("data 8 - sysex 8 and mixed data packets have their own toggles",
              [&] ()
              {
                  evc->showMixedData = false;
                  expect (shows (sysex8Packet ()));
                  expect (!shows (mdsHeaderPacket ()));
                  evc->showMixedData     = true;
                  evc->showSysex8Packets = false;
                  expect (!shows (sysex8Packet ()));
                  expect (shows (mdsHeaderPacket ()));
              });

        // ---- packets and messages are independent ---------------------------------------------------------

        test ("packet toggles do not hide messages",
              [&] ()
              {
                  evc->showSysex7 = false;
                  evc->showUmpData = false;
                  expect (!shows (scope::Midi2NoteOn (1, 1, 60, uint16_t (1))));
                  expect (shows (sysex7Message ()));
                  expect (shows (ciMessage (scope::CiType::discoveryInquiry)));
              });

        test ("message toggles do not hide packets",
              [&] ()
              {
                  evc->showSysex7Message = false;
                  evc->showCombinedData  = false;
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

                  evc->showSysex7Message = false;
                  expect (!shows (sx7) && shows (sx8));
                  evc->showSysex8Message = false;
                  expect (!shows (sx8) && shows (mds));
                  evc->showMixedDataSetMessage = false;
                  expect (!shows (mds) && shows (flex));
                  evc->showFlexDataTextMessage = false;
                  expect (!shows (flex) && shows (strm));
                  evc->showStreamTextMessage = false;
                  expect (!shows (strm));
              });

        test ("MIDI-CI - PE chunks and PE messages nest under CI, each with its own toggle",
              [&] ()
              {
                  const auto discovery = ciMessage (scope::CiType::discoveryInquiry);
                  const auto chunk     = ciMessage (scope::CiType::peGetPropertyDataInquiry);
                  const auto payload   = scope::PeMessage::make ("{}", "");
                  const scope::PeMessage joined { 0, {}, payload };

                  evc->showPeChunks = false;
                  expect (shows (discovery));
                  expect (!shows (chunk));
                  expect (shows (joined));

                  evc->showPeChunks   = true;
                  evc->showPeMessages = false;
                  expect (shows (chunk));
                  expect (!shows (joined));

                  evc->showPeMessages = true;
                  evc->showMidiCI     = false;
                  expect (!shows (discovery));
                  expect (!shows (chunk));
                  expect (!shows (joined));
              });

        test ("MIDI-CI - a PE message's device ID counts as its channel",
              [&] ()
              {
                  const auto payload = scope::PeMessage::make ("{}", "");
                  const scope::PeMessage channel3 { 0, { scope::CiType::peNotify, 2, 2, 1, 2, 0 }, payload };
                  const scope::PeMessage block { 0, { scope::CiType::peNotify, 2, 0x7F, 1, 2, 0 }, payload };
                  evc->channelMask = 0xFFFF & ~(1 << 2);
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

                  evc->showTx = false;
                  expect (shows (rx));
                  expect (!shows (tx));
                  expect (!shows (txMsg));
                  evc->showTx = true;
                  evc->showRx = false;
                  expect (!shows (rx));
                  expect (shows (tx));
              });

        test ("hidden endpoints",
              [&] ()
              {
                  auto first           = scope::Packet { scope::Midi2NoteOn (1, 1, 60, uint16_t (1)) };
                  first.endpointIndex  = 0;
                  auto second          = first;
                  second.endpointIndex = 1;
                  auto secondMsg          = sysex7Message ();
                  secondMsg.endpointIndex = 1;

                  expect (!filter->isNarrowed ());
                  filter->setEndpointHidden (1, true);
                  expect (filter->isNarrowed ());
                  expect (shows (first));
                  expect (!shows (second));
                  expect (!shows (secondMsg));
                  filter->setEndpointHidden (1, false);
                  expect (shows (second));
                  expect (!filter->isNarrowed ());
              });

        // ---- groups and channels ---------------------------------------------------------------------------

        test ("group filter - tests records with a group",
              [&] ()
              {
                  evc->groupMask = 1 << 1; // group 2 only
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
                  evc->groupMask = 0;
                  expect (shows (scope::NoOp ()));
                  expect (shows (scope::EndpointDiscovery (1, 1, true, true, true, true, true)));
                  expect (shows (messageOf (scope::MessageType::streamText)));
              });

        test ("channel filter - tests records with a channel",
              [&] ()
              {
                  evc->channelMask = 1 << 4; // channel 5 only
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
                  evc->channelMask = 0;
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
                  evc->channelMask = 1 << 4; // channel 5 only
                  expect (shows (ciMessage (scope::CiType::discoveryInquiry, 4)));
                  expect (!shows (ciMessage (scope::CiType::discoveryInquiry, 2)));
                  expect (shows (ciMessage (scope::CiType::discoveryInquiry, scope::CiDeviceId::group)));
                  expect (shows (ciMessage (scope::CiType::discoveryInquiry, scope::CiDeviceId::functionBlock)));
              });

        // ---- narrowed --------------------------------------------------------------------------------------

        test ("isNarrowed - reports any narrowed setting",
              [&] ()
              {
                  filter->reload ();
                  expect (!filter->isNarrowed ());

                  evc->showPeMessages = false;
                  filter->reload ();
                  expect (filter->isNarrowed ());
                  evc->showPeMessages = true;

                  evc->channelMask = 0xFFFE;
                  filter->reload ();
                  expect (filter->isNarrowed ());
                  evc->channelMask = 0xFFFF;

                  evc->showTx = false;
                  filter->reload ();
                  expect (filter->isNarrowed ());
                  evc->showTx = true;

                  filter->reload ();
                  expect (!filter->isNarrowed ());
              });

        test ("showEverything - turns every setting back on",
              [&] ()
              {
                  evc->showUmpData          = false;
                  evc->showNoteOnOff        = false;
                  evc->showMixedData        = false;
                  evc->showPeChunks         = false;
                  evc->showPeMessages       = false;
                  evc->showStreamTextMessage = false;
                  evc->showRx               = false;
                  evc->groupMask            = 0x0002;
                  evc->channelMask          = 0;
                  filter->reload ();
                  expect (filter->isNarrowed ());

                  evc->showEverything ();
                  filter->reload ();
                  expect (!filter->isNarrowed ());
              });

        test ("showEverything - leaves hidden endpoints hidden",
              [&] ()
              {
                  filter->setEndpointHidden (0, true);
                  evc->showEverything ();
                  filter->reload ();
                  expect (filter->isNarrowed ());
              });
    }

private:
    bool shows (const scope::Packet& packet)
    {
        filter->reload ();
        return filter->filterPacket (packet);
    }

    bool shows (const scope::Message& message)
    {
        filter->reload ();
        return filter->filterMessage (message);
    }

    static scope::Packet sysex8Packet ()
    {
        const std::array<uint8_t, 4> data { 1, 2, 3, 4 };
        return scope::makeSysex8Packets (1, 0, data).front ();
    }

    static scope::Packet mdsHeaderPacket () { return scope::MixedDataSetHeader (1, 0, 14, 1, 1, 0, 0, 0, 0); }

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
    std::unique_ptr<AppContext> context;
    std::unique_ptr<EventFilter> filter;
    std::unique_ptr<EventViewContext> evc;
};

static Test_EventFilter testEventFilter;
