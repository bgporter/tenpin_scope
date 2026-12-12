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

class Test_Settling : public TestSuite
{
public:
    Test_Settling ()
    : TestSuite ("Settling", "controller")
    {
    }

    void runTest () override
    {
        test ("the first list waits for quiet too, and is due once", [&] ()
              {
                  Settling settling { 10.0 };
                  expect (!settling.takeSettled (10.1));
                  expect (settling.takeSettled (10.0 + Settling::kQuietPeriod));
                  expect (!settling.takeSettled (11.0), "once");
              });

        test ("a burst of changes is due once, a quiet period after its last change", [&] ()
              {
                  Settling settling { 0.0 };
                  expect (settling.takeSettled (1.0));
                  for (int i = 0; i < 10; ++i)
                  {
                      settling.changed (2.0 + i * 0.002);
                      expect (!settling.takeSettled (2.0 + i * 0.002 + 0.001), "not during the burst");
                  }
                  const double last = 2.0 + 9 * 0.002;
                  expect (!settling.takeSettled (last + Settling::kQuietPeriod - 0.01));
                  expect (settling.takeSettled (last + Settling::kQuietPeriod));
                  expect (!settling.takeSettled (last + 1.0));
              });

        test ("nothing is due without a change", [&] ()
              {
                  Settling settling { 0.0 };
                  expect (settling.takeSettled (1.0));
                  expect (!settling.takeSettled (5.0));
              });
    }
};

static Test_Settling test_Settling;
