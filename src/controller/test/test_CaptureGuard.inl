// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/midiTypes.h"
#include "midi/ump/channelVoice2.h"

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
                               } } };
        std::function<void ()> quit () { return [this] { ++quits; }; }
    };

    void runTest () override
    {
        using Choice = CaptureGuard::Choice;
        using Reason = CaptureGuard::Reason;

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
    }
};

static Test_CaptureGuard testCaptureGuard;
