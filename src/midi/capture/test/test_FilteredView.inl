// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_FilteredView : public TestSuite
{
public:
    Test_FilteredView ()
    : TestSuite ("FilteredView", "midi")
    {
    }

    void runTest () override
    {
        using namespace midi_literals;
        using namespace scope;

        struct Recorder : FilteredView::Listener
        {
            std::vector<std::pair<size_t, size_t>> appended;
            int resets { 0 };
            void rowsAppended (size_t firstRow, size_t count) override { appended.emplace_back (firstRow, count); }
            void rowsReset () override { ++resets; }
        };

        auto note = [] (int n) { return Packet (Midi2NoteOn (1_gr, 1_ch, static_cast<uint8_t> (n), 0x8000)); };
        auto onlyNotes = [] (const CaptureLog& log, uint64_t seq)
        { return log.kind (seq) == RecordKind::packet && log.packet (seq).messageType () == MessageTypes::midi2ChannelVoice; };

        test ("new records are announced once per update",
              [&] ()
              {
                  CaptureLog log;
                  FilteredView view { log };
                  Recorder r;
                  view.addListener (&r);
                  log.append (note (1));
                  log.append (note (2));
                  expectEquals ((int) view.size (), 0);
                  view.update ();
                  expectEquals ((int) view.size (), 2);
                  expectEquals ((int) r.appended.size (), 1);
                  expectEquals ((int) r.appended[0].first, 0);
                  expectEquals ((int) r.appended[0].second, 2);
                  expectEquals ((int) view.sequence (1), 2);

                  view.update ();
                  expectEquals ((int) r.appended.size (), 1); // nothing new, no notification
                  view.removeListener (&r);
              });

        test ("a shown record's row is found by its sequence number; a hidden one has none",
              [&] ()
              {
                  CaptureLog log;
                  FilteredView view { log };
                  view.setFilter ([] (const CaptureLog&, uint64_t seq) { return seq % 2 == 1; });
                  for (int i = 0; i < 6; ++i)
                      log.append (note (i));
                  view.update ();
                  for (size_t row = 0; row < view.size (); ++row)
                      expect (view.rowOf (view.sequence (row)) == row);
                  expect (!view.rowOf (view.sequence (0) + 1).has_value ());
                  expect (!view.rowOf (log.endSequence ()).has_value ());
              });

        test ("the filter picks which records are rows",
              [&] ()
              {
                  CaptureLog log;
                  FilteredView view { log };
                  view.setFilter (onlyNotes);
                  log.append (note (1));
                  log.append (Packet (TimingClock (1_gr)));
                  log.append (note (2));
                  view.update ();
                  expectEquals ((int) view.size (), 2);
                  expectEquals ((int) view.sequence (0), 1);
                  expectEquals ((int) view.sequence (1), 3);
              });

        test ("changing the filter rebuilds and resets",
              [&] ()
              {
                  CaptureLog log;
                  FilteredView view { log };
                  Recorder r;
                  view.addListener (&r);
                  log.append (note (1));
                  log.append (Packet (TimingClock (1_gr)));
                  view.update ();
                  expectEquals ((int) view.size (), 2);
                  view.setFilter (onlyNotes);
                  expectEquals (r.resets, 1);
                  expectEquals ((int) view.size (), 1);
                  view.removeListener (&r);
              });

        test ("clearing the log resets the view on the next update",
              [&] ()
              {
                  CaptureLog log;
                  FilteredView view { log };
                  Recorder r;
                  view.addListener (&r);
                  log.append (note (1));
                  view.update ();
                  log.clear ();
                  log.append (note (2));
                  view.update ();
                  expectEquals (r.resets, 1);
                  expectEquals ((int) view.size (), 1);
                  expectEquals ((int) view.sequence (0), 2);
                  view.removeListener (&r);
              });
    }
};

static Test_FilteredView testFilteredView;
