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

#include "midi/ci/discovery.h"
#include "midi/ci/profile.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/stream.h"
#include "midi/ump/systemCommon.h"
#include "midi/ump/sysex7.h"
#include "model/requestStatus.h"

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
            // a device that is there: it can be sent to
            endpoint->getMidiEndpointProperties ().isOutputAlive = true;
        }

        scope::CaptureLog& log () { return context.capture->log; }
        /// The i-th record in the log, as a packet.
        scope::Packet packetAt (uint64_t i) { return log ().packet (log ().firstSequence () + i); }
    };

    /// The two halves of a MIDI 1.0 device: an input-only endpoint and an output-only one with the same name.
    struct PairRig
    {
        AppContext context { juce::File () };
        RuntimeContext runtime { context };
        MidiProperties midiProperties { runtime };
        CaptureClock clock;
        FakeSource* inSource { nullptr };
        FakeSource* outSource { nullptr };
        std::unique_ptr<Endpoint> input;
        std::unique_ptr<Endpoint> output;

        PairRig ()
        {
            auto in  = std::make_unique<FakeSource> ();
            auto out = std::make_unique<FakeSource> ();
            inSource  = in.get ();
            outSource = out.get ();
            input = std::make_unique<Endpoint> (
                std::move (in), Endpoint::Identity { juce::ump::EndpointId::make (juce::ump::IOKind::src, "in"), "Orba" },
                midiProperties, context, clock, nullptr);
            output = std::make_unique<Endpoint> (
                std::move (out),
                Endpoint::Identity { juce::ump::EndpointId::make (juce::ump::IOKind::dst, "out"), "Orba" },
                midiProperties, context, clock, nullptr);
            // stored as MidiController stores a pairing, then told
            auto& inProps            = input->getMidiEndpointProperties ();
            auto& outProps           = output->getMidiEndpointProperties ();
            inProps.isInputAlive     = true;
            outProps.isOutputAlive   = true;
            inProps.deviceKind       = static_cast<int> (DeviceKind::midi1Paired);
            outProps.deviceKind      = static_cast<int> (DeviceKind::midi1Paired);
            inProps.partnerEndpoint  = output->getEndpointIndex ();
            outProps.partnerEndpoint = input->getEndpointIndex ();
            input->pairingChanged ();
            output->pairingChanged ();
        }
    };

    /// True if this packet is part of a sysex7 message (what MIDI-CI travels in).
    static bool isSysex7 (const scope::Packet& p) { return p.messageType () == 3; }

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

        test ("a function block that claims MIDI-CI is sent a Discovery Inquiry on its first group, once",
              [&] ()
              {
                  Rig rig;
                  auto& info = rig.endpoint->getMidiEndpointProperties ().deviceInfo;
                  rig.endpoint->queryDeviceInfo ();
                  const auto streamPackets = rig.source->sent.size ();

                  rig.source->waiting = { { FunctionBlockInfoNotification (true, 0, 3, 0, 3, 2, 1, 2, 16), 1.0 } };
                  rig.endpoint->processPackets ();
                  // the inquiry is 30 bytes of sysex, which is five 6-byte packets
                  expectEquals ((int) rig.source->sent.size () - (int) streamPackets, 5);
                  expect (isSysex7 (rig.source->sent.back ()));
                  expectEquals (rig.source->sent.back ().group (), 2);
                  expect (info.findFunctionBlock (0)->discoveryRequest ().wentOut ());

                  rig.endpoint->processPackets ();
                  expectEquals ((int) rig.source->sent.size () - (int) streamPackets, 5);
              });

        test ("a block that does not claim MIDI-CI is not sent anything",
              [&] ()
              {
                  Rig rig;
                  rig.endpoint->queryDeviceInfo ();
                  const auto streamPackets = rig.source->sent.size ();
                  rig.source->waiting = { { FunctionBlockInfoNotification (true, 0, 3, 0, 3, 0, 1, 0, 16), 1.0 } };
                  rig.endpoint->processPackets ();
                  expectEquals ((int) rig.source->sent.size (), (int) streamPackets);
              });

        test ("a Discovery Reply that comes back is recorded for its block",
              [&] ()
              {
                  Rig rig;
                  auto& info = rig.endpoint->getMidiEndpointProperties ().deviceInfo;
                  rig.endpoint->queryDeviceInfo ();
                  std::vector<std::pair<Packet, double>> inbound { { FunctionBlockInfoNotification (
                                                                         true, 0, 3, 0, 3, 0, 1, 2, 16),
                                                                     1.0 } };
                  rig.source->waiting = inbound;
                  rig.endpoint->processPackets ();

                  const auto reply = CiDiscoveryReply::make (2, 0x0ABCDEF, appMuid (), CiDeviceIdentity {},
                                                             CiCategory::propertyExchange, 512, 0, 0);
                  for (const auto& p : makeSysex7Packets (MidiGroup { 1 }, reply))
                      rig.source->waiting.push_back ({ p, 1.2 });
                  rig.endpoint->processPackets ();

                  auto block = info.findFunctionBlock (0);
                  expect (block->hasCiReply.get ());
                  expectEquals (block->ciMuid.get (), 0x0ABCDEF);
                  expect (block->supportsPropertyExchange ());
                  expect (!block->supportsProfiles ());
              });

        test ("Discovery, then a Profile Inquiry, then the profiles: a block that does Profiles is asked all the way",
              [&] ()
              {
                  Rig rig;
                  auto& info = rig.endpoint->getMidiEndpointProperties ().deviceInfo;
                  rig.endpoint->queryDeviceInfo ();
                  rig.source->waiting = { { FunctionBlockInfoNotification (true, 0, 3, 0, 3, 0, 1, 2, 16), 1.0 } };
                  rig.endpoint->processPackets ();
                  const auto afterDiscovery = rig.source->sent.size ();

                  const auto reply = CiDiscoveryReply::make (2, 0x0ABCDEF, appMuid (), CiDeviceIdentity {},
                                                             CiCategory::profileConfiguration, 512, 0, 0);
                  for (const auto& p : makeSysex7Packets (MidiGroup { 1 }, reply))
                      rig.source->waiting.push_back ({ p, 1.2 });
                  rig.endpoint->processPackets ();
                  // the 13-byte Profile Inquiry is three packets
                  expectEquals ((int) (rig.source->sent.size () - afterDiscovery), 3);
                  expect (info.findFunctionBlock (0)->profileRequest ().wentOut ());

                  const std::array<ProfileId, 1> on { ProfileId { 0x7E, 1, 2, 3, 4 } };
                  for (const auto& p : makeSysex7Packets (MidiGroup { 1 },
                                                          CiProfileInquiryReply::make (2, 0x0ABCDEF, appMuid (), on, {})))
                      rig.source->waiting.push_back ({ p, 1.4 });
                  rig.endpoint->processPackets ();

                  auto block = info.findFunctionBlock (0);
                  expect (block->profileStatus (DeviceInfo::now ()) == FeatureStatus::data);
                  expectEquals ((int) block->profiles ().size (), 1);
                  expect (block->profiles ().front ().enabled.get ());
              });

        test ("no MIDI-CI Discovery goes out while recording is paused, and does once it is not",
              [&] ()
              {
                  Rig rig;
                  rig.endpoint->queryDeviceInfo ();
                  rig.source->waiting = { { FunctionBlockInfoNotification (true, 0, 3, 0, 3, 0, 1, 2, 16), 1.0 } };
                  rig.endpoint->processPackets ();
                  rig.endpoint->getMidiEndpointProperties ().deviceInfo.functionBlock (1); // no info: never asked
                  // (the first block was asked as it arrived; pausing now must not matter to it)
                  expect (rig.endpoint->getMidiEndpointProperties ().deviceInfo.findFunctionBlock (0)->discoveryRequest ().wentOut ());

                  rig.midiProperties.pause = true;
                  auto late                = rig.endpoint->getMidiEndpointProperties ().deviceInfo.functionBlock (2);
                  late.hasInfo             = true;
                  late.active              = true;
                  late.midiCiVersion       = 2;
                  const auto before        = rig.source->sent.size ();
                  rig.endpoint->processPackets ();
                  expectEquals ((int) rig.source->sent.size (), (int) before);
                  rig.midiProperties.pause = false;
                  rig.endpoint->processPackets ();
                  expect (rig.source->sent.size () > before);
              });

        /// The endpoint's device, asked and answered as far as its ResourceList, with a subscription the device
        /// accepted as "s1".
        auto subscribedRig = [&] (Rig& rig)
        {
            rig.endpoint->queryDeviceInfo ();
            auto& info          = rig.endpoint->getMidiEndpointProperties ().deviceInfo;
            auto block          = info.functionBlock (0);
            block.hasInfo       = true;
            block.active        = true;
            block.numGroups     = 1;
            block.midiCiVersion = 2;
            block.discoveryRequest ().sent (DeviceInfo::now ());
            block.hasCiReply    = true;
            block.ciMuid        = 0x42;
            block.ciCategories  = CiCategory::propertyExchange;
            block.capabilitiesRequest ().sent (DeviceInfo::now ());
            block.hasPeReply    = true;
            block.listRequest ().sent (DeviceInfo::now (), 0);
            block.listRequest ().answered ();
            block.hasResourceList = true;
            auto r         = block.resource ("CurrentMode");
            r.canGet       = false;
            r.canSubscribe = true;
            r.requestSubscribe (true, DeviceInfo::now ());
            r.subscription ()->sent (DeviceInfo::now (), 1);
            r.subscription ()->answered (200, {}, "s1");
            return *r.subscription ();
        };

        test ("pausing recording ends each subscription before sending stops, and unpausing starts it again",
              [&] ()
              {
                  Rig rig;
                  auto sub          = subscribedRig (rig);
                  const auto before = rig.source->sent.size ();
                  rig.midiProperties.pause = true;
                  expect (rig.source->sent.size () > before, "the end went out");
                  expect (sub.suspended.get ());
                  expect (!sub.active.get ());

                  const auto paused = rig.source->sent.size ();
                  rig.endpoint->getMidiEndpointProperties ().pause = true; // paused twice over: nothing more to end
                  rig.endpoint->getMidiEndpointProperties ().pause = false;
                  expectEquals ((int) rig.source->sent.size (), (int) paused);

                  rig.midiProperties.pause = false;
                  expect (sub.subscribeRequest ().isPending () && sub.isStart (), "a start to send");
                  rig.endpoint->processPackets ();
                  expect (rig.source->sent.size () > paused, "the start went out");
                  expect (sub.subscribeRequest ().isOut ());
              });

        test ("pausing this endpoint alone does the same",
              [&] ()
              {
                  Rig rig;
                  auto sub = subscribedRig (rig);
                  rig.endpoint->getMidiEndpointProperties ().pause = true;
                  expect (sub.suspended.get ());
                  rig.endpoint->getMidiEndpointProperties ().pause = false;
                  expect (sub.subscribeRequest ().isPending () && sub.isStart ());
              });

        test ("endSubscriptions (as the app quits) sends an end for each subscription and forgets them",
              [&] ()
              {
                  Rig rig;
                  subscribedRig (rig);
                  const auto before = rig.source->sent.size ();
                  rig.endpoint->endSubscriptions ();
                  expect (rig.source->sent.size () > before);
                  expect (rig.endpoint->getMidiEndpointProperties ().deviceInfo.subscriptions ().empty ());
              });

        test ("on a Synthetic Device, the app fills in the Properties, sets a value and follows a subscription, as with hardware",
              [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  MidiProperties midiProperties { runtime };
                  CaptureClock clock;
                  double deviceTime = 100.0;
                  Endpoint endpoint { std::make_unique<SyntheticDeviceSource> ([&] { return deviceTime; }),
                                      Endpoint::Identity { {}, "Synthetic Device" }, midiProperties, context, clock,
                                      nullptr };
                  endpoint.getMidiEndpointProperties ().isOutputAlive = true;
                  auto info       = endpoint.getMidiEndpointProperties ().deviceInfo;
                  const auto tick = [&] (int times)
                  {
                      for (int i = 0; i < times; ++i)
                      {
                          deviceTime += 0.06;
                          endpoint.processPackets ();
                      }
                  };

                  expect (endpoint.queryDeviceInfo (), "a device, not a script: it is asked");
                  tick (60);
                  expectEquals (info.name.get (), juce::String ("Synthetic Device"));
                  auto block = info.findFunctionBlock (0);
                  expect (block.has_value () && block->hasResourceList.get ());
                  if (!block)
                      return;
                  for (const auto* name : { "DeviceInfo", "CurrentMode", "X-Settings", "X-PatchNames" })
                  {
                      auto r = block->findResource (name);
                      expect (r && r->hasReply.get () && r->status.get () == 200, name);
                  }
                  auto names = block->findResource ("X-PatchNames");
                  expect (names && names->text.get ().contains ("200 "), "the whole list, joined from its chunks");

                  auto mode = *block->findResource ("CurrentMode");
                  expect (mode.requestSet ("\"drum\"", false, "ASCII", DeviceInfo::now ()));
                  tick (10);
                  expect (mode.setStatus (DeviceInfo::now ()) != SetStatus::rejected, mode.setRequest ().failure ());
                  expect (mode.text.get ().contains ("drum"), "read again after the Set: " + mode.text.get ());

                  auto settings = *block->findResource ("X-Settings");
                  expect (settings.requestSubscribe (true, DeviceInfo::now ()));
                  tick (5);
                  expect (settings.isSubscribed ());
                  tick (static_cast<int> (SyntheticDevice::kSettingsPeriod / 0.06) + 2);
                  const auto value = juce::JSON::parse (settings.body.get ().toString ());
                  expectEquals (static_cast<int> (value.getProperty ("volume", {})), 107, "the partial update arrived");
              });

        test ("on a Synthetic Device, the Profiles fill in, switch from their own addresses, and a rejected switch reads as one",
              [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  MidiProperties midiProperties { runtime };
                  CaptureClock clock;
                  double deviceTime = 100.0;
                  Endpoint endpoint { std::make_unique<SyntheticDeviceSource> ([&] { return deviceTime; }),
                                      Endpoint::Identity { {}, "Synthetic Device" }, midiProperties, context, clock,
                                      nullptr };
                  endpoint.getMidiEndpointProperties ().isOutputAlive = true;
                  auto info       = endpoint.getMidiEndpointProperties ().deviceInfo;
                  const auto tick = [&] (int times)
                  {
                      for (int i = 0; i < times; ++i)
                      {
                          deviceTime += 0.06;
                          endpoint.processPackets ();
                      }
                  };

                  expect (endpoint.queryDeviceInfo ());
                  tick (60);
                  auto block = info.findFunctionBlock (0);
                  expect (block.has_value () && block->supportsProfiles () && block->hasProfileReply.get ());
                  if (!block)
                      return;
                  expectEquals ((int) block->profiles ().size (), 3);
                  if (block->profiles ().size () != 3)
                      return;
                  auto channel = block->profile (SyntheticDevice::kChannelProfile, 0);
                  auto onBlock = block->profile (SyntheticDevice::kBlockProfile, CiDeviceId::functionBlock);
                  auto fixed   = block->profile (SyntheticDevice::kFixedProfile, CiDeviceId::functionBlock);
                  expect (!channel.enabled.get ());
                  expect (onBlock.enabled.get ());
                  expect (!fixed.enabled.get ());

                  // switching each one that can be switched, on then off, is reported back from its own address
                  for (auto* p : { &channel, &onBlock })
                  {
                      const bool wasOn = p->enabled.get ();
                      for (const bool on : { !wasOn, wasOn })
                      {
                          expect (p->requestSwitch (on, DeviceInfo::now ()));
                          tick (5);
                          expect (p->switchStatus (DeviceInfo::now ()) == SwitchStatus::idle, requestStatus::profileSwitch (*p, DeviceInfo::now ()).text);
                          expect (p->enabled.get () == on);
                      }
                  }
                  expectEquals (channel.channels.get (), 1, "a channel's profile is one channel wide");

                  // the one that cannot be switched says so at once, not after the wait runs out
                  expect (fixed.requestSwitch (true, DeviceInfo::now ()));
                  tick (5);
                  expect (fixed.switchStatus (DeviceInfo::now ()) == SwitchStatus::rejected);
                  expectEquals (requestStatus::profileSwitch (fixed, DeviceInfo::now ()).text, juce::String ("Rejected: the device kept it off"));
                  expect (!fixed.enabled.get ());
                  expectEquals ((int) block->profiles ().size (), 3, "every report came from a profile's own address");
              });

        test ("on a Synthetic Device, X-ProgramList's links give X-Program its resIds, each read, set and subscribed to by itself",
              [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  MidiProperties midiProperties { runtime };
                  CaptureClock clock;
                  double deviceTime = 100.0;
                  Endpoint endpoint { std::make_unique<SyntheticDeviceSource> ([&] { return deviceTime; }),
                                      Endpoint::Identity { {}, "Synthetic Device" }, midiProperties, context, clock,
                                      nullptr };
                  endpoint.getMidiEndpointProperties ().isOutputAlive = true;
                  auto info       = endpoint.getMidiEndpointProperties ().deviceInfo;
                  const auto tick = [&] (int times)
                  {
                      for (int i = 0; i < times; ++i)
                      {
                          deviceTime += 0.06;
                          endpoint.processPackets ();
                      }
                  };

                  endpoint.queryDeviceInfo ();
                  tick (60);
                  auto block = info.findFunctionBlock (0);
                  auto programs = block ? block->findResource ("X-Program") : std::nullopt;
                  expect (programs.has_value ());
                  if (!programs)
                      return;
                  const auto ids = programs->resIds ();
                  expectEquals ((int) ids.size (), kPePageSize, "the links on the list's first page");
                  if (ids.size () < 4)
                      return;
                  expectEquals (ids[0].resId.get (), juce::String ("p01"));
                  expectEquals (ids[1].resId.get (), juce::String ("p02"), "from \"links\"");
                  expect (ids[0].title.get ().isNotEmpty ());
                  for (auto id : ids)
                      expect (!id.getRequest ().wentOut (), "nothing read because it was found");

                  auto p03 = ids[2];
                  p03.want ();
                  tick (5);
                  expect (p03.hasReply.get () && p03.status.get () == 200);
                  expect (p03.text.get ().contains ("cutoff"), p03.text.get ());

                  auto unknown = *programs->addTypedResId ("p999");
                  unknown.want ();
                  tick (5);
                  expectEquals (unknown.status.get (), 404);

                  expect (p03.requestSet (R"({"/volume":1})", true, "ASCII", DeviceInfo::now ()));
                  tick (10);
                  expectEquals (static_cast<int> (juce::JSON::parse (p03.body.get ().toString ()).getProperty ("volume", {})), 1,
                                "read again after the Set");

                  auto p04 = ids[3];
                  p04.want ();
                  expect (p04.requestSubscribe (true, DeviceInfo::now ()));
                  tick (5);
                  expect (p04.isSubscribed ());
                  const auto before = juce::JSON::parse (p04.body.get ().toString ()).getProperty ("volume", {});
                  tick (static_cast<int> (SyntheticDevice::kProgramPeriod / 0.06) + 2);
                  const auto after = juce::JSON::parse (p04.body.get ().toString ()).getProperty ("volume", {});
                  expect (before != after, "the partial update arrived");
                  expectEquals (static_cast<int> (juce::JSON::parse (p03.body.get ().toString ()).getProperty ("volume", {})), 1,
                                "on that resId alone");
              });

        test ("on a Synthetic Device, X-ProgramList is read a page at a time; a Refresh goes back to its first page",
              [&] ()
              {
                  AppContext context { juce::File () };
                  RuntimeContext runtime { context };
                  MidiProperties midiProperties { runtime };
                  CaptureClock clock;
                  double deviceTime = 100.0;
                  Endpoint endpoint { std::make_unique<SyntheticDeviceSource> ([&] { return deviceTime; }),
                                      Endpoint::Identity { {}, "Synthetic Device" }, midiProperties, context, clock,
                                      nullptr };
                  endpoint.getMidiEndpointProperties ().isOutputAlive = true;
                  auto info       = endpoint.getMidiEndpointProperties ().deviceInfo;
                  const auto tick = [&] (int times)
                  {
                      for (int i = 0; i < times; ++i)
                      {
                          deviceTime += 0.06;
                          endpoint.processPackets ();
                      }
                  };
                  const auto find = [&] (const char* name) { return info.findFunctionBlock (0)->findResource (name); };
                  const auto readOf = [] (ResourceInfo& r)
                  { return juce::String (r.entriesRead.get ()) + " of " + juce::String (r.totalCount.get ()); };

                  endpoint.queryDeviceInfo ();
                  tick (60);
                  auto list = find ("X-ProgramList");
                  expect (list.has_value ());
                  if (!list)
                      return;
                  expectEquals (readOf (*list), juce::String ("50 of 128"));
                  expectEquals ((int) find ("X-Program")->resIds ().size (), 50);
                  find ("X-Program")->addTypedResId ("p101");

                  expect (list->requestReadMore ());
                  tick (10);
                  expectEquals (readOf (*list), juce::String ("100 of 128"));
                  expectEquals ((int) find ("X-Program")->resIds ().size (), 101, "with p101, typed");
                  const auto value = juce::JSON::parse (list->body.get ().toString ());
                  expectEquals (value[50]["title"].toString (), value[50].hasProperty ("link")
                                                                    ? value[50]["link"][0]["title"].toString ()
                                                                    : value[50]["links"][0]["title"].toString (),
                                "entries 51 on follow the first 50, in order");

                  expect (list->requestReadMore ());
                  tick (10);
                  expectEquals (readOf (*list), juce::String ("128 of 128"));
                  expect (!list->canReadMore (), "Read more is gone");
                  auto programs = *find ("X-Program");
                  expectEquals ((int) programs.resIds ().size (), 128);

                  // a subscribed resId linked only from a later page (and p101, typed before its page was read)
                  auto p120 = *programs.findResId ("p120");
                  p120.want ();
                  expect (p120.requestSubscribe (true, DeviceInfo::now ()));
                  tick (10);
                  expect (p120.isSubscribed ());

                  endpoint.queryDeviceInfo ();
                  tick (60);
                  auto again = find ("X-ProgramList");
                  expect (again.has_value ());
                  if (!again)
                      return;
                  expectEquals (readOf (*again), juce::String ("50 of 128"), "the first page");
                  auto programsAgain = *find ("X-Program");
                  expectEquals ((int) programsAgain.resIds ().size (), 52, "the first page's links, and the two that stay");
                  expect (programsAgain.findResId ("p101").has_value ());
                  expect (programsAgain.findResId ("p120").has_value () && programsAgain.findResId ("p120")->isSubscribed ());
                  expect (!programsAgain.findResId ("p51").has_value (), "linked only from a page not read again");
              });

        test ("the output half of a MIDI 1.0 pair makes up a block on the input half and asks it, no Stream inquiries",
              [&] ()
              {
                  PairRig rig;
                  auto& inInfo = rig.input->getMidiEndpointProperties ().deviceInfo;
                  expect (rig.output->asks ());
                  expect (!rig.input->asks ());

                  expect (!rig.input->queryDeviceInfo ()); // the input half cannot send
                  expect (rig.output->queryDeviceInfo ());
                  expect (inInfo.queried.get ());
                  expect (!rig.output->getMidiEndpointProperties ().deviceInfo.queried.get ());
                  expectEquals ((int) rig.outSource->sent.size (), 0);

                  auto block = inInfo.findFunctionBlock (0);
                  expect (block.has_value ());
                  expect (block->ciAssumed.get ());
                  expectEquals (block->midi1.get (), (int) FunctionBlockInfo::midi1Unrestricted);

                  rig.output->processPackets ();
                  expect (rig.outSource->sent.size () > 0);
                  expect (isSysex7 (rig.outSource->sent.front ()));
                  expectEquals ((int) rig.inSource->sent.size (), 0);
                  expect (block->ciStatus (DeviceInfo::now ()) == CiStatus::waiting);
              });

        test ("a Discovery Reply on the input half is recorded on the pair's one DeviceInfo",
              [&] ()
              {
                  PairRig rig;
                  auto& inInfo = rig.input->getMidiEndpointProperties ().deviceInfo;
                  rig.output->queryDeviceInfo ();
                  rig.output->processPackets ();

                  const auto reply = CiDiscoveryReply::make (1, 0x0000042, appMuid (), CiDeviceIdentity {},
                                                             CiCategory::profileConfiguration, 512);
                  for (const auto& p : makeSysex7Packets (MidiGroup { 1 }, reply))
                      rig.inSource->waiting.push_back ({ p, 2.0 });
                  rig.input->processPackets ();

                  auto block = inInfo.findFunctionBlock (0);
                  expect (block->hasCiReply.get ());
                  expectEquals (block->ciMuid.get (), 0x0000042);
                  expect (block->supportsProfiles ());
                  expect (inInfo.status () == DeviceInfo::Status::data);
              });

        test ("wanting a MIDI 1.0 pair's info asks it once, through the output, without saying which port sends",
              [&] ()
              {
                  PairRig rig;
                  // what a view holds: the device's DeviceInfo, here the input's
                  DeviceInfo info { rig.input->getMidiEndpointProperties ().deviceInfo };
                  info.wanted = true;
                  expect (info.queried.get ());
                  rig.output->processPackets ();
                  const auto sent = rig.outSource->sent.size ();
                  expect (sent > 0);
                  info.wanted = false;
                  info.wanted = true;
                  rig.output->processPackets ();
                  expectEquals ((int) rig.outSource->sent.size (), (int) sent, "already asked on this connection");
                  expectEquals ((int) rig.inSource->sent.size (), 0, "the input never sends");
              });

        test ("wanting a device's info asks once per connection; refresh asks again",
              [&] ()
              {
                  Rig rig;
                  DeviceInfo info { rig.endpoint->getMidiEndpointProperties ().deviceInfo };
                  info.wanted = true;
                  expectEquals ((int) rig.source->sent.size (), 2);
                  info.wanted = false;
                  info.wanted = true;
                  expectEquals ((int) rig.source->sent.size (), 2);

                  ++info.refresh;
                  expectEquals ((int) rig.source->sent.size (), 4);

                  info.markReconnected ();
                  rig.endpoint->deviceReconnected ();
                  expectEquals ((int) rig.source->sent.size (), 6, "wanted, so asked again after a reconnect");
              });

        test ("a device wanted while paused is asked when recording resumes",
              [&] ()
              {
                  Rig rig;
                  DeviceInfo info { rig.endpoint->getMidiEndpointProperties ().deviceInfo };
                  rig.midiProperties.pause = true;
                  info.wanted              = true;
                  expectEquals ((int) rig.source->sent.size (), 0);
                  rig.midiProperties.pause = false;
                  expectEquals ((int) rig.source->sent.size (), 2);
              });

        test ("nothing is sent to a device whose output has gone",
              [&] ()
              {
                  Rig rig;
                  rig.endpoint->getMidiEndpointProperties ().isOutputAlive = false;
                  expect (!rig.endpoint->queryDeviceInfo ());
                  expectEquals ((int) rig.source->sent.size (), 0);
              });

        test ("received Stream replies fill in the endpoint's DeviceInfo",
              [&] ()
              {
                  Rig rig;
                  auto& info = rig.endpoint->getMidiEndpointProperties ().deviceInfo;
                  rig.endpoint->queryDeviceInfo ();
                  rig.source->waiting = { { EndpointInfoNotification (1, 1, true, 2, true, false, false, false), 1.0 },
                                          { FunctionBlockInfoNotification (true, 0, 3, 0, 3, 0, 1, 2, 16), 1.1 } };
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
