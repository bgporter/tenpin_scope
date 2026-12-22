// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

#include "midi/test/midiTestHelpers.h"

class Test_ScopeUtility : public TestSuite
{
public:
    Test_ScopeUtility ()
    : TestSuite ("Packet Utility", "midi")
    {
    }

    void runTest () override
    {
        using namespace scope;

        test ("wire layout",
              [&] ()
              {
                  expectEquals (hexWord (NoOp ().word (0)), hexWord (0x00000000u));
                  expectEquals (hexWord (JrClock (0x1234).word (0)), hexWord (0x00101234u));
                  expectEquals (hexWord (JrTimestamp (0xABCD).word (0)), hexWord (0x0020ABCDu));
                  expectEquals (hexWord (DeltaTicksPerQuarter (480).word (0)), hexWord (0x003001E0u));
                  expectEquals (hexWord (DeltaTicksSinceLast (0xFFFFF).word (0)), hexWord (0x004FFFFFu));
              });

        test ("tick values are clamped to their field widths",
              [&] ()
              {
                  expectEquals (JrClock (0x12345).ticks (), 0xFFFF);
                  expectEquals (DeltaTicksSinceLast (0x123456).ticks (), 0xFFFFF);
                  expectEquals (JrTimestamp (-5).ticks (), 0);
              });

        test ("reads fields from words",
              [&] ()
              {
                  DeltaTicksSinceLast d { Packet { { 0x00412345u, 0, 0, 0 } } };
                  expectEquals (d.status (), UmpValues::Utility::deltaClockstampSinceLastEvent);
                  expectEquals (d.ticks (), 0x12345);
                  expectEquals (d.size (), 1);
              });
    }
};

static Test_ScopeUtility testScopeUtility;
