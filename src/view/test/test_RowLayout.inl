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
                lookAndFeel = std::make_unique<_10PinLookAndFeel> (*context);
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

        test ("matches the height EventView takes for the same Row",
              [&] ()
              {
                  const std::vector<Row> rows {
                      makeRow ({ {} }),
                      makeRow ({ { { "grp", "1" }, { "ch", "1" }, { "note", "C3 (60)" }, { "vel", "100" } },
                                 { { "ump", "40903C00 64000000" } } }),
                      longRow (),
                      makeRow ({ {}, { { "", "a value alone" } }, { { "a label alone", "" } } }),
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
