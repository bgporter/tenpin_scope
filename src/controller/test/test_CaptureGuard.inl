// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/midiTypes.h"
#include "midi/ump/channelVoice2.h"
#include "midi/ump/stream.h"

class Test_CaptureGuard : public TestSuite
{
public:
    Test_CaptureGuard ()
    : TestSuite ("CaptureGuard", "controller")
    {
    }

    /// The app around a guard: a capture to record into, what clears it, and dialogs the test answers.
    struct App
    {
        App ()
        {
            runtime.clearEvents.onPropertyChange (
                [this] (const juce::Identifier&)
                {
                    context.capture->ingest.clear ();
                    ++clears;
                });
        }

        void receive ()
        {
            using namespace midi_literals;
            context.capture->ingest.receive (scope::Packet (scope::Midi2NoteOn (1_gr, 1_ch, 60, 0x8000)));
            // as the controller's next tick would
            runtime.totalRecords = static_cast<int> (context.capture->log.size ());
        }
        void answer (CaptureGuard::Choice choice, bool stopAsking = false)
        {
            std::exchange (asked, nullptr) ({ choice, stopAsking });
        }
        /// Chooses a place in the save dialog (or cancels it), and reads how many packets were written there.
        void finishSave (bool choose)
        {
            auto done = std::exchange (saved, nullptr);
            if (!choose)
                return done (false);
            const auto file = juce::File::createTempFile (".10-pin");
            const bool ok   = writer (file).wasOk ();
            written = 0;
            manifest = nullptr;
            {
                juce::ZipFile zip { file };
                if (const std::unique_ptr<juce::InputStream> in {
                        zip.createStreamForEntry (zip.getIndexOfFileName ("manifest.xml")) })
                    manifest = juce::parseXML (in->readEntireStreamAsString ());
            }
            if (manifest != nullptr)
                if (const auto* files = manifest->getChildByName ("Files"))
                    for (const auto* entry : files->getChildIterator ())
                        written += entry->getIntAttribute ("packets");
            file.deleteFile ();
            done (ok);
        }

        AppContext context { juce::File () };
        RuntimeContext runtime { context };
        int clears { 0 };
        int quits { 0 };
        std::vector<CaptureGuard::Reason> prompts;
        std::function<void (CaptureGuard::Answer)> asked;
        CaptureGuard::Writer writer;
        std::function<void (bool)> saved;
        int written { 0 };
        std::unique_ptr<juce::XmlElement> manifest;
        CaptureGuard guard { context,
                             { [this] (auto reason, auto reply)
                               {
                                   prompts.push_back (reason);
                                   asked = std::move (reply);
                               },
                               [this] (auto write, auto done)
                               {
                                   writer = std::move (write);
                                   saved  = std::move (done);
                               },
                               [this] (auto chosen) { choose = std::move (chosen); },
                               [this] (const auto&, const auto& why) { refusals.add (why); } } };
        /// Opens \c file as if the user chose it, noting what is then shown.
        void open (const juce::File& file)
        {
            guard.onOpen = [this] (const scope::SavedCapture& capture, const juce::String& name)
            {
                opened.add (name);
                runtime.midiProperties.savedCapture = name;
                ++runtime.clearEvents;
                expectedPackets = capture.streams.empty () ? 0 : capture.streams.front ().packets.size ();
            };
            guard.open ();
            if (auto chosen = std::exchange (choose, nullptr))
                chosen (file);
        }
        std::function<void (const juce::File&)> choose;
        juce::StringArray refusals;
        juce::StringArray opened;
        size_t expectedPackets { 0 };
        std::function<void ()> quit () { return [this] { ++quits; }; }
    };

    void runTest () override
    {
        using Choice = CaptureGuard::Choice;
        using Reason = CaptureGuard::Reason;

        /// A saved capture with one packet, on disk while this lasts.
        struct Example
        {
            Example ()
            {
                App app;
                MidiEndpointProperties endpoint { juce::ump::EndpointId {} };
                endpoint.endpointIndex = 0;
                app.runtime.midiProperties.endpoints.append (&endpoint);
                scope::Packet packet;
                packet.endpointIndex = 0;
                app.context.capture->ingest.receive (packet);
                scope::write (scope::snapshotOf (*app.context.capture, savedEndpoints (app.runtime.midiProperties)),
                              file.getFile ());
            }
            juce::TemporaryFile file { ".10-pin" };
        };

        test ("a saved capture opens without asking when nothing would be lost",
              [&] ()
              {
                  Example example;
                  App app;
                  app.open (example.file.getFile ());
                  expect (app.prompts.empty ());
                  expect (app.refusals.isEmpty (), app.refusals.joinIntoString (" "));
                  expectEquals (app.opened.joinIntoString (" "), example.file.getFile ().getFileName ());
                  expectEquals ((int) app.expectedPackets, 1);
              });

        test ("opening over an unsaved capture asks first, and cancelling leaves it as it was",
              [&] ()
              {
                  Example example;
                  App app;
                  app.receive ();
                  app.open (example.file.getFile ());
                  expect (app.prompts == std::vector { Reason::open });
                  expect (app.opened.isEmpty ());
                  app.answer (Choice::cancel);
                  expect (app.opened.isEmpty ());
                  expectEquals (app.clears, 0);
                  expect (app.guard.isUnsaved ());

                  app.open (example.file.getFile ());
                  app.answer (Choice::save);
                  app.finishSave (false); // no name chosen
                  expect (app.opened.isEmpty ());
                  expect (app.guard.isUnsaved ());

                  app.open (example.file.getFile ());
                  app.answer (Choice::save);
                  app.finishSave (true);
                  expectEquals (app.written, 1);
                  expectEquals (app.opened.size (), 1);
              });

        test ("opening follows the setting for clearing, and can turn it off",
              [&] ()
              {
                  Example example;
                  App app;
                  PersistentContext persistent { app.context };
                  app.receive ();
                  app.open (example.file.getFile ());
                  app.answer (Choice::discard, true);
                  expectEquals (app.opened.size (), 1);
                  expect (!persistent.askToSaveOnClear.get ());
                  expect (persistent.askToSaveOnQuit.get ());

                  app.runtime.midiProperties.savedCapture = juce::String ();
                  app.receive ();
                  app.open (example.file.getFile ());
                  expectEquals ((int) app.prompts.size (), 1);
                  expectEquals (app.opened.size (), 2);
              });

        test ("a file that can't be opened is refused before anything is asked, and loses nothing",
              [&] ()
              {
                  juce::TemporaryFile file { ".10-pin" };
                  file.getFile ().replaceWithText ("not a capture");
                  App app;
                  app.receive ();
                  app.open (file.getFile ());
                  expectEquals (app.refusals.size (), 1);
                  expect (app.refusals[0].isNotEmpty ());
                  expect (app.prompts.empty ());
                  expect (app.opened.isEmpty ());
                  expectEquals (app.clears, 0);
                  expect (app.guard.isUnsaved ());
              });

        test ("a saved capture being viewed is never unsaved, can't be saved, and quits without asking",
              [&] ()
              {
                  Example example;
                  App app;
                  app.receive ();
                  expect (app.guard.isUnsaved ());
                  int changes                = 0;
                  app.guard.onUnsavedChanged = [&] (bool unsaved) { changes += unsaved ? 100 : 1; };
                  app.runtime.midiProperties.savedCapture = juce::String ("A.10-pin");
                  expectEquals (changes, 1);
                  app.receive ();
                  expect (!app.guard.isUnsaved ());
                  expect (!app.guard.hasSomethingToSave ());
                  app.guard.quit (app.quit ());
                  expectEquals (app.quits, 1);
                  app.open (example.file.getFile ());
                  expectEquals (app.opened.size (), 1);
                  expect (app.prompts.empty ());
              });

        test ("an empty capture is cleared and quit without asking",
              [&] ()
              {
                  App app;
                  expect (!app.guard.isUnsaved ());
                  app.guard.clear ();
                  app.guard.quit (app.quit ());
                  expectEquals (app.clears, 1);
                  expectEquals (app.quits, 1);
                  expect (app.prompts.empty ());
              });

        test ("received packets are unsaved until a save succeeds; a failed or cancelled one leaves them so",
              [&] ()
              {
                  App app;
                  std::vector<bool> changes;
                  app.guard.onUnsavedChanged = [&] (bool unsaved) { changes.push_back (unsaved); };
                  app.receive ();
                  expect (app.guard.isUnsaved ());

                  app.guard.save ();
                  app.finishSave (false);
                  expect (app.guard.isUnsaved ());

                  app.guard.save ();
                  app.finishSave (true);
                  expect (!app.guard.isUnsaved ());

                  app.receive ();
                  expect (app.guard.isUnsaved ());
                  app.guard.save ();
                  app.finishSave (true);
                  expect (changes == std::vector<bool> { true, false, true, false }, "told of each change once");
              });

        test ("the app's own discovery can be saved, but is nothing to ask about",
              [&] ()
              {
                  App app;
                  app.context.capture->ingest.transmit (scope::EndpointDiscovery (1, 1, true, true, true, true, true));
                  app.runtime.totalRecords = 1;
                  expect (app.guard.hasSomethingToSave ());
                  expect (!app.guard.isUnsaved ());
                  app.guard.quit ([&] { ++app.quits; });
                  expectEquals (app.quits, 1);
                  expect (app.prompts.empty ());
                  app.receive ();
                  expect (app.guard.isUnsaved ());
              });

        test ("packets that arrive while the save dialog is open are still unsaved",
              [&] ()
              {
                  App app;
                  app.receive ();
                  app.guard.save ();
                  app.receive ();
                  app.finishSave (true);
                  expectEquals (app.written, 1, "the capture as it was when Save was invoked");
                  expect (app.guard.isUnsaved ());
              });

        test ("the endpoints saved are those listed when Save was invoked",
              [&] ()
              {
                  App app;
                  MidiProperties midi { app.runtime };
                  MidiEndpointProperties silent { juce::ump::EndpointId {} };
                  silent.name = "Silent";
                  midi.endpoints.append (&silent);
                  app.receive ();
                  app.guard.save ();
                  silent.name = "Renamed";
                  app.finishSave (true);
                  const auto* endpoints =
                      app.manifest != nullptr ? app.manifest->getChildByName ("Endpoints") : nullptr;
                  expect (endpoints != nullptr);
                  if (endpoints != nullptr)
                  {
                      expectEquals (endpoints->getNumChildElements (), 1);
                      expectEquals (endpoints->getChildElement (0)->getStringAttribute ("name"),
                                    juce::String ("Silent"));
                  }
              });

        test ("saving on the way to a Clear or a quit includes what arrived while choosing where",
              [&] ()
              {
                  App app;
                  app.receive ();
                  app.guard.clear ();
                  app.answer (Choice::save);
                  app.receive ();
                  app.finishSave (true);
                  expectEquals (app.written, 2);
                  expectEquals (app.clears, 1);

                  app.receive ();
                  app.guard.quit (app.quit ());
                  app.answer (Choice::save);
                  app.receive ();
                  app.finishSave (true);
                  expectEquals (app.written, 2);
                  expectEquals (app.quits, 1);
              });

        test ("a saved capture is cleared and quit without asking",
              [&] ()
              {
                  App app;
                  app.receive ();
                  app.guard.save ();
                  app.finishSave (true);
                  app.guard.quit (app.quit ());
                  app.guard.clear ();
                  expect (app.prompts.empty ());
                  expectEquals (app.quits, 1);
                  expectEquals (app.clears, 1);
              });

        test ("Clear asks about unsaved packets: cancel keeps them, discard clears them",
              [&] ()
              {
                  App app;
                  app.receive ();
                  app.guard.clear ();
                  expect (app.prompts == std::vector<Reason> { Reason::clear });
                  app.answer (Choice::cancel);
                  expectEquals (app.clears, 0);
                  expect (app.guard.isUnsaved ());

                  app.guard.clear ();
                  app.answer (Choice::discard);
                  expectEquals (app.clears, 1);
                  expect (!app.guard.isUnsaved ());
              });

        test ("choosing save clears or quits only once the save has worked",
              [&] ()
              {
                  App app;
                  app.receive ();
                  app.guard.clear ();
                  app.answer (Choice::save);
                  expectEquals (app.clears, 0);
                  app.finishSave (false);
                  expectEquals (app.clears, 0);
                  app.guard.clear ();
                  app.answer (Choice::save);
                  app.finishSave (true);
                  expectEquals (app.clears, 1);

                  app.receive ();
                  app.guard.quit (app.quit ());
                  app.answer (Choice::save);
                  expectEquals (app.quits, 0);
                  app.finishSave (true);
                  expectEquals (app.quits, 1);
              });

        test ("quitting asks about unsaved packets: cancel stays, discard quits",
              [&] ()
              {
                  App app;
                  app.receive ();
                  app.guard.quit (app.quit ());
                  expect (app.prompts == std::vector<Reason> { Reason::quit });
                  app.answer (Choice::cancel);
                  expectEquals (app.quits, 0);
                  app.guard.quit (app.quit ());
                  app.answer (Choice::discard);
                  expectEquals (app.quits, 1);
              });

        test ("while a prompt or the save dialog is open, other requests are ignored",
              [&] ()
              {
                  App app;
                  app.receive ();
                  app.guard.clear ();
                  app.guard.clear ();
                  app.guard.quit (app.quit ());
                  expectEquals ((int) app.prompts.size (), 1);
                  app.answer (Choice::save);
                  app.guard.quit (app.quit ());
                  expectEquals ((int) app.prompts.size (), 1);
                  expectEquals (app.quits, 0);
              });

        test ("a quit with nothing to ask about goes ahead with a dialog open",
              [&] ()
              {
                  App app;
                  app.guard.save ();
                  app.guard.quit (app.quit ());
                  expectEquals (app.quits, 1);
              });

        test ("don't ask again is not kept when the save chosen with it does not happen",
              [&] ()
              {
                  App app;
                  app.receive ();
                  app.guard.quit (app.quit ());
                  app.answer (Choice::save, true);
                  app.finishSave (false);
                  expect (PersistentContext { app.context }.askToSaveOnQuit.get ());
                  app.guard.quit (app.quit ());
                  app.answer (Choice::save, true);
                  app.finishSave (true);
                  expect (!PersistentContext { app.context }.askToSaveOnQuit.get ());
              });

        test ("don't ask again stops the quit prompt, not the Clear one",
              [&] ()
              {
                  App app;
                  app.receive ();
                  app.guard.quit (app.quit ());
                  app.answer (Choice::cancel, true);
                  expect (PersistentContext { app.context }.askToSaveOnQuit.get (), "not with cancel");

                  app.guard.quit (app.quit ());
                  app.answer (Choice::discard, true);
                  expect (!PersistentContext { app.context }.askToSaveOnQuit.get ());
                  app.guard.quit (app.quit ());
                  expectEquals ((int) app.prompts.size (), 2);
                  expectEquals (app.quits, 2);

                  app.guard.clear ();
                  expectEquals ((int) app.prompts.size (), 3);
              });

        test ("don't ask again on the Clear prompt clears without asking from then on, not quitting",
              [&] ()
              {
                  App app;
                  app.receive ();
                  app.guard.clear ();
                  app.answer (Choice::cancel, true);
                  expect (PersistentContext { app.context }.askToSaveOnClear.get (), "not with cancel");

                  app.guard.clear ();
                  app.answer (Choice::save, true);
                  app.finishSave (false);
                  expect (PersistentContext { app.context }.askToSaveOnClear.get (), "not with a cancelled save");

                  app.guard.clear ();
                  app.answer (Choice::discard, true);
                  expect (!PersistentContext { app.context }.askToSaveOnClear.get ());

                  app.receive ();
                  app.guard.clear ();
                  expectEquals ((int) app.prompts.size (), 3);
                  expectEquals (app.clears, 2);

                  app.receive ();
                  app.guard.quit (app.quit ());
                  expectEquals ((int) app.prompts.size (), 4);
              });

        test ("packets that arrive at the event limit are unsaved, though the count stays the same",
              [&] ()
              {
                  App app;
                  app.receive ();
                  app.guard.save ();
                  app.finishSave (true);
                  using namespace midi_literals;
                  bool reported              = false;
                  app.guard.onUnsavedChanged = [&reported] (bool unsaved) { reported = unsaved; };
                  auto& capture = *app.context.capture;
                  capture.ingest.receive (scope::Packet (scope::Midi2NoteOn (1_gr, 1_ch, 60, 0x8000)));
                  app.runtime.recordsEnd = static_cast<juce::int64> (capture.log.endSequence ());
                  capture.ingest.limitTo (1);
                  app.runtime.totalRecords = static_cast<int> (capture.log.size ());
                  expect (reported);
              });
    }
};

static Test_CaptureGuard testCaptureGuard;
