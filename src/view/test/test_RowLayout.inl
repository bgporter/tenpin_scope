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

#include "view/eventView.h"
#include "view/lookAndFeel.h"
#include "model/persistentContext.h"
#include "model/runtimeContext.h"

class Test_RowLayout : public TestSuite
{
public:
    Test_RowLayout ()
    : TestSuite ("RowLayout", "view")
    {
    }

    void runTest () override
    {
        setup (
            [this] ()
            {
                context     = std::make_unique<AppContext> (juce::File ());
                lookAndFeel = std::make_unique<_10PinLookAndFeel> (*context, juce::File {});
                // EventView's values take their fonts from the default look and feel, as in the app
                juce::LookAndFeel::setDefaultLookAndFeel (lookAndFeel.get ());
            });

        tearDown (
            [this] ()
            {
                juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
                lookAndFeel = nullptr;
                context     = nullptr;
            });

        test ("a row without fields is one line high",
              [&] ()
              {
                  const auto row = makeRow ({ {} });
                  expectEquals (measure ().height (row, 1200, columns ()), oneLine ());
                  expectEquals (measure ().height (row, 300, columns ()), oneLine ());
              });

        test ("a row with a spec problem is at least two lines high: its mark goes under the time",
              [&] ()
              {
                  Field problem { "spec problem", "bad" };
                  problem.problem = true;
                  const auto row  = makeRow ({ { problem } });
                  expectEquals (measure ().height (row, 1200, columns ()), 2 * oneLine ());
                  EventView view { *context };
                  view.show (row);
                  expectEquals (view.getContentHeight (1200), 2 * oneLine ());
                  // one that is taller already gains nothing
                  const auto two = makeRow ({ { { "grp", "1" } }, { problem } });
                  expectEquals (measure ().height (two, 1200, columns ()), 2 * oneLine ());
              });

        test ("each line break adds a line, wide or narrow",
              [&] ()
              {
                  const auto row = makeRow ({ { { "grp", "1" } }, { { "ump", "40903C00" } }, { { "a", "b" } } });
                  expectEquals (measure ().height (row, 1600, columns ()), 3 * oneLine ());
                  expectEquals (measure ().height (row, rowLayout::minWrapWidth - 1, columns ()), 3 * oneLine ());
              });

        test ("values wrap when they overflow a wide row, and not below the wrap width",
              [&] ()
              {
                  const auto row = longRow ();
                  const int wide = measure ().height (row, 4000, columns ());
                  expectEquals (wide, oneLine ());
                  const int wrapped = measure ().height (row, 700, columns ());
                  expect (wrapped > oneLine (), juce::String (wrapped));
                  expectEquals (measure ().height (row, rowLayout::minWrapWidth - 1, columns ()), oneLine ());
              });

        test ("a larger text height makes a taller row",
              [&] ()
              {
                  const auto row  = makeRow ({ { { "grp", "1" } }, { { "ump", "40903C00" } } });
                  const int small = measure ().height (row, 1200, columns ());
                  PersistentContext { *context }.eventViewContext.textHeight = 22.f;
                  expect (measure ().height (row, 1200, columns ()) > small);
              });

        test ("columns keep their saved widths when there is room",
              [&] ()
              {
                  // 90 + 140 + 160, three dividers and 150 for Data
                  for (int listWidth : { 555, 1200 })
                      expectColumns (saved ().fitted (listWidth), 90, 140, 160);
              });

        test ("Source and Event shrink in proportion while Time keeps its width",
              [&] ()
              {
                  const auto drawn = saved ().fitted (405);
                  expectColumns (drawn, 90, 70, 80);
                  expectEquals (405 - drawn.valuesOriginX (), 150);
              });

        test ("Source and Event each stop at 20",
              [&] ()
              {
                  // Source reaches 20 first; Event goes on shrinking
                  expectColumns (rowLayout::Columns { 90, 40, 360 }.fitted (355), 90, 20, 80);
                  expectColumns (rowLayout::Columns { 90, 360, 40 }.fitted (355), 90, 80, 20);
                  expectColumns (saved ().fitted (295), 90, 20, 20);
              });

        test ("Data gets less than 150 only once Source and Event are both 20",
              [&] ()
              {
                  for (int listWidth = 296; listWidth <= 555; ++listWidth)
                      expectEquals (listWidth - saved ().fitted (listWidth).valuesOriginX (), 150);

                  expectColumns (saved ().fitted (245), 90, 20, 20);
                  expectEquals (245 - saved ().fitted (245).valuesOriginX (), 100);
                  expectColumns (saved ().fitted (0), 90, 20, 20);
              });

        test ("a collapsed Source column is as wide as its arrow, and only Event shrinks",
              [&] ()
              {
                  RuntimeContext rc { *context };
                  rc.sourceArrowWidth = 24;
                  const auto collapsed = rowLayout::Columns::from (rc);
                  expectColumns (collapsed, 90, 24, 160);
                  // 90 + 24, three dividers and 150 for Data leave Event 81
                  expectColumns (collapsed.fitted (360), 90, 24, 81);
                  expectColumns (collapsed.fitted (0), 90, 24, 20);
                  rc.sourceArrowWidth = 0;
                  expectColumns (rowLayout::Columns::from (rc), 90, 140, 160);
              });

        test ("saved widths return when the list widens",
              [&] ()
              {
                  const auto columnsSaved = saved ();
                  expectColumns (columnsSaved.fitted (300), 90, 21, 24);
                  expectColumns (columnsSaved.fitted (800), 90, 140, 160);
              });

        test ("a drag can widen a column only until Data is down to 150",
              [&] ()
              {
                  expectEquals (saved ().dragSlack (700), 145);
                  expectEquals (saved ().dragSlack (555), 0);
                  // Data already has less than that
                  expectEquals (rowLayout::Columns { 90, 20, 20 }.dragSlack (245), 0);
              });

        test ("a row too narrow for the saved widths is laid out with the drawn ones",
              [&] ()
              {
                  // two values that fit side by side in the 150 Data keeps, but not after the saved columns
                  const std::vector<rowLayout::ValueWidth> widths { 70, 70 };
                  const auto placements = rowLayout::place (widths, 600, { 90, 200, 400 }, 0);
                  expectEquals (placements.back ().line, 0);
              });

        test ("columns of data stand apart, and one that wraps starts under the first one's bytes",
              [&] ()
              {
                  // 350 for Data after the saved columns, and no padding
                  const int width = columns ().valuesOriginX () + 350;
                  const std::vector<rowLayout::ValueWidth> widths { 200, 100, 100, 100 };
                  const std::vector<rowLayout::Spacing> spacing { { 0, 10 }, { 50, 10 }, { 50, 10 }, { 50, 10 } };
                  juce::StringArray placed;
                  for (const auto& p : rowLayout::place (widths, width, columns (), 0, 0, spacing))
                      placed.add (juce::String (p.line) + ":" + juce::String (p.x));
                  expectEquals (placed.joinIntoString (" "), juce::String ("0:0 0:210 1:50 1:160"));

                  // one wider than the row stays where it starts
                  const auto wide = rowLayout::place ({ 900, 900 }, width, columns (), 0, 0, { { 0, 0 }, { 50, 0 } });
                  expectEquals (wide.back ().line, 1);
                  expectEquals (wide.back ().x, 50);
              });

        test ("a column is indented by the first one's label, and padded numbers are as wide as long ones",
              [&] ()
              {
                  const auto row = makeRow ({ { { "grp", "1" } }, { column ("data", "  5   6"), column ("", "100 200") } });
                  const auto spacing = rowLayout::spacingFor (row, lookAndFeel->getLabelFont (),
                                                              lookAndFeel->getValueFont ());
                  expectEquals ((int) spacing.size (), 4);
                  for (const size_t plain : { size_t { 0 }, size_t { 1 } })
                  {
                      expectEquals (spacing[plain].indent, 0);
                      expectEquals (spacing[plain].gap, 0);
                  }
                  expectEquals (spacing[2].indent, 0);
                  expect (spacing[3].indent > 0);
                  expect (spacing[2].gap > 0 && spacing[3].gap == spacing[2].gap);

                  const auto widthOf = [&] (const juce::String& label, const juce::String& value)
                  { return LabeledValue { *context, label, {}, value, {} }.getWidth (); };
                  expectWithinAbsoluteError (widthOf ("", "  5   6"), widthOf ("", "100 200"), 0.5f);
                  expectWithinAbsoluteError (widthOf ("data", "  5   6") - widthOf ("", "  5   6"),
                                             static_cast<float> (spacing[3].indent), 1.0f);
              });

        test ("an expandable row's first line leaves room for its icon, so its values wrap sooner",
              [&] ()
              {
                  const auto plain = longRow ();
                  const auto withIcon = expandable (longRow ());
                  bool wrapsSooner    = false;
                  for (int width = rowLayout::minWrapWidth; width <= 2400; width += 10)
                  {
                      const int plainHeight = measure ().height (plain, width, columns ());
                      const int iconHeight  = measure ().height (withIcon, width, columns ());
                      expect (iconHeight >= plainHeight);
                      wrapsSooner = wrapsSooner || iconHeight > plainHeight;
                  }
                  expect (wrapsSooner);
                  // the icon takes no line of its own
                  expectEquals (measure ().height (expandable (makeRow ({ {} })), 1200, columns ()), oneLine ());
              });

        test ("matches the height EventView takes for the same Row",
              [&] ()
              {
                  const std::vector<Row> rows {
                      makeRow ({ {} }),
                      makeRow ({ { { "grp", "1" }, { "ch", "1" }, { "note", "C3 (60)" }, { "vel", "100" } },
                                 { { "ump", "40903C00 64000000" } } }),
                      longRow (),
                      makeRow ({ {}, { { "", "a value alone" } }, { { "a label alone", "" } } }),
                      expandable (longRow ()),
                      expandable (makeRow ({ { { "grp", "1" } }, { { "ump", "40903C00" } } })),
                      makeRow ({ { { "grp", "1" } },
                                 { column ("data", "00 01 02 03 04 05 06 07 08 09 0A 0B 0C 0D 0E 0F"),
                                   column ("", "10 11 12 13 14 15 16 17 18 19 1A 1B 1C 1D 1E 1F"),
                                   column ("", "20 21 22 23") },
                                 { { "spec problem", "data set is missing a chunk" } } }),
                  };
                  for (float textHeight : { 11.f, 14.f, 20.f })
                  {
                      PersistentContext { *context }.eventViewContext.textHeight = textHeight;
                      for (int width : { 300, rowLayout::minWrapWidth, 640, 900, 2000 })
                      {
                          for (size_t i = 0; i < rows.size (); ++i)
                          {
                              EventView view { *context };
                              view.show (rows[i]);
                              expectEquals (measure ().height (rows[i], width, columns ()),
                                            view.getContentHeight (width),
                                            "row " + juce::String (i) + " at width " + juce::String (width)
                                                + ", text height " + juce::String (textHeight));
                          }
                      }
                  }
              });
    }

private:
    RowMeasure measure () const { return { lookAndFeel->getLabelFont (), lookAndFeel->getValueFont () }; }

    rowLayout::Columns columns () const
    {
        RuntimeContext rc { *context };
        return rowLayout::Columns::from (rc);
    }

    /// The default saved widths.
    static rowLayout::Columns saved () { return { 90, 140, 160 }; }

    void expectColumns (const rowLayout::Columns& columns, int time, int endpoint, int event)
    {
        expectEquals (columns.time, time);
        expectEquals (columns.endpoint, endpoint);
        expectEquals (columns.event, event);
    }

    /// The height of a one-line row, from the font: the time text's height plus its padding.
    int oneLine () const
    {
        const auto textHeight = lookAndFeel->getValueFont ().getHeight ();
        return juce::roundToInt (std::ceil (textHeight * (1.0f + 2.0f * rowLayout::paddingFraction)));
    }

    static Row makeRow (std::vector<std::vector<Field>> lines)
    {
        Row row;
        row.time     = "12.345";
        row.endpoint = "Synthetic Input";
        row.name     = "MIDI 2 Note On";
        row.style    = RowStyle::midi2;
        row.lines    = std::move (lines);
        return row;
    }

    static Field column (const juce::String& label, const juce::String& value)
    {
        Field field { label, value };
        field.column = true;
        return field;
    }

    static Row expandable (Row row)
    {
        row.expandable = true;
        return row;
    }

    /// One line of many short values: about 1100 pixels at the default text height.
    static Row longRow ()
    {
        std::vector<Field> line;
        for (int i = 0; i < 24; ++i)
            line.push_back ({ "", juce::String::toHexString (0x10 + i).toUpperCase () + "5A" });
        return makeRow ({ line });
    }

    std::unique_ptr<AppContext> context;
    std::unique_ptr<_10PinLookAndFeel> lookAndFeel;
};

static Test_RowLayout testRowLayout;
