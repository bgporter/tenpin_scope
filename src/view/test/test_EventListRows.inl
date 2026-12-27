// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_EventListRows : public TestSuite
{
public:
    /// Rows 20 px tall in a view 100 px tall: five rows in view.
    static constexpr int rowH  = 20;
    static constexpr int viewH = 100;

    Test_EventListRows ()
    : TestSuite ("EventListRows", "view")
    {
    }

    void runTest () override
    {
        using namespace scope;
        using namespace midi_literals;
        using Following = EventListRows::Following;

        /// A list of rows, kept as EventListView keeps it.
        struct Rig
        {
            CaptureLog log;
            FilteredView view { log };
            SelectedRow selected { view, log };
            EventListRows rows { selected };

            /// The area from y, as tall as the view.
            static juce::Rectangle<int> at (int y) { return { 0, y, 300, viewH }; }
            /// The area at the bottom of the list.
            juce::Rectangle<int> bottom () const { return at (std::max (0, rows.contentHeight () - viewH)); }

            /// Captures \c count rows and appends them while \c area is in view, then scrolls as told, as the list
            /// does.
            EventListRows::Appended add (int count, std::optional<juce::Rectangle<int>> area = std::nullopt)
            {
                const int first = static_cast<int> (view.size ());
                for (int i = 0; i < count; ++i)
                    log.append (Packet (Midi2NoteOn (1_gr, 1_ch, 60, 0x8000)));
                view.update ();
                const auto shown  = area.value_or (bottom ());
                const auto result = rows.rowsAppended (first, std::vector<int> (static_cast<size_t> (count), rowH), shown);
                rows.visibleAreaChanged (result.scrollToBottom ? bottom () : shown);
                return result;
            }

            /// The record on a row.
            uint64_t recordOn (int row) const { return view.sequence (static_cast<size_t> (row)); }
            void selectRow (int row) { selected.select (recordOn (row)); }
            int lastRow () const { return static_cast<int> (view.size ()) - 1; }
        };

        test ("rows are placed one under the other, and a y is in the last row starting at or above it",
              [&] ()
              {
                  Rig rig;
                  expectEquals (rig.rows.rowAt (50), 0, "no rows");
                  rig.rows.rebuild ({ 20, 30, 10 });
                  expectEquals (rig.rows.size (), 3);
                  expectEquals (rig.rows.contentHeight (), 60);
                  expectEquals (rig.rows.top (1), 20);
                  expectEquals (rig.rows.bottom (1), 50);
                  expectEquals (rig.rows.bottom (2), 60);
                  expectEquals (rig.rows.rowAt (-5), 0);
                  expectEquals (rig.rows.rowAt (19), 0);
                  expectEquals (rig.rows.rowAt (20), 1);
                  expectEquals (rig.rows.rowAt (59), 2);
                  expectEquals (rig.rows.rowAt (1000), 2);
              });

        test ("the last row shown is the last wholly in the area, or the one at its bottom edge",
              [&] ()
              {
                  Rig rig;
                  expectEquals (rig.rows.lastRowShown ({ 0, 0, 300, 80 }), -1);
                  // starting at 0, 20, 40, 60; 80 px in all
                  rig.rows.rebuild ({ 20, 20, 20, 20 });
                  expectEquals (rig.rows.lastRowShown ({ 0, 10, 300, 45 }), 1);
                  expectEquals (rig.rows.lastRowShown ({ 0, 0, 300, 80 }), 3);
                  expectEquals (rig.rows.lastRowShown ({ 0, 25, 300, 10 }), 1, "none wholly inside");

                  const auto shown = rig.rows.rowsShown ({ 0, 10, 300, 45 });
                  expectEquals (shown.first, 1, "row 0 starts above the area");
                  expectEquals (shown.last, 1);
              });

        test ("at the bottom: the area's bottom below the last row's top; an empty list is at the bottom",
              [&] ()
              {
                  Rig rig;
                  expect (rig.rows.atBottom ({}), "an empty list");
                  rig.rows.rebuild ({ 20, 20, 20, 20 });
                  expect (!rig.rows.atBottom ({ 0, 0, 300, 60 }), "the bottom exactly at the last row's top");
                  expect (rig.rows.atBottom ({ 0, 0, 300, 61 }), "one past it");
                  expect (!rig.rows.atBottom ({}), "an empty area");
              });

        test ("rows appended while following scroll into view",
              [&] ()
              {
                  Rig rig;
                  expect (rig.rows.state () == Following::following);
                  expect (rig.add (3).scrollToBottom);
                  expect (rig.add (10).scrollToBottom);
                  expect (rig.rows.state () == Following::following);
                  expectEquals (rig.rows.contentHeight (), 13 * rowH);
              });

        test ("a selected row other than the last holds the list; it follows again when the selection goes",
              [&] ()
              {
                  Rig rig;
                  rig.add (10);
                  rig.selectRow (8);
                  const auto held = rig.bottom ();
                  expect (!rig.add (3, held).scrollToBottom);
                  expect (rig.rows.state () == Following::held);
                  expect (!rig.add (3, held).scrollToBottom, "still held, though no longer at the bottom");
                  expect (rig.rows.state () == Following::held);

                  rig.selected.clear ();
                  expect (rig.add (1, held).scrollToBottom);
                  expect (rig.rows.state () == Following::following);
              });

        test ("a held list follows again when the selection reaches the last row",
              [&] ()
              {
                  Rig rig;
                  rig.add (10);
                  rig.selectRow (8);
                  const auto held = rig.bottom ();
                  rig.add (3, held);
                  rig.selectRow (rig.lastRow ());
                  expect (rig.add (1, held).scrollToBottom);
                  expectEquals (*rig.selected.record (), rig.recordOn (rig.lastRow ()), "and moves on with it");
              });

        test ("a list scrolled away during a hold does not scroll when the selection then goes",
              [&] ()
              {
                  Rig rig;
                  rig.add (20);
                  rig.selectRow (18);
                  rig.add (3, rig.bottom ());
                  rig.rows.visibleAreaChanged (Rig::at (0));
                  expect (rig.rows.state () == Following::scrolledAway);
                  rig.selected.clear ();
                  expect (!rig.add (3, Rig::at (0)).scrollToBottom);
                  expect (rig.rows.state () == Following::scrolledAway);
              });

        test ("a selection on the last row moves on with new rows while following, and stays put scrolled away",
              [&] ()
              {
                  Rig rig;
                  rig.add (10);
                  rig.selectRow (rig.lastRow ());
                  const auto moved = rig.add (3);
                  expect (moved.scrollToBottom && moved.selectionMoved);
                  expectEquals (*rig.selected.record (), rig.recordOn (rig.lastRow ()));

                  const auto kept = rig.recordOn (rig.lastRow ());
                  rig.rows.visibleAreaChanged (Rig::at (0));
                  const auto stayed = rig.add (3, Rig::at (0));
                  expect (!stayed.scrollToBottom && !stayed.selectionMoved);
                  expectEquals (*rig.selected.record (), kept);
              });

        test ("scrolling back to the bottom follows, or holds for a selection; the same or an empty area does nothing",
              [&] ()
              {
                  Rig rig;
                  rig.add (20);
                  rig.rows.visibleAreaChanged ({});
                  expect (rig.rows.state () == Following::following, "an empty area");
                  rig.rows.visibleAreaChanged (Rig::at (0));
                  expect (rig.rows.state () == Following::scrolledAway);
                  rig.rows.visibleAreaChanged (rig.bottom ());
                  expect (rig.rows.state () == Following::following);

                  rig.selectRow (3);
                  rig.rows.visibleAreaChanged (rig.bottom ());
                  expect (rig.rows.state () == Following::following, "the same area");
                  rig.rows.visibleAreaChanged (rig.bottom ().translated (0, -1));
                  expect (rig.rows.state () == Following::held);
                  const auto held = rig.bottom ().translated (0, -1);
                  rig.add (5, held);
                  rig.rows.visibleAreaChanged (held.withTrimmedRight (15));
                  expect (rig.rows.state () == Following::held, "a scroll bar coming is not a scroll");
                  rig.selected.clear ();
                  expect (rig.rows.state () == Following::following, "a held list follows once the selection goes");
              });

        test ("a rebuild places every row again and keeps following as it was; an empty list follows",
              [&] ()
              {
                  Rig rig;
                  rig.add (20);
                  rig.rows.visibleAreaChanged (Rig::at (0));
                  rig.rows.rebuild (std::vector<int> (20, 40));
                  expectEquals (rig.rows.contentHeight (), 800);
                  expectEquals (rig.rows.top (19), 760);
                  expect (rig.rows.state () == Following::scrolledAway);
                  rig.rows.rebuild (std::vector<int> (3, 20));
                  rig.rows.visibleAreaChanged (Rig::at (0));
                  expect (rig.rows.state () == Following::following, "the same area decides again over new rows");
                  rig.rows.rebuild ({});
                  expectEquals (rig.rows.size (), 0);
                  expect (rig.rows.state () == Following::following);
              });

        test ("a plan gives views to the rows in the area and a margin either side, moving the least",
              [&] ()
              {
                  Rig rig;
                  rig.rows.rebuild (std::vector<int> (100, 20));
                  using R = juce::Range<int>;

                  // nothing held: rows 0 to 4 are in view, then 5 at the bottom edge and 6
                  auto p = rig.rows.plan ({}, Rig::at (0));
                  expect (p.dropTop == 0 && p.dropBottom == 0 && p.addTop.isEmpty ());
                  expect (p.addBottom == R (0, 7));
                  expect (rig.rows.plan (R (0, 7), Rig::at (0)).isEmpty (), "held as planned");

                  // scrolling down 30 px: rows 1 to 6 in view
                  p = rig.rows.plan (R (0, 7), Rig::at (30));
                  expectEquals (p.dropTop, 0, "row 0 is in the margin");
                  expect (p.addBottom == R (7, 8) && p.dropBottom == 0 && p.addTop.isEmpty ());

                  // scrolling down further: rows 9 to 14 in view
                  p = rig.rows.plan (R (0, 8), Rig::at (190));
                  expect (p.dropTop == 7 && p.dropBottom == 0 && p.addBottom == R (8, 16) && p.addTop.isEmpty ());

                  // scrolling up: rows 5 to 10 in view
                  p = rig.rows.plan (R (7, 16), Rig::at (110));
                  expect (p.addTop == R (3, 7) && p.dropBottom == 4 && p.dropTop == 0 && p.addBottom.isEmpty ());

                  // a jump: nothing held is wanted
                  p = rig.rows.plan (R (0, 7), Rig::at (1500));
                  expect (p.dropBottom + p.dropTop == 7 && p.addBottom == R (73, 82) && p.addTop.isEmpty ());

                  // a gap between what is held and what is in view, as after rows came below a held list
                  p = rig.rows.plan (R (0, 5), Rig::at (160));
                  expect (p.dropTop + p.dropBottom == 5 && p.addBottom == R (6, 15));

                  // no rows: everything goes
                  rig.rows.rebuild ({});
                  p = rig.rows.plan (R (3, 9), Rig::at (0));
                  expect (p.dropTop + p.dropBottom == 6 && p.addTop.isEmpty () && p.addBottom.isEmpty ());
              });

        test ("dropped rows move the rest up, and leave following as it was",
              [&] ()
              {
                  Rig rig;
                  const auto drop = [&rig] (int count)
                  {
                      rig.log.dropBefore (rig.log.firstSequence () + static_cast<uint64_t> (count));
                      rig.view.update ();
                      return rig.rows.rowsDropped (count);
                  };
                  rig.add (20);
                  expectEquals (drop (5), 5 * rowH);
                  expectEquals (rig.rows.size (), 15);
                  expectEquals (rig.rows.contentHeight (), 15 * rowH);
                  expectEquals (rig.rows.top (0), 0);
                  expectEquals (rig.rows.bottom (14), 15 * rowH);
                  expectEquals (rig.rows.rowAt (rowH), 1);
                  expect (rig.rows.isFollowing ());
                  expect (rig.add (1).scrollToBottom);

                  // scrolled away, it stays so as the view moves up with the rows
                  rig.rows.visibleAreaChanged (Rig::at (100));
                  drop (2);
                  rig.rows.visibleAreaChanged (Rig::at (100 - 2 * rowH));
                  expect (rig.rows.state () == Following::scrolledAway);

                  // a selected row is kept until it goes
                  rig.selectRow (1);
                  const auto record = rig.recordOn (1);
                  drop (1);
                  expect (rig.selected.record () == record);
                  drop (1);
                  expect (!rig.selected.record ());

                  drop (rig.rows.size ());
                  expectEquals (rig.rows.contentHeight (), 0);
              });
    }
};

static Test_EventListRows testEventListRows;
