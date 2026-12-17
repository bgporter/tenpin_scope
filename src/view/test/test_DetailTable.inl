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

class Test_DetailTable : public TestSuite
{
public:
    Test_DetailTable ()
    : TestSuite ("DetailTable", "view")
    {
    }

    static std::shared_ptr<ColumnSet> columns ()
    {
        return std::make_shared<ColumnSet> (std::vector<ColumnSet::Spec> {
            { "A", 100, 40, true }, { "B", 60, 20, true }, { "C", 50, 30, false }, { "D", 200, 80, false } });
    }

    template <typename T> static int count (juce::Component& parent)
    {
        int n = 0;
        for (auto* c : parent.getChildren ())
            if (dynamic_cast<T*> (c) != nullptr)
                ++n;
        return n;
    }

    void runTest () override
    {
        setup (
            [this] ()
            {
                set   = columns ();
                table = std::make_unique<DetailTable> (set);
            });
        tearDown (
            [this] ()
            {
                table = nullptr;
                set   = nullptr;
            });

        test ("a handle follows each column that can be dragged, except the last",
              [&] ()
              {
                  expectEquals (count<ResizeHandle> (*table), 2);
              });

        test ("cells sit in their columns, the last one taking the rest",
              [&] ()
              {
                  juce::TextButton button;
                  table->setRows ({ { { { "one" }, { "two" }, { {}, StatusLevel::none, &button }, { "four" } }, "row" } });
                  table->setSize (set->minTotalWidth () + 100, table->getIdealHeight ());
                  expect (button.getParentComponent () == table.get ());
                  expectEquals (button.getX (), set->xOf (2));
                  expectEquals (button.getY (), DetailTable::kRowHeight + 1);
                  expect (table->getMinWidth () == set->minTotalWidth ());
              });

        test ("the same rows change nothing, and a dragged column moves the cells after it",
              [&] ()
              {
                  juce::TextButton button;
                  std::vector<DetailTable::Row> rows { { { { "one" }, { "two" }, { {}, StatusLevel::none, &button }, { "four" } }, "row" } };
                  table->setRows (rows);
                  table->setSize (600, table->getIdealHeight ());
                  const auto children = table->getNumChildComponents ();
                  table->setRows (rows);
                  expectEquals (table->getNumChildComponents (), children);

                  const int before = button.getX ();
                  set->setWidth (0, 150);
                  expectEquals (button.getX (), before + 50);
              });

        test ("a control that is no longer in a row is taken out of the table",
              [&] ()
              {
                  juce::TextButton button;
                  table->setRows ({ { { { "one" }, { "two" }, { {}, StatusLevel::none, &button }, { "four" } }, "row" } });
                  expect (button.getParentComponent () == table.get ());
                  table->setRows ({});
                  expect (button.getParentComponent () == nullptr);
              });
    }

private:
    std::shared_ptr<ColumnSet> set;
    std::unique_ptr<DetailTable> table;
};

static Test_DetailTable testDetailTable;
