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

class Test_Zoom : public TestSuite
{
public:
    Test_Zoom ()
    : TestSuite ("Zoom", "model")
    {
    }

    void runTest () override
    {
        test ("zooming in from actual size goes through every step, then stays at 300 %",
              [&] ()
              {
                  const std::vector<int> expected { 110, 125, 150, 175, 200, 250, 300, 300 };
                  std::vector<int> seen;
                  int percent = 100;
                  for (std::size_t i = 0; i < expected.size (); ++i)
                      seen.push_back (percent = zoom::zoomedIn (percent));
                  expect (seen == expected);
              });

        test ("zooming out from 300 % goes back through every step, then stays at actual size",
              [&] ()
              {
                  const std::vector<int> expected { 250, 200, 175, 150, 125, 110, 100, 100 };
                  std::vector<int> seen;
                  int percent = 300;
                  for (std::size_t i = 0; i < expected.size (); ++i)
                      seen.push_back (percent = zoom::zoomedOut (percent));
                  expect (seen == expected);
              });

        test ("a saved zoom that is not a step snaps to the nearest one, and one out of range to the end it passed",
              [&] ()
              {
                  expectEquals (zoom::nearestStep (150), 150);
                  expectEquals (zoom::nearestStep (130), 125);
                  expectEquals (zoom::nearestStep (140), 150);
                  expectEquals (zoom::nearestStep (226), 250);
                  expectEquals (zoom::nearestStep (105), 100, "halfway between two steps takes the smaller");
                  expectEquals (zoom::nearestStep (50), 100);
                  expectEquals (zoom::nearestStep (0), 100);
                  expectEquals (zoom::nearestStep (-20), 100);
                  expectEquals (zoom::nearestStep (1000), 300);
              });
    }
};

static Test_Zoom testZoom;
