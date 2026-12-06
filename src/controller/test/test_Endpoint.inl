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
    static int StreamStatusOf (const scope::Packet& p) { return scope::Stream (p).status (); }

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
                  bool syntheticSeen { false };
                  int indexSeen { -1 };
                  midiProperties.endpoints.onChildAdded = [&] (juce::ValueTree& child, int, int)
                  {
                      MidiEndpointProperties props { child };
                      nameSeen      = props.name;
                      syntheticSeen = props.isSynthetic;
                      indexSeen     = props.endpointIndex;
                  };
                  Endpoint endpoint { std::make_unique<FakeSource> (), Endpoint::Identity { {}, "Script", true },
                                      midiProperties, context, clock, nullptr };
                  expectEquals (nameSeen, juce::String ("Script"));
                  expect (syntheticSeen);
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

        test ("queryDeviceInfo sends Endpoint and Function Block discovery, recorded as TX, and marks the query",
              [&] ()
              {
                  Rig rig;
                  expect (rig.endpoint->queryDeviceInfo ());
                  expectEquals ((int) rig.source->sent.size (), 2);
                  expect (StreamStatusOf (rig.source->sent[0]) == StreamStatus::endpointDiscovery);
                  expect (StreamStatusOf (rig.source->sent[1]) == StreamStatus::functionBlockDiscovery);
                  expect (FunctionBlockDiscovery (rig.source->sent[1]).functionBlockNumber () == 0xFF);
                  expectEquals ((int) rig.log ().size (), 2);
                  expect (rig.packetAt (0).direction == Direction::tx);
                  auto& info = rig.endpoint->getMidiEndpointProperties ().deviceInfo;
                  expect (info.queried.get ());
                  expect (info.status () == DeviceInfo::Status::waiting);
              });

        test ("a refused query is not marked as asked; the synthetic endpoint is never asked",
              [&] ()
              {
                  Rig rig;
                  rig.source->accept = false;
                  expect (!rig.endpoint->queryDeviceInfo ());
                  expect (!rig.endpoint->getMidiEndpointProperties ().deviceInfo.queried.get ());

                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  MidiProperties midiProperties { runtime };
                  CaptureClock clock;
                  auto fake       = std::make_unique<FakeSource> ();
                  auto* fakeSrc   = fake.get ();
                  Endpoint script { std::move (fake), Endpoint::Identity { {}, "Script", true }, midiProperties,
                                    context, clock, nullptr };
                  expect (!script.queryDeviceInfo ());
                  expectEquals ((int) fakeSrc->sent.size (), 0);
              });

        test ("a query is not sent while recording is paused, and a new one forgets the old answer",
              [&] ()
              {
                  Rig rig;
                  auto& props = rig.endpoint->getMidiEndpointProperties ();
                  rig.midiProperties.pause = true;
                  expect (!rig.endpoint->queryDeviceInfo ());
                  expectEquals ((int) rig.source->sent.size (), 0);
                  expect (!props.deviceInfo.queried.get ());

                  rig.midiProperties.pause = false;
                  props.deviceInfo.functionBlock (2).name = "Gone";
                  props.deviceInfo.name                  = "Old name";
                  expect (rig.endpoint->queryDeviceInfo ());
                  expect (!props.deviceInfo.findFunctionBlock (2).has_value ());
                  expectEquals (props.deviceInfo.name.get (), juce::String ());
              });

        test ("ensureDeviceInfo asks once per connection; refreshDeviceInfo asks again",
              [&] ()
              {
                  Rig rig;
                  auto& props = rig.endpoint->getMidiEndpointProperties ();
                  ++props.ensureDeviceInfo;
                  expectEquals ((int) rig.source->sent.size (), 2);
                  ++props.ensureDeviceInfo;
                  expectEquals ((int) rig.source->sent.size (), 2);

                  ++props.refreshDeviceInfo;
                  expectEquals ((int) rig.source->sent.size (), 4);

                  props.deviceInfo.markReconnected ();
                  ++props.ensureDeviceInfo;
                  expectEquals ((int) rig.source->sent.size (), 6);
              });

        test ("received Stream replies fill in the endpoint's DeviceInfo",
              [&] ()
              {
                  Rig rig;
                  auto& info = rig.endpoint->getMidiEndpointProperties ().deviceInfo;
                  rig.endpoint->queryDeviceInfo ();
                  rig.source->waiting = { { EndpointInfoNotification (1, 1, true, 2, true, false, false, false), 1.0 },
                                          { FunctionBlockInfoNotification (true, 0, 3, 0, 3, 0, 1, 16, 16), 1.1 } };
                  rig.endpoint->processPackets ();
                  expect (info.hasEndpointInfo.get ());
                  expectEquals (info.numFunctionBlocks.get (), 2);
                  expect (info.findFunctionBlock (0).has_value ());
                  expect (info.status () == DeviceInfo::Status::data);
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
