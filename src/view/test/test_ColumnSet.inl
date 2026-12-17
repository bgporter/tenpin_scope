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

class Test_ColumnSet : public TestSuite
{
public:
    Test_ColumnSet ()
    : TestSuite ("ColumnSet", "view")
    {
    }

    static ColumnSet make ()
    {
        return ColumnSet { { { "A", 100, 40, true }, { "B", 60, 20, true }, { "C", 200, 80, true } } };
    }

    void runTest () override
    {
        test ("columns start after the widths before them and a divider each",
              [&] ()
              {
                  auto set = make ();
                  expectEquals (set.xOf (0), 0);
                  expectEquals (set.xOf (1), 100 + rowLayout::dividerWidth);
                  expectEquals (set.xOf (2), 160 + 2 * rowLayout::dividerWidth);
              });

        test ("the last column takes the rest of the table, never less than its minimum",
              [&] ()
              {
                  auto set = make ();
                  expectEquals (set.widthIn (0, 900), 100);
                  expectEquals (set.widthIn (2, 900), 900 - set.xOf (2));
                  expectEquals (set.widthIn (2, 10), 80);
                  expectEquals (set.minTotalWidth (), set.xOf (2) + 80);
              });

        test ("a width is held between its minimum and the maximum, and a change is announced once",
              [&] ()
              {
                  auto set = make ();
                  struct Counter : juce::ChangeListener
                  {
                      void changeListenerCallback (juce::ChangeBroadcaster*) override { ++count; }
                      int count { 0 };
                  } counter;
                  set.addChangeListener (&counter);
                  set.setWidth (0, 5);
                  expectEquals (set.width (0), 40);
                  set.setWidth (0, 40);
                  expectEquals (counter.count, 1);
                  set.setWidth (1, 99999);
                  expectEquals (set.width (1), ColumnSet::kMaxWidth);
                  set.removeChangeListener (&counter);
              });

        test ("toString and restore round trip; bad or missing parts keep the width",
              [&] ()
              {
                  auto set = make ();
                  set.setWidth (0, 123);
                  set.setWidth (2, 321);
                  auto other = make ();
                  other.restore (set.toString ());
                  expectEquals (other.toString (), set.toString ());

                  auto partial = make ();
                  partial.restore ("77,abc");
                  expectEquals (partial.width (0), 77);
                  expectEquals (partial.width (1), 60);
                  expectEquals (partial.width (2), 200);
                  partial.restore ({});
                  expectEquals (partial.width (0), 77);
              });
    }
};

static Test_ColumnSet testColumnSet;
