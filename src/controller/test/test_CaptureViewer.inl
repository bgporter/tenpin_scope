// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_CaptureViewer : public TestSuite
{
public:
    Test_CaptureViewer ()
    : TestSuite ("CaptureViewer", "controller")
    {
    }

    /// The app around a viewer: endpoints and a capture, which is cleared as the controller does.
    struct App
    {
        App ()
        {
            runtime.clearEvents.onPropertyChange ([this] (const juce::Identifier&)
                                                  { context.capture->ingest.clear (); });
        }
        /// Lists an endpoint and registers it with the capture.
        MidiEndpointProperties& add (const juce::String& name)
        {
            auto& endpoint =
                *endpoints.emplace_back (std::make_unique<MidiEndpointProperties> (juce::ump::EndpointId {}));
            endpoint.name          = name;
            endpoint.endpointIndex = context.capture->addEndpoint (name.toStdString ());
            endpoint.isInputAlive  = true;
            endpoint.isOutputAlive = true;
            shown.endpoints.append (&endpoint);
            return endpoint;
        }
        void receive (scope::Packet packet, int endpoint, double time = 0.0)
        {
            packet.endpointIndex = endpoint;
            packet.timestamp     = time;
            context.capture->ingest.receive (packet);
        }
        /// The capture and its endpoints as a save and a read give them.
        scope::SavedCapture saved ()
        {
            const juce::TemporaryFile file { ".10-pin" };
            scope::write (scope::snapshotOf (*context.capture, savedEndpoints (shown)), file.getFile ());
            scope::SavedCapture out;
            const auto result = scope::read (file.getFile (), out);
            jassert (result.wasOk ());
            return out;
        }
        /// The names in the endpoint list, in order.
        juce::String listed ()
        {
            juce::StringArray names;
            for (const auto& tree : shown.endpoints)
                names.add (tree[MidiEndpointProperties::nameId].toString ());
            return names.joinIntoString (", ");
        }

        AppContext context { juce::File () };
        RuntimeContext runtime { context };
        MidiProperties shown { runtime };
        std::vector<std::unique_ptr<MidiEndpointProperties>> endpoints;
        CaptureViewer viewer { context };
    };

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        const auto note = [] (int group = 1)
        { return Packet { Midi2NoteOn (static_cast<MidiGroup> (group), 1_ch, 60, 0x8000) }; };

        /// Two endpoints of one name, the second without packets, and one paused.
        const auto example = [&]
        {
            App app;
            app.add ("Synth");
            app.add ("Synth").mute = true;
            app.add ("Keys").pause = true;
            app.receive (note (), 0, 0.0);
            app.receive (note (), 2, 0.5);
            app.receive (note (), 2, 0.6);
            return app.saved ();
        };

        test ("opening shows the saved endpoints and records in place of the live ones",
              [&] ()
              {
                  const auto saved = example ();
                  App app;
                  app.add ("Live");
                  app.receive (note (), 0);
                  app.runtime.selectedEndpoint = 0;
                  expect (!app.viewer.isViewing ());

                  app.viewer.open (saved, "A.10-pin");
                  expect (app.viewer.isViewing ());
                  expectEquals (app.shown.savedCapture.get (), juce::String ("A.10-pin"));
                  expectEquals (app.listed (), juce::String ("Synth, Synth, Keys"));
                  expectEquals (app.runtime.selectedEndpoint.get (), -1);

                  const auto& capture = *app.context.capture;
                  expectEquals ((int) capture.log.size (), 3);
                  expect (capture.endpointName (0) == "Synth");
                  expect (capture.endpointName (2) == "Keys");
                  const auto& endpoints = app.viewer.endpoints ();
                  expectEquals ((int) endpoints.size (), 3);
                  if (endpoints.size () == 3)
                  {
                      expectEquals (endpoints[0]->rxCount.get (), 1);
                      expectEquals (endpoints[1]->rxCount.get (), 0);
                      expectEquals (endpoints[2]->rxCount.get (), 2);
                      expect (!endpoints[1]->mute.get (), "mutes start fresh");
                      expect (!endpoints[0]->pause.get ());
                      expect (endpoints[2]->pause.get ());
                      expect (endpoints[0]->isInputAlive.get ());
                  }
              });

        test ("the real endpoints are kept aside, and come back as they are on closing",
              [&] ()
              {
                  const auto saved = example ();
                  App app;
                  auto& first = app.add ("First");
                  auto& second = app.add ("Second");
                  second.pause                 = true;
                  app.shown.pause              = true;
                  app.runtime.selectedEndpoint = 1;
                  int added                    = 0;
                  app.viewer.open (saved, "A.10-pin");

                  // still there for whatever is about the devices, though a saved endpoint has the same index
                  const auto device = deviceFor (app.viewer.devices (), 0);
                  expect (device.has_value ());
                  if (device)
                      expectEquals (device->title, juce::String ("First"));
                  first.isInputAlive = false;
                  expect (!app.listed ().contains ("First"));

                  app.shown.endpoints.onChildAdded = [&] (juce::ValueTree&, int, int) { ++added; };
                  app.viewer.close ();
                  expect (!app.viewer.isViewing ());
                  expectEquals (app.listed (), juce::String ("First, Second"));
                  expectEquals (added, 2);
                  expect (!first.isInputAlive.get ());
                  expect (!app.shown.pause.get (), "recording is on, though it was paused");
                  expect (second.pause.get (), "one paused on its own card still is");
                  expect (!first.pause.get ());
                  expectEquals (app.runtime.selectedEndpoint.get (), 1);
                  expect (app.context.capture->log.empty ());
                  expect (app.context.capture->endpointName (1) == "Second");
                  expect (app.context.capture->endpointName (2).empty ());
                  expect (app.viewer.endpoints ().empty ());

                  app.receive (note (), 0);
                  expectEquals ((int) app.context.capture->ingest.counts (0).received, 1);
              });

        test ("a saved capture is never unsaved, not even as it is opened or closed",
              [&] ()
              {
                  const auto saved = example ();
                  App app;
                  CaptureGuard guard { app.context, {} };
                  int unsaved            = 0;
                  guard.onUnsavedChanged = [&] (bool now) { unsaved += now ? 1 : 0; };
                  app.viewer.open (saved, "A.10-pin");
                  app.viewer.open (saved, "B.10-pin");
                  app.viewer.close ();
                  expectEquals (unsaved, 0);
                  expect (!guard.isUnsaved ());
              });

        test ("another capture can be opened from one",
              [&] ()
              {
                  const auto saved = example ();
                  SavedCapture empty;
                  empty.endpoints = juce::ValueTree { "Endpoints" };
                  App app;
                  app.add ("Live");
                  app.viewer.open (saved, "A.10-pin");
                  app.viewer.open (empty, "B.10-pin");
                  expectEquals (app.shown.savedCapture.get (), juce::String ("B.10-pin"));
                  expectEquals (app.listed (), juce::String ());
                  expect (app.context.capture->log.empty ());
                  app.viewer.open (saved, "A.10-pin");
                  expectEquals (app.listed (), juce::String ("Synth, Synth, Keys"));
                  app.viewer.close ();
                  expectEquals (app.listed (), juce::String ("Live"));
                  expect (app.context.capture->endpointName (0) == "Live");
              });

        test ("closing with nothing open changes nothing",
              [&] ()
              {
                  App app;
                  app.add ("Live");
                  app.receive (note (), 0);
                  app.shown.pause = true;
                  app.viewer.close ();
                  expectEquals ((int) app.context.capture->log.size (), 1);
                  expect (app.shown.pause.get ());
              });

        test ("pausing everything shows on every saved card, and does not pause the app",
              [&] ()
              {
                  App was;
                  was.add ("Synth");
                  was.shown.pause  = true;
                  const auto saved = was.saved ();
                  App app;
                  app.viewer.open (saved, "A.10-pin");
                  expect (!app.shown.pause.get ());
                  expectEquals ((int) app.viewer.endpoints ().size (), 1);
                  if (!app.viewer.endpoints ().empty ())
                      expect (app.viewer.endpoints ()[0]->pause.get ());
              });

        test ("nothing can be sent to a saved capture's device, which says why",
              [&] ()
              {
                  App was;
                  was.add ("Synth");
                  expect (deviceFor (was.shown, 0)->canSend ());
                  App app;
                  app.viewer.open (was.saved (), "A.10-pin");
                  const auto device = deviceFor (app.shown, 0);
                  expect (device.has_value ());
                  if (device)
                  {
                      expect (device->sendReason == SendReason::viewing);
                      expect (sendReasonText (device->sendReason).isNotEmpty ());
                  }
              });

        test ("function blocks are the saved ones, and what the live devices have enabled is kept",
              [&] ()
              {
                  const ProfileId piano { 0x7E, 0x20, 0x00, 0x01, 0x01 };
                  App was;
                  auto& synth = was.add ("Synth");
                  auto block  = synth.deviceInfo.functionBlock (0);
                  block.hasInfo    = true;
                  block.firstGroup = 1;
                  block.numGroups  = 3;
                  const auto device = deviceFor (was.shown, 0);
                  expect (device && device->info && functionBlockGroups (was.shown, 0, 2) == std::pair { 1, 3 });
                  const auto saved = was.saved ();

                  App app;
                  app.add ("Live");
                  for (const auto& p : makeSysex7Packets (1_gr, CiProfileEnabled::make (2, 0x100, piano, 1, 0)))
                      app.receive (p, 0);
                  expectEquals ((int) app.context.capture->ingest.profileTracker ().enabled ().size (), 1);
                  app.viewer.open (saved, "A.10-pin");
                  expect (functionBlockGroups (app.shown, 0, 2) == std::pair { 1, 3 });
                  expectEquals ((int) app.context.capture->ingest.profileTracker ().enabled ().size (), 1);
                  app.viewer.close ();
                  expectEquals ((int) app.context.capture->ingest.startingProfiles ().size (), 1);
              });
    }
};

static Test_CaptureViewer testCaptureViewer;
