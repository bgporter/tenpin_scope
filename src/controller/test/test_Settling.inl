// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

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
