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
        juce::String xml () { return savedEndpoints (midi).toXmlString (); }
        juce::ValueTree saved () { return juce::ValueTree::fromXml (xml ()); }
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
                  auto& out          = rig.add ("Synth", juce::ump::EndpointId::makeSrcDst ("", "d"));
                  out.mute           = true;
                  out.mutedBySolo    = true;
                  rig.add ("This app").isAppEndpoint = true;

                  const auto saved = rig.saved ();
                  expectEquals (saved.getNumChildren (), 3);
                  if (saved.getNumChildren () != 3)
                      return;
                  MidiEndpointProperties first { saved.getChild (0) };
                  expectEquals (first.name.get (), juce::String ("Synth"));
                  expectEquals (first.endpointIndex.get (), 0);
                  expect (first.endpointId.get () == in.endpointId.get ());
                  expect (first.isInputAlive.get () && !first.isOutputAlive.get ());
                  expect (first.pause.get () && first.condensed.get () && !first.isMuted ());
                  expect (first.isMidi1 ());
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

        test ("requests and subscriptions are left out, and the app's own are untouched",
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
    }
};

static Test_SavedEndpoints testSavedEndpoints;
