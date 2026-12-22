// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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

        // a send only endpoint has no input to close: that must not count as a change
        test ("nothing is done where there is none and none is needed", [&] ()
              { expect (DeviceSource::changeFor (Held::none, false) == Change::leave); });
    }
};

static Test_DeviceSource test_DeviceSource;
