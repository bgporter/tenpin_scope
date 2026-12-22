// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_PendingPackets : public TestSuite
{
public:
    Test_PendingPackets ()
    : TestSuite ("PendingPackets", "controller")
    {
    }

    void runTest () override
    {
        const uint32_t noteOn[] { 0x40904000u, 0x80000000u };
        const uint32_t clock[] { 0x10F80000u };

        test ("packets are taken oldest first, with their words and arrival time",
              [&] ()
              {
                  PendingPackets pending;
                  pending.push (noteOn, 2, 10.5);
                  pending.push (clock, 1, 10.75);
                  const auto taken = pending.take ();
                  expectEquals ((int) taken.size (), 2);
                  expectEquals ((int) taken[0].size, 2);
                  expect (taken[0].words[0] == 0x40904000u && taken[0].words[1] == 0x80000000u);
                  expectEquals (taken[0].time, 10.5);
                  expectEquals ((int) taken[1].size, 1);
                  expect (taken[1].words[0] == 0x10F80000u);
                  expectEquals (taken[1].time, 10.75);
                  expect (pending.take ().empty ());
              });

        test ("clear drops packets queued before it, but not after",
              [&] ()
              {
                  PendingPackets pending;
                  pending.push (noteOn, 2, 1.0);
                  pending.push (clock, 1, 1.1);
                  pending.clear ();
                  pending.push (clock, 1, 1.2);
                  const auto taken = pending.take ();
                  expectEquals ((int) taken.size (), 1);
                  expectEquals (taken[0].time, 1.2);
              });

        test ("the clock starts at the first packet it times",
              [&] ()
              {
                  CaptureClock c;
                  expectEquals (c.elapsed (100.0), 0.0);
                  expectEquals (c.elapsed (100.25), 0.25);
                  expectEquals (c.elapsed (101.0), 1.0);
              });

        test ("reset restarts the clock at the next packet",
              [&] ()
              {
                  CaptureClock c;
                  c.elapsed (100.0);
                  c.reset ();
                  expectEquals (c.elapsed (250.0), 0.0);
                  expectEquals (c.elapsed (250.5), 0.5);
              });
    }
};

static Test_PendingPackets testPendingPackets;
