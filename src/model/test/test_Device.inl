// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_Device : public TestSuite
{
public:
    Test_Device ()
    : TestSuite ("Device", "model")
    {
    }

    /// An endpoint list, with endpoints added as MidiController would store them.
    struct Rig
    {
        cello::Object root { "Root", nullptr };
        MidiProperties midi { root };
        std::vector<std::unique_ptr<MidiEndpointProperties>> all;

        MidiEndpointProperties& add (int index, juce::ump::EndpointId id, const juce::String& name, DeviceKind kind,
                                     int partner = -1)
        {
            auto props             = std::make_unique<MidiEndpointProperties> (id);
            props->endpointIndex   = index;
            props->name            = name;
            props->deviceKind      = static_cast<int> (kind);
            props->partnerEndpoint = partner;
            props->isInputAlive    = id.get (juce::ump::IOKind::src).isNotEmpty () || id == juce::ump::EndpointId {};
            props->isOutputAlive   = id.get (juce::ump::IOKind::dst).isNotEmpty () || id == juce::ump::EndpointId {};
            midi.endpoints.append (props.get ());
            all.push_back (std::move (props));
            return *all.back ();
        }

        static juce::ump::EndpointId input (const juce::String& id)
        {
            return juce::ump::EndpointId::make (juce::ump::IOKind::src, id);
        }
        static juce::ump::EndpointId output (const juce::String& id)
        {
            return juce::ump::EndpointId::make (juce::ump::IOKind::dst, id);
        }
    };

    static bool sameTree (const std::optional<DeviceInfo>& a, const DeviceInfo& b)
    {
        return a.has_value () && juce::ValueTree (*a) == juce::ValueTree (b);
    }

    void runTest () override
    {
        test ("a UMP endpoint is a device on its own: its own info, it asks, titled by its name",
              [&] ()
              {
                  Rig rig;
                  auto& synth = rig.add (3, juce::ump::EndpointId::makeSrcDst ("s", "d"), "Synth", DeviceKind::ump);
                  const auto device = deviceFor (rig.midi, 3);
                  expect (device.has_value ());
                  if (!device)
                      return;
                  expect (device->kind == DeviceKind::ump);
                  expect (sameTree (device->info, synth.deviceInfo));
                  expectEquals (device->infoEndpoint, 3);
                  expectEquals (device->askingEndpoint, 3);
                  expectEquals (device->title, juce::String ("Synth"));
                  expect (device->sendReason == SendReason::canSend);
                  expect (device->canSend ());
              });

        test ("the app's own endpoint is answered through itself, but describes no device, so none is asked",
              [&] ()
              {
                  Rig rig;
                  auto& own          = rig.add (0, {}, "10-Pin Scope (this app)", DeviceKind::ump);
                  own.isAppEndpoint  = true;
                  const auto device  = deviceFor (rig.midi, 0);
                  expect (device.has_value ());
                  if (!device)
                      return;
                  expect (!device->info.has_value (), "no DeviceInfo, so no conversation");
                  expectEquals (device->infoEndpoint, -1);
                  expectEquals (device->askingEndpoint, 0, "MIDI-CI replies go back through it");
                  expectEquals (device->title, juce::String ("10-Pin Scope (this app)"));
              });

        test ("an unknown endpoint is no device",
              [&] ()
              {
                  Rig rig;
                  rig.add (3, juce::ump::EndpointId::makeSrcDst ("s", "d"), "Synth", DeviceKind::ump);
                  expect (!deviceFor (rig.midi, 7).has_value ());
              });

        test ("a MIDI 1.0 pair, from either port: the input keeps the info, the output asks",
              [&] ()
              {
                  Rig rig;
                  auto& in = rig.add (1, Rig::input ("i"), "Orba", DeviceKind::midi1Paired, 2);
                  rig.add (2, Rig::output ("o"), "Orba", DeviceKind::midi1Paired, 1);
                  for (int index : { 1, 2 })
                  {
                      const auto device = deviceFor (rig.midi, index);
                      expect (device.has_value ());
                      if (!device)
                          return;
                      expect (device->kind == DeviceKind::midi1Paired);
                      expect (sameTree (device->info, in.deviceInfo));
                      expectEquals (device->infoEndpoint, 1);
                      expectEquals (device->askingEndpoint, 2);
                      expectEquals (device->title, juce::String ("Orba (MIDI 1.0)"));
                      expect (device->sendReason == SendReason::canSend);
                  }
              });

        test ("a pair that answered Stream discovery is a UMP Endpoint listed as two halves: no (MIDI 1.0) in its title",
              [&] ()
              {
                  Rig rig;
                  auto& in = rig.add (1, Rig::input ("i"), "Bench Scope", DeviceKind::midi1Paired, 2);
                  rig.add (2, Rig::output ("o"), "Bench Scope", DeviceKind::midi1Paired, 1);
                  auto before = deviceFor (rig.midi, 1);
                  expect (before.has_value () && !before->isUmpEndpoint ());
                  in.deviceInfo.hasEndpointInfo = true;
                  const auto device = deviceFor (rig.midi, 2);
                  expect (device.has_value ());
                  if (!device)
                      return;
                  expect (device->kind == DeviceKind::midi1Paired, "still reached through its two halves");
                  expect (device->isUmpEndpoint ());
                  expectEquals (device->title, juce::String ("Bench Scope"));
                  expectEquals (device->askingEndpoint, 2);
              });

        test ("a MIDI 1.0 device listed as one endpoint keeps its own info and is asked through itself",
              [&] ()
              {
                  Rig rig;
                  auto& orba = rig.add (4, juce::ump::EndpointId::makeSrcDst ("o", "o"), "Orba", DeviceKind::midi1Single);
                  expect (orba.isMidi1 ());
                  const auto device = deviceFor (rig.midi, 4);
                  expect (device->kind == DeviceKind::midi1Single);
                  expect (!device->isUmpEndpoint ());
                  expect (sameTree (device->info, orba.deviceInfo));
                  expectEquals (device->infoEndpoint, 4);
                  expectEquals (device->askingEndpoint, 4);
                  expectEquals (device->title, juce::String ("Orba (MIDI 1.0)"));
                  expect (device->canSend ());

                  orba.isInputAlive  = false;
                  orba.isOutputAlive = false;
                  const auto gone    = deviceFor (rig.midi, 4);
                  expect (gone->kind == DeviceKind::midi1Single);
                  expect (gone->sendReason == SendReason::offline);
              });

        test ("one that answered Stream discovery is a UMP Endpoint whose two halves were matched as they were listed",
              [&] ()
              {
                  Rig rig;
                  auto& bench = rig.add (4, juce::ump::EndpointId::makeSrcDst ("i", "o"), "Bench Scope",
                                         DeviceKind::midi1Single);
                  bench.deviceInfo.hasEndpointInfo = true;
                  const auto device = deviceFor (rig.midi, 4);
                  expect (device->kind == DeviceKind::midi1Single);
                  expect (device->isUmpEndpoint ());
                  expectEquals (device->title, juce::String ("Bench Scope"));
                  expectEquals (device->askingEndpoint, 4);
              });

        test ("what a device answered decides whether it is MIDI 1.0, over how it is listed",
              [&] ()
              {
                  using Protocol = DeviceInfo::Protocol;
                  Rig rig;
                  auto& ci = rig.add (4, juce::ump::EndpointId::makeSrcDst ("c", "c"), "Keys", DeviceKind::midi1Single);
                  auto block = ci.deviceInfo.functionBlock (0);
                  block.recordDiscovery (0x42, 2, 0, 512);
                  const auto device = deviceFor (rig.midi, 4);
                  expect (device->protocol == Protocol::midi2);
                  expect (!device->isUmpEndpoint (), "it still has no endpoint info");
                  expectEquals (device->title, juce::String ("Keys"));

                  // settled earlier, as the controller stored it, and not asked again since
                  auto& ump = rig.add (5, juce::ump::EndpointId::makeSrcDst ("u", "u"), "Pads", DeviceKind::ump);
                  expect (!ump.isMidi1 ());
                  ump.protocol = static_cast<int> (Protocol::midi1);
                  expect (ump.isMidi1 ());
                  expectEquals (deviceFor (rig.midi, 5)->title, juce::String ("Pads (MIDI 1.0)"));
              });

        test ("one that only sends or only receives can't be asked, and says which way was found",
              [&] ()
              {
                  Rig rig;
                  auto& keys = rig.add (4, juce::ump::EndpointId::makeSrcDst ("k", "k"), "Keys", DeviceKind::midi1Single);
                  for (const bool sends : { true, false })
                  {
                      keys.isInputAlive  = sends;
                      keys.isOutputAlive = !sends;
                      const auto device  = deviceFor (rig.midi, 4);
                      expect (device->kind == DeviceKind::midi1Unpaired);
                      expect (device->foundInput == sends);
                      expect (!device->info.has_value ());
                      expect (device->sendReason == SendReason::cantBeAsked);
                      expectEquals (device->title, juce::String ("Keys (MIDI 1.0)"));
                  }
              });

        test ("an ambiguous MIDI 1.0 port has no info, nothing asks, and it can't be asked",
              [&] ()
              {
                  Rig rig;
                  rig.add (1, Rig::input ("i"), "Orba", DeviceKind::midi1Ambiguous);
                  const auto device = deviceFor (rig.midi, 1);
                  expect (device->kind == DeviceKind::midi1Ambiguous);
                  expect (!device->info.has_value ());
                  expectEquals (device->infoEndpoint, -1);
                  expectEquals (device->askingEndpoint, -1);
                  expectEquals (device->title, juce::String ("Orba (MIDI 1.0)"));
                  expect (device->sendReason == SendReason::cantBeAsked);
              });

        test ("a lone MIDI 1.0 port can't be asked, and says which port was found",
              [&] ()
              {
                  Rig rig;
                  rig.add (1, Rig::input ("i"), "Orba", DeviceKind::midi1Unpaired);
                  rig.add (2, Rig::output ("o"), "Keys", DeviceKind::midi1Unpaired);
                  const auto loneIn  = deviceFor (rig.midi, 1);
                  const auto loneOut = deviceFor (rig.midi, 2);
                  expect (loneIn->kind == DeviceKind::midi1Unpaired);
                  expect (!loneIn->info.has_value ());
                  expectEquals (loneIn->askingEndpoint, -1);
                  expect (loneIn->sendReason == SendReason::cantBeAsked);
                  expect (loneIn->foundInput);
                  expect (!loneOut->foundInput);
                  expectEquals (loneOut->title, juce::String ("Keys (MIDI 1.0)"));
              });

        test ("a pair missing its partner is a port with no partner",
              [&] ()
              {
                  Rig rig;
                  rig.add (1, Rig::input ("i"), "Orba", DeviceKind::midi1Paired, 9);
                  const auto device = deviceFor (rig.midi, 1);
                  expect (device->kind == DeviceKind::midi1Unpaired);
                  expect (device->foundInput);
                  expect (device->sendReason == SendReason::cantBeAsked);
              });

#if JUCE_DEBUG
        test ("the scripted endpoint shows its info but can't be asked",
              [&] ()
              {
                  Rig rig;
                  auto& script       = rig.add (0, {}, "Synthetic Input", DeviceKind::ump);
                  script.isSynthetic = true;
                  const auto device  = deviceFor (rig.midi, 0);
                  expect (sameTree (device->info, script.deviceInfo));
                  expectEquals (device->askingEndpoint, -1);
                  expect (device->sendReason == SendReason::cantBeAsked);
              });
#endif

        test ("can send: not under a global pause, a pause on the asking port, or a dead output",
              [&] ()
              {
                  Rig rig;
                  auto& in  = rig.add (1, Rig::input ("i"), "Orba", DeviceKind::midi1Paired, 2);
                  auto& out = rig.add (2, Rig::output ("o"), "Orba", DeviceKind::midi1Paired, 1);
                  const auto reason = [&] { return deviceFor (rig.midi, 1)->sendReason; };
                  expect (reason () == SendReason::canSend);

                  rig.midi.pause = true;
                  expect (reason () == SendReason::paused, "global pause");
                  rig.midi.pause = false;

                  out.pause = true;
                  expect (reason () == SendReason::paused, "the asking port's pause");
                  out.pause = false;
                  in.pause  = true;
                  expect (reason () == SendReason::canSend, "the input port's pause does not stop sending");
                  in.pause = false;

                  out.isOutputAlive = false;
                  expect (reason () == SendReason::offline);
                  rig.midi.pause = true;
                  expect (reason () == SendReason::offline, "offline says more than paused");
              });

        test ("each reason has one wording; being able to send has none",
              [&] ()
              {
                  expect (sendReasonText (SendReason::canSend).isEmpty ());
                  expectEquals (sendReasonText (SendReason::paused),
                                juce::String ("Recording is paused, so nothing can be sent to the device."));
                  expectEquals (sendReasonText (SendReason::offline),
                                juce::String ("The device is offline, so nothing can be sent to it."));
                  expectEquals (sendReasonText (SendReason::cantBeAsked),
                                juce::String ("This device can't be asked, so nothing can be sent to it."));
              });
    }
};

static Test_Device test_Device;
