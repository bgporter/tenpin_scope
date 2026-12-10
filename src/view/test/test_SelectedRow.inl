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

class Test_SelectedRow : public TestSuite
{
public:
    Test_SelectedRow ()
    : TestSuite ("SelectedRow", "view")
    {
    }

    void runTest () override
    {
        using namespace scope;
        using namespace midi_literals;
        using Key = SelectedRow::Key;

        auto note = [] (int n) { return Packet (Midi2NoteOn (1_gr, 1_ch, static_cast<uint8_t> (n), 0x8000)); };

        /// A capture of \c count records, every one a row (sequence numbers 1 to count).
        struct Rig
        {
            CaptureLog log;
            FilteredView view { log };
            SelectedRow selected { view, log };
        };
        auto makeRig = [&] (int count)
        {
            auto rig = std::make_unique<Rig> ();
            for (int i = 0; i < count; ++i)
                rig->log.append (note (i));
            rig->view.update ();
            return rig;
        };
        // rows 10 to 19 are on screen
        const SelectedRow::OnScreen screen { 10, 19 };

        test ("nothing is selected to begin with",
              [&] ()
              {
                  auto rig = makeRig (5);
                  expect (!rig->selected.record ().has_value ());
                  expect (!rig->selected.row ().has_value ());
              });

        test ("with nothing selected, down or Home selects the first row on screen; up or End the last",
              [&] ()
              {
                  for (auto key : { Key::down, Key::home, Key::pageDown })
                  {
                      auto rig = makeRig (40);
                      expect (rig->selected.move (key, screen));
                      expect (rig->selected.row () == 10u);
                  }
                  for (auto key : { Key::up, Key::end, Key::pageUp })
                  {
                      auto rig = makeRig (40);
                      expect (rig->selected.move (key, screen));
                      expect (rig->selected.row () == 19u);
                  }
              });

        test ("up and down move one row, and stop at the ends",
              [&] ()
              {
                  auto rig = makeRig (3);
                  rig->selected.select (2);
                  expect (rig->selected.move (Key::down, screen));
                  expect (rig->selected.record () == 3u);
                  expect (!rig->selected.move (Key::down, screen), "already the last row");
                  rig->selected.move (Key::up, screen);
                  rig->selected.move (Key::up, screen);
                  expect (rig->selected.record () == 1u);
                  expect (!rig->selected.move (Key::up, screen), "already the first row");
              });

        test ("page up and page down move as many rows as are on screen, and stop at the ends",
              [&] ()
              {
                  auto rig = makeRig (40);
                  rig->selected.select (rig->view.sequence (15));
                  rig->selected.move (Key::pageDown, screen);
                  expect (rig->selected.row () == 24u, "nine rows on from 15");
                  rig->selected.move (Key::pageDown, screen);
                  rig->selected.move (Key::pageDown, screen);
                  rig->selected.move (Key::pageDown, screen);
                  expect (rig->selected.row () == 39u);
                  rig->selected.move (Key::pageUp, screen);
                  expect (rig->selected.row () == 30u);
                  for (int i = 0; i < 5; ++i)
                      rig->selected.move (Key::pageUp, screen);
                  expect (rig->selected.row () == 0u);
                  // one row on screen still moves a row
                  rig->selected.move (Key::pageDown, { 5, 5 });
                  expect (rig->selected.row () == 1u);
              });

        test ("Home and End go to the first and last row",
              [&] ()
              {
                  auto rig = makeRig (40);
                  rig->selected.select (rig->view.sequence (15));
                  rig->selected.move (Key::end, screen);
                  expect (rig->selected.row () == 39u);
                  rig->selected.move (Key::home, screen);
                  expect (rig->selected.row () == 0u);
              });

        test ("an empty list has nothing to select",
              [&] ()
              {
                  auto rig = makeRig (0);
                  for (auto key : { Key::up, Key::down, Key::pageUp, Key::pageDown, Key::home, Key::end })
                      expect (!rig->selected.move (key, { -1, -1 }));
                  expect (!rig->selected.record ().has_value ());
              });

        test ("with nothing selected and no row on screen, no key selects anything",
              [&] ()
              {
                  auto rig = makeRig (5);
                  for (auto key : { Key::up, Key::down, Key::home, Key::end })
                      expect (!rig->selected.move (key, {}));
                  expect (!rig->selected.record ().has_value ());
              });

        test ("clearing the selection leaves nothing selected",
              [&] ()
              {
                  auto rig = makeRig (3);
                  rig->selected.select (2);
                  rig->selected.clear ();
                  expect (!rig->selected.record ().has_value ());
              });

        auto hideOdd = [] (const CaptureLog&, uint64_t seq) { return seq % 2 == 0; };

        test ("a filter that hides the selected record moves the selection to the next record shown after it",
              [&] ()
              {
                  auto rig = makeRig (6);
                  rig->selected.select (3);
                  rig->view.setFilter (hideOdd);
                  rig->selected.rowsReset ();
                  expect (rig->selected.record () == 4u);
              });

        test ("...or, with none shown after it, to the one before it",
              [&] ()
              {
                  auto rig = makeRig (5);
                  rig->selected.select (5);
                  rig->view.setFilter (hideOdd);
                  rig->selected.rowsReset ();
                  expect (rig->selected.record () == 4u);
              });

        test ("a filter that hides every record leaves nothing selected; one that keeps it shown keeps it",
              [&] ()
              {
                  auto rig = makeRig (5);
                  rig->selected.select (2);
                  rig->view.setFilter (hideOdd);
                  rig->selected.rowsReset ();
                  expect (rig->selected.record () == 2u);
                  rig->view.setFilter ([] (const CaptureLog&, uint64_t) { return false; });
                  rig->selected.rowsReset ();
                  expect (!rig->selected.record ().has_value ());
              });

        test ("clearing the capture leaves nothing selected",
              [&] ()
              {
                  auto rig = makeRig (5);
                  rig->selected.select (5);
                  rig->log.clear ();
                  rig->log.append (note (1));
                  rig->view.update ();
                  rig->selected.rowsReset ();
                  expect (!rig->selected.record ().has_value (), "the new record is not the old one");
              });

        test ("the list follows new rows with nothing selected, or the last row selected; not with another row",
              [&] ()
              {
                  auto rig = makeRig (5);
                  expect (rig->selected.letsListFollow ());
                  rig->selected.select (5);
                  expect (rig->selected.letsListFollow ());
                  rig->selected.select (4);
                  expect (!rig->selected.letsListFollow ());
                  rig->selected.clear ();
                  expect (rig->selected.letsListFollow ());
              });

        test ("new rows leave the selection on its record, except the last row's, which moves on to the newest",
              [&] ()
              {
                  auto rig = makeRig (5);
                  rig->selected.select (3);
                  rig->log.append (note (9));
                  rig->view.update ();
                  rig->selected.rowsAppended (5);
                  expect (rig->selected.record () == 3u);

                  rig->selected.select (6);
                  rig->log.append (note (9));
                  rig->log.append (note (9));
                  rig->view.update ();
                  rig->selected.rowsAppended (6);
                  expect (rig->selected.record () == 8u);
                  expect (rig->selected.letsListFollow ());
              });
    }
};

static Test_SelectedRow testSelectedRow;
