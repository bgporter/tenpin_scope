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

#include "midi/ump/channelVoice2.h"
#include "midi/ump/systemCommon.h"

class Test_Endpoint : public TestSuite
{
public:
    Test_Endpoint ()
    : TestSuite ("Endpoint", "controller")
    {
    }

    /// A TrafficSource the test fills and inspects.
    struct FakeSource : public TrafficSource
    {
        std::vector<std::pair<scope::Packet, double>> waiting;
        std::vector<scope::Packet> sent;
        bool accept { true };
        int clears { 0 };

        void poll (const Receive& receive) override
        {
            for (const auto& [packet, time] : waiting)
                receive (packet, time);
            waiting.clear ();
        }
        bool send (std::span<const scope::Packet> packets) override
        {
            if (!accept)
                return false;
            sent.insert (sent.end (), packets.begin (), packets.end ());
            return true;
        }
        void clear () override
        {
            ++clears;
            waiting.clear ();
        }
    };

    /// An endpoint on a fake source, in a fresh app context.
    struct Rig
    {
        AppContext context { juce::File () };
        RuntimeContext runtime { context };
        MidiProperties midiProperties { runtime };
        CaptureClock clock;
        FakeSource* source { nullptr };
        std::unique_ptr<Endpoint> endpoint;

        Rig ()
        {
            // another endpoint first, so this one's index is not 0
            context.capture->addEndpoint ("Other");
            auto fake = std::make_unique<FakeSource> ();
            source    = fake.get ();
            endpoint  = std::make_unique<Endpoint> (std::move (fake), Endpoint::Identity { {}, "Fake" }, midiProperties,
                                                    context, clock, nullptr);
            // a device that is there: it can be sent to
            endpoint->getMidiEndpointProperties ().isOutputAlive = true;
        }

        scope::CaptureLog& log () { return context.capture->log; }
        /// The i-th record in the log, as a packet.
        scope::Packet packetAt (uint64_t i) { return log ().packet (log ().firstSequence () + i); }
    };

    void runTest () override
    {
        using namespace scope;

        test ("registers itself: properties in the endpoint list, a capture index, its name",
              [&] ()
              {
                  Rig rig;
                  auto& props = rig.endpoint->getMidiEndpointProperties ();
                  expectEquals (rig.endpoint->getEndpointIndex (), 1);
                  expectEquals (props.endpointIndex.get (), 1);
                  expectEquals (props.name.get (), juce::String ("Fake"));
                  expectEquals (rig.midiProperties.endpoints.getNumChildren (), 1);
                  expect (std::string (rig.context.capture->endpointName (1)) == "Fake");

                  rig.endpoint->setName ("Renamed");
                  expectEquals (props.name.get (), juce::String ("Renamed"));
                  expect (std::string (rig.context.capture->endpointName (1)) == "Renamed");
              });

        test ("its whole identity is set before its properties join the endpoint list",
              [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  MidiProperties midiProperties { runtime };
                  CaptureClock clock;
                  juce::String nameSeen;
#if JUCE_DEBUG
                  bool syntheticSeen { false };
#endif
                  int indexSeen { -1 };
                  midiProperties.endpoints.onChildAdded = [&] (juce::ValueTree& child, int, int)
                  {
                      MidiEndpointProperties props { child };
                      nameSeen      = props.name;
#if JUCE_DEBUG
                      syntheticSeen = props.isSynthetic;
#endif
                      indexSeen     = props.endpointIndex;
                  };
                  Endpoint::Identity identity { {}, "Script" };
#if JUCE_DEBUG
                  identity.synthetic = true;
#endif
                  Endpoint endpoint { std::make_unique<FakeSource> (), identity, midiProperties, context, clock, nullptr };
                  expectEquals (nameSeen, juce::String ("Script"));
#if JUCE_DEBUG
                  expect (syntheticSeen);
#endif
                  expectEquals (indexSeen, endpoint.getEndpointIndex ());
              });

        test ("received packets are recorded as RX with its index, timed on the capture clock",
              [&] ()
              {
                  Rig rig;
                  rig.source->waiting = { { Midi2NoteOn (1, 1, 60, uint16_t (1)), 5.0 },
                                          { TimingClock (1), 5.25 } };
                  rig.endpoint->processPackets ();

                  expectEquals ((int) rig.log ().size (), 2);
                  const auto first  = rig.packetAt (0);
                  const auto second = rig.packetAt (1);
                  expect (first.words () == Packet { Midi2NoteOn (1, 1, 60, uint16_t (1)) }.words ());
                  expect (first.direction == Direction::rx);
                  expectEquals (first.endpointIndex, 1);
                  expectEquals (second.endpointIndex, 1);
                  expectEquals (first.timestamp, 0.0);
                  expectEquals (second.timestamp, 0.25);
              });

        test ("nothing is recorded while recording is paused, globally or for this endpoint",
              [&] ()
              {
                  Rig rig;
                  rig.midiProperties.pause = true;
                  rig.source->waiting      = { { TimingClock (1), 1.0 } };
                  rig.endpoint->processPackets ();
                  expectEquals ((int) rig.log ().size (), 0);

                  rig.midiProperties.pause                         = false;
                  rig.endpoint->getMidiEndpointProperties ().pause = true;
                  rig.source->waiting                              = { { TimingClock (1), 2.0 } };
                  rig.endpoint->processPackets ();
                  expectEquals ((int) rig.log ().size (), 0);

                  rig.endpoint->getMidiEndpointProperties ().pause = false;
                  rig.source->waiting                              = { { TimingClock (1), 3.0 } };
                  rig.endpoint->processPackets ();
                  expectEquals ((int) rig.log ().size (), 1);
                  // packets dropped while paused do not start the capture clock
                  expectEquals (rig.packetAt (0).timestamp, 0.0);
              });

        test ("after packets were dropped while paused, a message's end is not blamed for having no start",
              [&] ()
              {
                  Rig rig;
                  const auto packets = makeSysex7Packets (MidiGroup { 1 }, std::vector<uint8_t> (8, 1));
                  const auto problems = [&rig]
                  {
                      int count = 0;
                      for (auto seq = rig.log ().firstSequence (); seq < rig.log ().endSequence (); ++seq)
                          count += static_cast<int> (rig.log ().specProblems (seq).size ());
                      return count;
                  };

                  rig.source->waiting = { { Packet { packets[1] }, 1.0 } };
                  rig.endpoint->processPackets ();
                  expectEquals (problems (), 1, "an End with no Start");

                  rig.midiProperties.pause = true;
                  rig.source->waiting      = { { Packet { packets[0] }, 2.0 } };
                  rig.endpoint->processPackets ();
                  rig.midiProperties.pause = false;
                  rig.source->waiting      = { { Packet { packets[1] }, 3.0 } };
                  rig.endpoint->processPackets ();
                  expectEquals (problems (), 1, "its Start came while paused");
              });

        test ("a pause during which nothing is dropped leaves a message in progress to be completed",
              [&] ()
              {
                  Rig rig;
                  const auto packets = makeSysex7Packets (MidiGroup { 1 }, std::vector<uint8_t> (8, 1));
                  rig.source->waiting = { { Packet { packets[0] }, 1.0 } };
                  rig.endpoint->processPackets ();
                  rig.midiProperties.pause = true;
                  rig.endpoint->processPackets ();
                  rig.midiProperties.pause = false;
                  rig.source->waiting      = { { Packet { packets[1] }, 2.0 } };
                  rig.endpoint->processPackets ();

                  expectEquals ((int) rig.log ().size (), 3);
                  const auto m = rig.log ().message (rig.log ().endSequence () - 1);
                  expect (!m.incomplete);
                  expectEquals ((int) m.size (), 8);
              });

        test ("a packet dropped while paused, even an unrelated one, ends a message in progress as incomplete",
              [&] ()
              {
                  Rig rig;
                  const auto packets = makeSysex7Packets (MidiGroup { 1 }, std::vector<uint8_t> (8, 1));
                  rig.source->waiting = { { Packet { packets[0] }, 1.0 } };
                  rig.endpoint->processPackets ();
                  rig.endpoint->getMidiEndpointProperties ().pause = true;
                  rig.source->waiting                              = { { TimingClock (1), 2.0 } };
                  rig.endpoint->processPackets ();
                  rig.endpoint->getMidiEndpointProperties ().pause = false;
                  rig.source->waiting                              = { { Packet { packets[1] }, 3.0 } };
                  rig.endpoint->processPackets ();

                  // its Start, what had arrived of it, then the End on its own
                  expectEquals ((int) rig.log ().size (), 3);
                  const auto m = rig.log ().message (rig.log ().firstSequence () + 1);
                  expect (m.incomplete);
                  expectEquals ((int) m.size (), 6);
              });

        test ("before a gap, what is waiting is recorded, and what it began is cut off with it",
              [&] ()
              {
                  Rig rig;
                  const auto packets = makeSysex7Packets (MidiGroup { 1 }, std::vector<uint8_t> (8, 1));
                  rig.source->waiting = { { Packet { packets[0] }, 1.0 } };
                  rig.endpoint->missed ();
                  rig.source->waiting = { { Packet { packets[1] }, 2.0 } };
                  rig.endpoint->processPackets ();

                  // the Start that was waiting, what it began, then the End on its own
                  expectEquals ((int) rig.log ().size (), 3);
                  const auto m = rig.log ().message (rig.log ().firstSequence () + 1);
                  expect (m.incomplete);
                  expectEquals ((int) m.size (), 6);
              });

        test ("its tap is handed every packet received, with the endpoint's index, even while recording is paused",
              [&] ()
              {
                  Rig rig;
                  std::vector<std::pair<int, Packet>> tapped;
                  rig.endpoint->setTap ([&] (int index, const Packet& p) { tapped.emplace_back (index, p); });
                  rig.midiProperties.pause = true;
                  rig.source->waiting      = { { TimingClock (1), 1.0 } };
                  rig.endpoint->processPackets ();
                  expectEquals ((int) rig.log ().size (), 0, "not recorded");
                  expectEquals ((int) tapped.size (), 1, "but heard");
                  expectEquals (tapped.empty () ? -1 : tapped.front ().first, 1);

                  rig.midiProperties.pause = false;
                  rig.source->waiting      = { { TimingClock (1), 2.0 } };
                  rig.endpoint->processPackets ();
                  expectEquals ((int) tapped.size (), 2);
                  expectEquals ((int) rig.log ().size (), 1);
              });

        test ("while paused, the app still answers MIDI-CI through its tap, and the answer goes out unrecorded",
              [&] ()
              {
                  Rig rig;
                  AppResponder responder { { [&] (int, const scope::Message& m) { return rig.endpoint->send (m); }, {}, {}, {} } };
                  rig.endpoint->setTap ([&] (int index, const Packet& p) { responder.receive (index, p); });
                  rig.midiProperties.pause = true;
                  for (const Packet& p : makeSysex7Packets (MidiGroup { 1 }, CiDiscoveryInquiry::make (2, 0x42, {}, 0, 512)))
                      rig.source->waiting.push_back ({ p, 1.0 });
                  rig.endpoint->processPackets ();
                  responder.answerAll ();
                  expect (!rig.source->sent.empty (), "the Reply to Discovery went out");
                  expectEquals ((int) rig.log ().size (), 0, "nothing recorded, either way");
              });

        test ("an ordinary send while paused goes out and is not recorded",
              [&] ()
              {
                  Rig rig;
                  rig.midiProperties.pause = true;
                  const std::vector<uint8_t> bytes { 1, 2, 3 };
                  expect (rig.endpoint->send (scope::Message { MessageType::sysex7, 0, bytes }));
                  expect (!rig.source->sent.empty ());
                  expectEquals ((int) rig.log ().size (), 0);
              });

        test ("a send reaches the source and is recorded as TX; a refused send is not recorded",
              [&] ()
              {
                  Rig rig;
                  const std::vector<Packet> packets { Start (1), Stop (1) };
                  expect (rig.endpoint->send (packets));
                  expectEquals ((int) rig.source->sent.size (), 2);
                  expectEquals ((int) rig.log ().size (), 2);
                  expect (rig.packetAt (0).direction == Direction::tx);
                  expectEquals (rig.packetAt (0).endpointIndex, 1);

                  rig.source->accept = false;
                  expect (!rig.endpoint->send (packets));
                  expectEquals ((int) rig.log ().size (), 2);
              });

        test ("a closing send goes out and is recorded while paused",
              [&] ()
              {
                  Rig rig;
                  rig.midiProperties.pause = true;
                  const std::vector<uint8_t> bytes { 1, 2, 3 };
                  expect (rig.endpoint->sendClosing (scope::Message { MessageType::sysex7, 0, bytes }));
                  expect (!rig.source->sent.empty ());
                  expect (rig.log ().size () > 0);
              });

        test ("a clear tells the source to drop what is waiting",
              [&] ()
              {
                  Rig rig;
                  rig.source->waiting = { { TimingClock (1), 1.0 } };
                  ++rig.runtime.clearEvents;
                  expectEquals (rig.source->clears, 1);
                  rig.endpoint->processPackets ();
                  expectEquals ((int) rig.log ().size (), 0);
              });

        test ("counts reach the properties",
              [&] ()
              {
                  Rig rig;
                  rig.source->waiting = { { TimingClock (1), 1.0 }, { TimingClock (1), 1.1 } };
                  rig.endpoint->processPackets ();
                  const std::vector<Packet> out { Start (1) };
                  rig.endpoint->send (out);
                  rig.endpoint->updateCounts ();
                  expectEquals (rig.endpoint->getMidiEndpointProperties ().rxCount.get (), 2);
                  expectEquals (rig.endpoint->getMidiEndpointProperties ().txCount.get (), 1);
              });
    }
};

static Test_Endpoint testEndpoint;
