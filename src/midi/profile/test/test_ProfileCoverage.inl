// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_ProfileCoverage : public TestSuite
{
public:
    Test_ProfileCoverage ()
    : TestSuite ("ProfileCoverage", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;

        const auto profile = [] (int address, int group, int channels = 0, int firstGroup = -1, int numGroups = 1)
        {
            EnabledProfile p;
            p.address    = address;
            p.group      = group;
            p.channels   = channels;
            p.firstGroup = firstGroup < 0 ? group : firstGroup;
            p.numGroups  = numGroups;
            return p;
        };

        test ("a single channel profile covers its channel and no other",
              [&] ()
              {
                  const auto p = profile (3, 1);
                  expect (covers (ProfileKind::singleChannel, p, 1, 3));
                  expect (!covers (ProfileKind::singleChannel, p, 1, 4));
                  expect (!covers (ProfileKind::singleChannel, p, 1, 2));
                  expect (!covers (ProfileKind::singleChannel, p, 0, 3)); // another group
                  expect (!covers (ProfileKind::singleChannel, p, 2, 3));
              });

        test ("a multi-channel profile covers its Manager Channel and the channels above it that it was enabled on",
              [&] ()
              {
                  const auto p = profile (2, 0, 4); // channels 3 to 6
                  expect (!covers (ProfileKind::multiChannel, p, 0, 1));
                  for (int c = 2; c <= 5; ++c)
                      expect (covers (ProfileKind::multiChannel, p, 0, c));
                  expect (!covers (ProfileKind::multiChannel, p, 0, 6));
                  expect (!covers (ProfileKind::multiChannel, p, 1, 3)); // its group only
              });

        test ("a multi-channel profile whose count reaches past channel 16 stops there",
              [&] ()
              {
                  const auto p = profile (12, 0, 10);
                  expect (covers (ProfileKind::multiChannel, p, 0, 15));
                  expect (!covers (ProfileKind::multiChannel, p, 0, 11));
              });

        test ("a multi-channel profile of unknown count covers its Manager Channel only",
              [&] ()
              {
                  const auto p = profile (5, 0, 0);
                  expect (covers (ProfileKind::multiChannel, p, 0, 5));
                  expect (!covers (ProfileKind::multiChannel, p, 0, 6));
                  expect (!covers (ProfileKind::multiChannel, p, 0, 4));
              });

        test ("a group profile covers all 16 channels of its group",
              [&] ()
              {
                  const auto p = profile (CiDeviceId::group, 2);
                  for (int c = 0; c < 16; ++c)
                  {
                      expect (covers (ProfileKind::group, p, 2, c));
                      expect (!covers (ProfileKind::group, p, 1, c));
                      expect (!covers (ProfileKind::group, p, 3, c));
                  }
              });

        test ("a function block profile covers every channel of every group of its function block",
              [&] ()
              {
                  const auto p = profile (CiDeviceId::functionBlock, 1, 0, 1, 3); // groups 2 to 4
                  for (int g = 1; g <= 3; ++g)
                      for (int c = 0; c < 16; ++c)
                          expect (covers (ProfileKind::functionBlock, p, g, c));
                  expect (!covers (ProfileKind::functionBlock, p, 0, 0));
                  expect (!covers (ProfileKind::functionBlock, p, 4, 0));
              });

        test ("a profile whose address does not fit its kind covers nothing",
              [&] ()
              {
                  expect (!covers (ProfileKind::singleChannel, profile (CiDeviceId::group, 0), 0, 0));
                  expect (!covers (ProfileKind::multiChannel, profile (CiDeviceId::functionBlock, 0), 0, 0));
                  expect (!covers (ProfileKind::group, profile (4, 0), 0, 4));
                  expect (!covers (ProfileKind::group, profile (CiDeviceId::functionBlock, 0), 0, 0));
                  expect (!covers (ProfileKind::functionBlock, profile (CiDeviceId::group, 0), 0, 0));
                  expect (!covers (ProfileKind::functionBlock, profile (0, 0), 0, 0));
              });
    }
};

static Test_ProfileCoverage testProfileCoverage;
