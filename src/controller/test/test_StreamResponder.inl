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

#include "midi/check/packetCheck.h"
#include "midi/message/message.h"
#include "midi/capture/ingest.h"
#include "midi/ump/stream.h"

/// The app's own endpoint answering UMP Stream messages; every answer is read back as capture reads it, through Ingest.
class Test_StreamResponder : public TestSuite
{
public:
    Test_StreamResponder ()
    : TestSuite ("StreamResponder", "controller")
    {
    }

    /// What the responder sent back, recorded as an endpoint records what it receives.
    struct Heard
    {
        scope::CaptureLog log;
        scope::Ingest ingest { log };

        explicit Heard (const std::vector<scope::Packet>& answer)
        {
            for (auto p : answer)
            {
                p.direction     = scope::Direction::rx;
                p.endpointIndex = 0;
                ingest.receive (p);
            }
        }
        /// The packets, in order.
        std::vector<scope::Packet> packets () const
        {
            std::vector<scope::Packet> list;
            for (auto s = log.firstSequence (); s < log.endSequence (); ++s)
                if (log.kind (s) == scope::RecordKind::packet)
                    list.push_back (log.packet (s));
            return list;
        }
        /// The Stream statuses of the packets, in order.
        std::vector<int> statuses () const
        {
            std::vector<int> list;
            for (const auto& p : packets ())
                list.push_back (scope::Stream (p).status ());
            return list;
        }
        /// The statuses in order, a text's packets counted once.
        std::vector<int> kinds () const
        {
            auto list = statuses ();
            list.erase (std::unique (list.begin (), list.end ()), list.end ());
            return list;
        }
        /// The statuses, as text, for a failure message.
        juce::String statusText () const
        {
            juce::StringArray list;
            for (const auto status : statuses ())
                list.add (juce::String::toHexString (status));
            return "got " + list.joinIntoString (" ");
        }
        /// The first packet with this status, if any.
        std::optional<scope::Packet> first (int status) const
        {
            for (const auto& p : packets ())
                if (scope::Stream (p).status () == status)
                    return p;
            return std::nullopt;
        }
        /// The texts of the assembled stream text messages with this status.
        std::vector<juce::String> texts (int status) const
        {
            std::vector<juce::String> list;
            for (auto s = log.firstSequence (); s < log.endSequence (); ++s)
            {
                if (log.kind (s) != scope::RecordKind::message)
                    continue;
                const auto m = log.message (s);
                if (m.type != scope::MessageType::streamText)
                    continue;
                const scope::TextMessage t { m };
                if (t.status () == status)
                    list.push_back (juce::String::fromUTF8 (t.text ().data (), (int) t.text ().size ()));
            }
            return list;
        }
    };

    static StreamDescription self (const juce::String& name = "10-Pin Scope")
    {
        scope::CiDeviceIdentity identity;
        identity.manufacturer = { 0x00, 0x03, 0x06 };
        identity.family       = 1;
        identity.model        = 0x0102;
        identity.revision     = { 1, 2, 3, 0 };
        return { name, identity, "0123456789ABCDEF" };
    }

    static scope::Packet endpointDiscovery (bool info, bool identity, bool name, bool productId, bool config)
    {
        return scope::EndpointDiscovery (1, 1, info, identity, name, productId, config);
    }

    void runTest () override
    {
        using namespace scope;

        test ("Endpoint Discovery asking for everything gets every notification, in filter bit order", [&] ()
              {
                  const Heard heard { StreamResponder { self () }.answer (endpointDiscovery (true, true, true, true, true)) };
                  expect (heard.kinds ()
                              == std::vector<int> { StreamStatus::endpointInfoNotification,
                                                    StreamStatus::deviceIdentityNotification,
                                                    StreamStatus::endpointNameNotification,
                                                    StreamStatus::productInstanceId,
                                                    StreamStatus::streamConfigNotification },
                         heard.statusText ());
              });

        test ("the Endpoint Info Notification: UMP 1.1, MIDI 2.0 protocol only, no JR Timestamps, 1 static block",
              [&] ()
              {
                  const Heard heard { StreamResponder { self () }.answer (endpointDiscovery (true, false, false, false, false)) };
                  expect (heard.statuses () == std::vector<int> { StreamStatus::endpointInfoNotification });
                  const EndpointInfoNotification info { heard.first (StreamStatus::endpointInfoNotification).value_or (Packet {}) };
                  expectEquals (info.umpVersionMajor (), 1);
                  expectEquals (info.umpVersionMinor (), 1);
                  expect (info.midi2Protocol ());
                  expect (!info.midi1Protocol ());
                  expect (!info.rxJrTimestamp () && !info.txJrTimestamp ());
                  expectEquals (info.numFunctionBlocks (), 1);
                  expect (info.staticFunctionBlocks ());
              });

        test ("the Device Identity Notification carries the identity it was published with", [&] ()
              {
                  const Heard heard { StreamResponder { self () }.answer (endpointDiscovery (false, true, false, false, false)) };
                  expect (heard.statuses () == std::vector<int> { StreamStatus::deviceIdentityNotification });
                  const DeviceIdentityNotification id { heard.first (StreamStatus::deviceIdentityNotification).value_or (Packet {}) };
                  expectEquals (id.mfrId1 (), 0x00);
                  expectEquals (id.mfrId2 (), 0x03);
                  expectEquals (id.mfrId3 (), 0x06);
                  expectEquals (id.deviceFamily (), 1);
                  expectEquals (id.modelNumber (), 0x0102);
                  expectEquals (id.swRev1 (), 1);
                  expectEquals (id.swRev2 (), 2);
                  expectEquals (id.swRev3 (), 3);
                  expectEquals (id.swRev4 (), 0);
              });

        test ("the endpoint name and Product Instance ID come as text, a long name in several packets", [&] ()
              {
                  const juce::String longName { "10-Pin Scope on the studio computer, upstairs" };
                  const Heard heard { StreamResponder { self (longName) }.answer (endpointDiscovery (false, false, true, true, false)) };
                  expect (heard.texts (StreamStatus::endpointNameNotification) == std::vector<juce::String> { longName });
                  expect (heard.texts (StreamStatus::productInstanceId) == std::vector<juce::String> { "0123456789ABCDEF" });
              });

        test ("Endpoint Discovery asking for nothing gets nothing", [&] ()
              { expect (StreamResponder { self () }.answer (endpointDiscovery (false, false, false, false, false)).empty ()); });

        test ("Function Block Discovery for block 0 or every block gets block 0's info and name, per its filter bits",
              [&] ()
              {
                  for (const int block : { 0, 0xFF })
                  {
                      const Heard both { StreamResponder { self () }.answer (FunctionBlockDiscovery (block, true, true)) };
                      expect (both.kinds ()
                                  == std::vector<int> { StreamStatus::functionBlockInfoNotification,
                                                        StreamStatus::functionBlockNameNotification },
                              "block " + juce::String (block));
                      const FunctionBlockInfoNotification info { both.first (StreamStatus::functionBlockInfoNotification).value_or (Packet {}) };
                      expect (info.active ());
                      expectEquals (info.functionBlockNumber (), 0);
                      expectEquals (info.uiHint (), 3, "sender and receiver");
                      expectEquals (info.midi1 (), 0, "not MIDI 1.0");
                      expectEquals (info.direction (), 3, "bidirectional");
                      expectEquals (info.firstGroup (), 0, "group 1");
                      expectEquals (info.numGroups (), 16);
                      expectEquals (info.midiCiVersion (), 2);
                      expectEquals (info.maxSysex8Streams (), 0);
                      expect (both.texts (StreamStatus::functionBlockNameNotification) == std::vector<juce::String> { "10-Pin Scope" });
                  }
                  const Heard infoOnly { StreamResponder { self () }.answer (FunctionBlockDiscovery (0, true, false)) };
                  expect (infoOnly.statuses () == std::vector<int> { StreamStatus::functionBlockInfoNotification });
                  const Heard nameOnly { StreamResponder { self () }.answer (FunctionBlockDiscovery (0, false, true)) };
                  expect (nameOnly.kinds () == std::vector<int> { StreamStatus::functionBlockNameNotification });
              });

        test ("Function Block Discovery for a block it does not have gets nothing", [&] ()
              { expect (StreamResponder { self () }.answer (FunctionBlockDiscovery (1, true, true)).empty ()); });

        test ("the block name is the endpoint name cut to 91 bytes, never mid-character", [&] ()
              {
                  // 90 ASCII bytes, then a 2-byte character that would end at byte 92
                  const auto name = juce::String::repeatedString ("a", 90) + juce::String::fromUTF8 ("\xc3\xa9") + "b";
                  const Heard heard { StreamResponder { self (name) }.answer (FunctionBlockDiscovery (0, false, true)) };
                  expect (heard.texts (StreamStatus::functionBlockNameNotification)
                          == std::vector<juce::String> { juce::String::repeatedString ("a", 90) });
              });

        test ("a Stream Configuration Request gets the current setup, MIDI 2.0 without JR Timestamps, whatever it asks",
              [&] ()
              {
                  for (const auto& [protocol, rx, tx] : { std::tuple { 0x02, false, false }, std::tuple { 0x01, true, true } })
                  {
                      const Heard heard { StreamResponder { self () }.answer (StreamConfigurationRequest (protocol, rx, tx)) };
                      expect (heard.statuses () == std::vector<int> { StreamStatus::streamConfigNotification });
                      const StreamConfigurationNotification config { heard.first (StreamStatus::streamConfigNotification).value_or (Packet {}) };
                      expectEquals (config.protocol (), 0x02);
                      expect (!config.rxJrTimestamp () && !config.txJrTimestamp ());
                  }
              });

        test ("nothing it answers with has a spec problem", [&] ()
              {
                  // a name long enough to take several packets, in characters of more than one byte
                  const StreamResponder responder { self (juce::String::repeatedString (juce::CharPointer_UTF8 ("\xc3\xa9"), 40)) };
                  int checked = 0;
                  for (const Packet& ask : std::initializer_list<Packet> {
                           endpointDiscovery (true, true, true, true, true), FunctionBlockDiscovery (0xFF, true, true),
                           StreamConfigurationRequest (0x02, false, false) })
                  {
                      expect (umpSpecProblems (ask).empty ());
                      for (const auto& answer : responder.answer (ask))
                      {
                          expect (umpSpecProblems (answer).empty (), juce::String::toHexString ((int) answer.word (0)));
                          ++checked;
                      }
                  }
                  expect (checked > 10);
              });

        test ("what it does not answer gets nothing: notifications, and messages that are not Stream messages", [&] ()
              {
                  const StreamResponder responder { self () };
                  expect (responder.answer (EndpointInfoNotification (1, 1, true, 1, true, false, false, false)).empty ());
                  expect (responder.answer (StreamConfigurationNotification (2, false, false)).empty ());
                  const uint32_t noteOn[] { 0x40903C00, 0x80000000 };
                  expect (responder.answer (Packet { noteOn, 2 }).empty ());
              });
    }
};

static Test_StreamResponder test_StreamResponder;
