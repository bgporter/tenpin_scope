// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_SavedEndpoints : public TestSuite
{
public:
    Test_SavedEndpoints ()
    : TestSuite ("SavedEndpoints", "model")
    {
    }

    /// An endpoint list, saved and read back through XML as a saved capture's manifest is.
    struct Rig
    {
        cello::Object root { "Root", nullptr };
        MidiProperties midi { root };
        std::vector<std::unique_ptr<MidiEndpointProperties>> all;

        MidiEndpointProperties& add (const juce::String& name, juce::ump::EndpointId id = {})
        {
            auto props           = std::make_unique<MidiEndpointProperties> (id);
            props->endpointIndex = static_cast<int> (all.size ());
            props->name          = name;
            midi.endpoints.append (props.get ());
            all.push_back (std::move (props));
            return *all.back ();
        }
        juce::String xml (double at = 1.0) { return savedEndpoints (midi, at).toXmlString (); }
        juce::ValueTree saved (double at = 1.0) { return juce::ValueTree::fromXml (xml (at)); }
    };

    void runTest () override
    {
        test ("every endpoint is listed in order, with its card and pairing",
              [&] ()
              {
                  Rig rig;
                  auto& in           = rig.add ("Synth", juce::ump::EndpointId::makeSrcDst ("s", ""));
                  in.deviceKind      = static_cast<int> (DeviceKind::midi1Paired);
                  in.partnerEndpoint = 1;
                  in.isInputAlive    = true;
                  in.pause           = true;
                  in.condensed       = true;
                  in.protocol        = static_cast<int> (DeviceInfo::Protocol::midi2);
                  auto& out          = rig.add ("Synth", juce::ump::EndpointId::makeSrcDst ("", "d"));
                  out.mute           = true;
                  out.mutedBySolo    = true;
                  rig.add ("This app").isAppEndpoint = true;
                  in.deviceInfo.identify             = true;

                  const auto saved = rig.saved ();
                  expect (!rig.xml ().contains (DeviceInfo::identifyId.toString ()), "only for sending");
                  expectEquals (saved.getNumChildren (), 3);
                  if (saved.getNumChildren () != 3)
                      return;
                  MidiEndpointProperties first { saved.getChild (0) };
                  expectEquals (first.name.get (), juce::String ("Synth"));
                  expectEquals (first.endpointIndex.get (), 0);
                  expect (first.endpointId.get () == in.endpointId.get ());
                  expect (first.isInputAlive.get () && !first.isOutputAlive.get ());
                  expect (first.pause.get () && first.condensed.get () && !first.isMuted ());
                  expect (!first.isMidi1 (), "what its answers settled is kept");
                  expectEquals (first.partnerEndpoint.get (), 1);
                  MidiEndpointProperties second { saved.getChild (1) };
                  expectEquals (second.name.get (), juce::String ("Synth"));
                  expectEquals (second.endpointIndex.get (), 1);
                  expect (second.mute.get () && second.mutedBySolo.get ());
                  expect (MidiEndpointProperties { saved.getChild (2) }.isAppEndpoint.get ());
              });

        test ("a pause of everything is kept",
              [&] ()
              {
                  Rig rig;
                  expect (!static_cast<bool> (rig.saved ()[MidiProperties::pauseId]));
                  rig.midi.pause = true;
                  expect (static_cast<bool> (rig.saved ()[MidiProperties::pauseId]));
              });

        test ("device info comes back whole, Property Exchange values included",
              [&] ()
              {
                  Rig rig;
                  auto& info             = rig.add ("Synth").deviceInfo;
                  info.hasEndpointInfo   = true;
                  info.productInstanceId = "abc";
                  info.manufacturerId    = 0x002109;
                  info.stale             = true;
                  auto block             = info.functionBlock (2);
                  block.name             = "Pads";
                  block.recordDiscovery (0x1234567, 2, 0x0C, 512);
                  block.profile ({ 0x7E, 0x21, 0x03, 0x01, 0x01 }, 4).enabled = true;
                  auto resource       = block.resource ("X-Things");
                  resource.hasReply   = true;
                  resource.status     = 200;
                  resource.encodings  = juce::StringArray { "ASCII", "Mcoded7" };
                  const juce::String text { "{\n\t\"a\": \"<&'>\"\r\n}" };
                  resource.text       = text;
                  const juce::MemoryBlock body { "\0{\xff}\n", 5 };
                  resource.body       = body;

                  const auto saved = rig.saved ();
                  MidiEndpointProperties endpoint { saved.getChild (0) };
                  auto& read = endpoint.deviceInfo;
                  expect (read.status () == DeviceInfo::Status::stale);
                  expectEquals (read.productInstanceId.get (), juce::String ("abc"));
                  expectEquals (read.manufacturerId.get (), 0x002109);
                  auto readBlock = read.findFunctionBlock (2);
                  expect (readBlock.has_value ());
                  if (!readBlock)
                      return;
                  expectEquals (readBlock->name.get (), juce::String ("Pads"));
                  expectEquals (readBlock->ciMuid.get (), 0x1234567);
                  expect (readBlock->profiles ().size () == 1 && readBlock->profiles ()[0].enabled.get ());
                  auto readResource = readBlock->findResource ("X-Things");
                  expect (readResource.has_value ());
                  if (!readResource)
                      return;
                  expect (readResource->state (0.0) == ResourceStatus::data);
                  expectEquals (readResource->text.get (), text);
                  expect (readResource->body.get () == body);
                  expect (readResource->encodings.get () == juce::StringArray { "ASCII", "Mcoded7" });
              });

        test ("requests and subscriptions in progress are left out, and the app's own are untouched",
              [&] ()
              {
                  Rig rig;
                  auto& info = rig.add ("Synth").deviceInfo;
                  info.markQueried (1.0);
                  auto block = info.functionBlock (0);
                  block.recordDiscovery (0x100, 2, 0x0C, 512);
                  block.capabilitiesRequest ().ask (1.0);
                  auto parent         = block.resource ("ProgramList");
                  parent.requireResId = true;
                  auto child          = parent.addTypedResId ("one");
                  expect (child.has_value ());
                  child->getRequest ().ask (1.0);
                  auto resource         = block.resource ("X-Things");
                  resource.canSet       = "full";
                  resource.canSubscribe = true;
                  expect (resource.requestSet ("secret-set", false, "ASCII", 1.0));
                  expect (resource.requestSubscribe (true, 1.0));

                  const auto before = static_cast<juce::ValueTree> (rig.midi).createCopy ();
                  const auto xml    = rig.xml ();
                  expect (!xml.contains ("<Request"));
                  expect (!xml.contains ("<Subscription"));
                  expect (!xml.contains ("secret-set"));
                  expect (xml.contains ("resId=\"one\""));
                  expect (static_cast<juce::ValueTree> (rig.midi).isEquivalentTo (before));

                  const auto saved = rig.saved ();
                  MidiEndpointProperties endpoint { saved.getChild (0) };
                  expect (!endpoint.deviceInfo.queried.get () && !endpoint.deviceInfo.awaiting.get ());
              });

        test ("finished requests are kept, and read the same on another run's clock",
              [&] ()
              {
                  Rig rig;
                  auto& info = rig.add ("Synth").deviceInfo;
                  info.markQueried (1000.0);
                  auto silent          = info.functionBlock (0);
                  silent.midiCiVersion = 2;
                  silent.discoveryRequest ().sent (1000.0);
                  auto block = info.functionBlock (1);
                  block.recordDiscovery (0x100, 2, 0x0C, 512);
                  block.hasPeReply = true;
                  block.listRequest ().sent (1000.0, 1);
                  block.listRequest ().noteSpecProblems ({ "a bad header" });
                  block.listRequest ().answered ();
                  auto resource         = block.resource ("X-Things");
                  resource.canSet       = "full";
                  resource.canSubscribe = true;
                  resource.getRequest ().ask (1000.0); // never sent
                  expect (resource.requestSet ("1", false, "ASCII", 1000.0));
                  resource.setSent (1000.0, 2);
                  resource.setAnswered (403, "No");
                  expect (resource.requestSubscribe (true, 1000.0));
                  resource.subscription ()->failed ("Refused");

                  auto on         = block.resource ("X-On");
                  on.canSubscribe = true;
                  expect (on.requestSubscribe (true, 1000.0));
                  on.subscription ()->sent (1000.0, 3);
                  on.subscription ()->answered (200, {}, "sub1");
                  expect (on.isSubscribed ());

                  const auto saved = rig.saved (1010.0);
                  MidiEndpointProperties endpoint { saved.getChild (0) };
                  auto& read = endpoint.deviceInfo;
                  // a computer that has only just started
                  const double now = 0.5;
                  expect (read.status (now) == DeviceInfo::Status::noReply);
                  expect (read.findFunctionBlock (0)->ciStatus (now) == CiStatus::noReply);
                  auto readBlock = read.findFunctionBlock (1);
                  expect (readBlock->listSpecProblems () == juce::StringArray { "a bad header" });
                  auto readResource = readBlock->findResource ("X-Things");
                  expect (readResource->state (now) == ResourceStatus::notSent);
                  expect (readResource->setStatus (now) == SetStatus::rejected);
                  expectEquals (readResource->setRequest ().failure (), resource.setRequest ().failure ());
                  expect (readResource->subscription ().has_value ());
                  if (auto sub = readResource->subscription ())
                      expect (sub->status (now) == SwitchStatus::rejected);
                  expect (!readBlock->findResource ("X-On")->subscription ().has_value (),
                          "one that is on is left out");
              });
    }
};

static Test_SavedEndpoints testSavedEndpoints;
