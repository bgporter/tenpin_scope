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

#include <juce_core/juce_core.h>

#include "midi/ci/ciMessage.h"
#include "midi/ci/peMessage.h"
#include "midi/ump/channelVoice1.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/flexData.h"
#include "midi/ump/stream.h"
#include "midi/ump/sysex7.h"
#include "midi/ump/sysex8.h"
#include "midi/ump/systemCommon.h"
#include "midi/ump/utility.h"

class Test_Address : public TestSuite
{
public:
    Test_Address ()
    : TestSuite ("Address", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;
        const std::optional<int> none;

        test ("packet group - every grouped packet type carries its group",
              [&] ()
              {
                  // constructors take one-based groups and channels
                  expect (groupOf (TimingClock (3)) == 2);
                  expect (groupOf (Midi1NoteOn (MidiGroup (4), MidiChannel (1), MidiByte (60), MidiByte (1))) == 3);
                  expect (groupOf (Midi2NoteOn (5, 1, 60, uint16_t (1))) == 4);
                  expect (groupOf (flexPacket (6, FlexDataAddress::group, 0)) == 5);
                  expect (groupOf (sysex8Packet (7)) == 6);
              });

        test ("packet group - utility and stream packets have none",
              [&] ()
              {
                  expect (groupOf (NoOp ()) == none);
                  expect (groupOf (EndpointDiscovery (1, 1, true, true, true, true, true)) == none);
              });

        test ("packet channel - MIDI 1 and MIDI 2 channel voice carry their channel",
              [&] ()
              {
                  expect (channelOf (Midi1NoteOn (MidiGroup (1), MidiChannel (9), MidiByte (60), MidiByte (1))) == 8);
                  expect (channelOf (Midi2NoteOn (1, 12, 60, uint16_t (1))) == 11);
                  expect (channelOf (Midi2PitchBend (1, 3, int32_t (0))) == 2);
              });

        test ("packet channel - flex data only when channel-addressed",
              [&] ()
              {
                  expect (channelOf (flexPacket (1, FlexDataAddress::channel, 4)) == 4);
                  expect (channelOf (flexPacket (1, FlexDataAddress::group, 4)) == none);
              });

        test ("packet channel - other packets have none",
              [&] ()
              {
                  expect (channelOf (TimingClock (1)) == none);
                  expect (channelOf (NoOp ()) == none);
                  expect (channelOf (sysex8Packet (1)) == none);
                  expect (channelOf (EndpointDiscovery (1, 1, true, true, true, true, true)) == none);
              });

        test ("message group - every message but stream text carries its group",
              [&] ()
              {
                  expect (groupOf (scope::Message { MessageType::sysex7, 3, {} }) == 3);
                  expect (groupOf (scope::Message { MessageType::mixedDataSet, 9, {} }) == 9);
                  expect (groupOf (TextMessage (2, 0, static_cast<int> (FlexDataAddress::group), 0, 0, {})) == 2);
                  expect (groupOf (ciMessage (5, 0x7F)) == 5);
                  expect (groupOf (TextMessage (0x03, 0, {})) == none);
              });

        test ("message channel - flex data text only when channel-addressed",
              [&] ()
              {
                  expect (channelOf (TextMessage (0, 6, static_cast<int> (FlexDataAddress::channel), 0, 0, {})) == 6);
                  expect (channelOf (TextMessage (0, 6, static_cast<int> (FlexDataAddress::group), 0, 0, {}))
                          == none);
              });

        test ("message channel - a CI or PE device ID 0-15 counts as the channel",
              [&] ()
              {
                  expect (channelOf (ciMessage (0, 0)) == 0);
                  expect (channelOf (ciMessage (0, 15)) == 15);
                  expect (channelOf (ciMessage (0, CiDeviceId::group)) == none);
                  expect (channelOf (ciMessage (0, CiDeviceId::functionBlock)) == none);

                  const auto payload = PeMessage::make ("{}", "");
                  expect (channelOf (PeMessage { 0, { CiType::peNotify, 2, 7, 1, 2, 0 }, payload }) == 7);
                  expect (channelOf (PeMessage { 0, { CiType::peNotify, 2, 0x7E, 1, 2, 0 }, payload }) == none);
                  expect (channelOf (PeMessage { 0, { CiType::peNotify, 2, 0x7F, 1, 2, 0 }, payload }) == none);
              });

        test ("addressOf - a record's group and channel together",
              [&] ()
              {
                  const auto note = addressOf (Midi2NoteOn (5, 12, 60, uint16_t (1)));
                  expect (note.group == 4);
                  expect (note.channel == 11);
                  const auto text = addressOf (TextMessage (0x03, 0, {}));
                  expect (text.group == none);
                  expect (text.channel == none);
              });

        test ("message channel - other messages have none",
              [&] ()
              {
                  expect (channelOf (scope::Message { MessageType::sysex7, 0, {} }) == none);
                  expect (channelOf (scope::Message { MessageType::sysex8, 0, {} }) == none);
                  expect (channelOf (scope::Message { MessageType::mixedDataSet, 0, {} }) == none);
                  expect (channelOf (TextMessage (0x03, 0, {})) == none);
              });
    }

private:
    static scope::Packet sysex8Packet (int group)
    {
        const std::array<uint8_t, 4> data { 1, 2, 3, 4 };
        return scope::makeSysex8Packets (group, 0, data).front ();
    }

    static scope::Packet flexPacket (int group, FlexDataAddress address, int channel)
    {
        scope::FlexData flex { scope::SetTempo (group, 120.0) };
        flex.address (address);
        flex.channel (channel);
        return flex;
    }

    /// A CI message on a zero-based group; its payload lives in \c ciPayload, so it is valid until the next call.
    scope::Message ciMessage (int group, int deviceId)
    {
        ciPayload = scope::CiWriter (scope::CiType::discoveryInquiry, scope::ciMessageFormatLatest, 1,
                                     scope::ciBroadcastMuid, deviceId)
                        .take ();
        return scope::Message { scope::MessageType::ci, group, ciPayload };
    }

    std::vector<uint8_t> ciPayload;
};

static Test_Address testAddress;
