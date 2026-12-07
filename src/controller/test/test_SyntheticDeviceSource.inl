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

#include "midi/ump/stream.h"

class Test_SyntheticDeviceSource : public TestSuite
{
public:
    Test_SyntheticDeviceSource ()
    : TestSuite ("SyntheticDeviceSource", "controller")
    {
    }

    void runTest () override
    {
        using namespace scope;

        double clock = 10.0;
        const auto received = [] (SyntheticDeviceSource& source)
        {
            std::vector<std::pair<Packet, double>> list;
            source.poll ([&] (const Packet& p, double at) { list.emplace_back (p, at); });
            return list;
        };

        test ("what is sent reaches the device, and its answer arrives only once it is due, stamped with the time",
              [&] ()
              {
                  SyntheticDeviceSource source { [&] { return clock; }, 0x123 };
                  const std::array<Packet, 1> ask { EndpointDiscovery (1, 1, true, false, false, false, false) };
                  expect (source.send (ask));
                  expect (received (source).empty (), "not due yet");
                  clock += SyntheticDevice::kReplyDelay + 0.001;
                  const auto got = received (source);
                  expectEquals ((int) got.size (), 1);
                  if (!got.empty ())
                  {
                      expectEquals (Stream { got[0].first }.status (), (int) StreamStatus::endpointInfoNotification);
                      expectEquals (got[0].second, clock);
                  }
                  expect (received (source).empty (), "each once");
              });

        test ("a restart gives the device a new MUID",
              [&] ()
              {
                  SyntheticDeviceSource source { [&] { return clock; }, 0x123 };
                  source.restart ();
                  expect (source.getDevice ().muid () != 0x123);
              });
    }
};

static Test_SyntheticDeviceSource test_SyntheticDeviceSource;
