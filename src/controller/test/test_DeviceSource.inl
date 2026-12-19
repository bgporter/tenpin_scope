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

class Test_DeviceSource : public TestSuite
{
public:
    Test_DeviceSource ()
    : TestSuite ("DeviceSource", "controller")
    {
    }

    void runTest () override
    {
        using Held   = DeviceSource::Held;
        using Change = DeviceSource::Change;

        test ("an input or output that is alive and still needed is left as it is", [&] ()
              { expect (DeviceSource::changeFor (Held::alive, true) == Change::leave); });

        test ("one that is needed is opened where there is none, or what it led to has gone", [&] ()
              {
                  expect (DeviceSource::changeFor (Held::none, true) == Change::open);
                  expect (DeviceSource::changeFor (Held::dead, true) == Change::open);
              });

        test ("one that is no longer needed is closed, whether or not it is still alive", [&] ()
              {
                  expect (DeviceSource::changeFor (Held::alive, false) == Change::close);
                  expect (DeviceSource::changeFor (Held::dead, false) == Change::close);
              });

        // a port that only receives has no input to close: that must not count as a change
        test ("nothing is done where there is none and none is needed", [&] ()
              { expect (DeviceSource::changeFor (Held::none, false) == Change::leave); });
    }
};

static Test_DeviceSource test_DeviceSource;
