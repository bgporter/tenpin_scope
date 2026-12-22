// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include <vector>

class Test_ProfileForgetter : public TestSuite
{
public:
    Test_ProfileForgetter ()
    : TestSuite ("ProfileForgetter", "controller")
    {
    }

    void runTest () override
    {
        test ("an endpoint's profiles are forgotten when it disconnects and when it reconnects, and at no other time",
              [&] ()
              {
                  MidiEndpointProperties properties { juce::ump::EndpointId {} };
                  properties.endpointIndex = 7;
                  properties.isInputAlive  = true;
                  properties.isOutputAlive = true;
                  std::vector<int> forgotten;
                  ProfileForgetter forgetter { properties, [&] (int index) { forgotten.push_back (index); } };

                  // a list change that finds it as it was
                  properties.isInputAlive  = true;
                  properties.isOutputAlive = true;
                  properties.name          = "Renamed";
                  // one side going leaves the device there
                  properties.isOutputAlive = false;
                  expect (forgotten.empty ());

                  properties.isInputAlive = false;
                  expect (forgotten == std::vector<int> { 7 });
                  properties.isOutputAlive = true;
                  expect (forgotten == std::vector<int> { 7, 7 });
                  properties.isInputAlive = true;
                  expectEquals ((int) forgotten.size (), 2);
              });
    }
};

static Test_ProfileForgetter testProfileForgetter;
