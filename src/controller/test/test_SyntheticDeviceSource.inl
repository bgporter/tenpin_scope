// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
