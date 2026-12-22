// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_EndpointSolo : public TestSuite
{
public:
    Test_EndpointSolo ()
    : TestSuite ("EndpointSolo", "controller")
    {
    }

    void runTest () override
    {
        using Event = EndpointSolo::Event;

        test ("with no solo, nothing is muted by one", [&] ()
              {
                  EndpointSolo solo;
                  expect (!solo.any ());
                  expect (!solo.isSoloed (0) && !solo.mutedBySolo (0));
              });

        test ("several endpoints can be soloed; every other is muted by solo", [&] ()
              {
                  EndpointSolo solo;
                  expect (solo.toggle (0) == Event::started);
                  expect (solo.toggle (2) == Event::added);
                  expect (solo.isSoloed (0) && solo.isSoloed (2));
                  expect (!solo.mutedBySolo (0) && !solo.mutedBySolo (2));
                  expect (solo.mutedBySolo (1));
              });

        test ("toggling a soloed endpoint takes it out, and the last one out ends the solo", [&] ()
              {
                  EndpointSolo solo;
                  solo.toggle (0);
                  solo.toggle (2);
                  expect (solo.toggle (0) == Event::removed);
                  expect (solo.mutedBySolo (0));
                  expect (solo.toggle (2) == Event::ended);
                  expect (!solo.any () && !solo.mutedBySolo (0));
              });

        test ("soloing one endpoint alone clears the other solos", [&] ()
              {
                  EndpointSolo solo;
                  solo.toggle (0);
                  solo.toggle (1);
                  expect (solo.only (2) == Event::started);
                  expect (solo.isSoloed (2) && !solo.isSoloed (0) && !solo.isSoloed (1));
              });

        test ("a soloed endpoint that is removed leaves the solo, which ends with the last one", [&] ()
              {
                  EndpointSolo solo;
                  expect (!solo.endpointRemoved (0).has_value ());
                  solo.toggle (0);
                  solo.toggle (1);
                  expect (!solo.endpointRemoved (2).has_value (), "not soloed");
                  expect (!solo.endpointRemoved (0).has_value (), "another is still soloed");
                  expect (solo.any () && !solo.isSoloed (0));
                  expect (solo.endpointRemoved (1) == Event::endedByRemoval);
                  expect (!solo.any ());
              });

        test ("muting a soloed endpoint takes it out of the solo, which ends with the last one", [&] ()
              {
                  EndpointSolo solo;
                  expect (!solo.endpointMuted (0).has_value ());
                  solo.toggle (0);
                  solo.toggle (1);
                  expect (!solo.endpointMuted (2).has_value (), "not soloed");
                  expect (solo.endpointMuted (0) == Event::removed);
                  expect (!solo.isSoloed (0) && solo.isSoloed (1));
                  expect (solo.endpointMuted (1) == Event::ended);
                  expect (!solo.any ());
              });

        test ("clearing ends every solo, and says whether there was one", [&] ()
              {
                  EndpointSolo solo;
                  expect (!solo.clear ());
                  solo.toggle (0);
                  solo.toggle (1);
                  expect (solo.clear ());
                  expect (!solo.any ());
              });
    }
};

static Test_EndpointSolo testEndpointSolo;
