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
        test ("an endpoint's profiles are forgotten when its input goes and when it comes back, and at no other time",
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
                  // profiles are heard through the input
                  properties.isOutputAlive = false;
                  expect (forgotten.empty ());

                  properties.isInputAlive = false;
                  expect (forgotten == std::vector<int> { 7 });
                  properties.isOutputAlive = true;
                  expect (forgotten == std::vector<int> { 7 });
                  // the Out of a MIDI 1.0 device stayed listed while its In was away
                  properties.isInputAlive = true;
                  expect (forgotten == std::vector<int> { 7, 7 });
              });
    }
};

static Test_ProfileForgetter testProfileForgetter;
