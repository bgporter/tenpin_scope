// SPDX-FileCopyrightText: 2025-2026 tetrakite LLC
// SPDX-License-Identifier: LicenseRef-PolyForm-Internal-Use-1.0.0
// See LICENSE for an additional permission.

#include <juce_core/juce_core.h>

class Test_EndpointPairing : public TestSuite
{
public:
    Test_EndpointPairing ()
    : TestSuite ("EndpointPairing", "model")
    {
    }

    using Summary = endpointPairing::Summary;
    using Kind    = DeviceKind;

    void runTest () override
    {
        const Summary orbaIn { 1, "Orba", true, false };
        const Summary orbaOut { 2, "Orba", false, true };
        const Summary midi2 { 3, "Synth", true, true };

        test ("the two halves of a MIDI 1.0 device pair with each other, from either side",
              [&] ()
              {
                  const std::vector<Summary> all { orbaIn, midi2, orbaOut };
                  const auto fromIn  = endpointPairing::pair (all, 1);
                  const auto fromOut = endpointPairing::pair (all, 2);
                  expect (fromIn.kind == Kind::midi1Paired);
                  expectEquals (fromIn.partner, 2);
                  expect (fromOut.kind == Kind::midi1Paired);
                  expectEquals (fromOut.partner, 1);
              });

        test ("a bidirectional endpoint is UMP, and so is an unknown index",
              [&] ()
              {
                  const std::vector<Summary> all { orbaIn, midi2, orbaOut };
                  expect (endpointPairing::pair (all, 3).kind == Kind::ump);
                  expect (endpointPairing::pair (all, 99).kind == Kind::ump);
              });

        test ("a lone input or a lone output is an unpaired MIDI 1.0 half, not UMP",
              [&] ()
              {
                  const auto loneIn = endpointPairing::pair ({ orbaIn, midi2 }, 1);
                  expect (loneIn.kind == Kind::midi1Unpaired);
                  expectEquals (loneIn.partner, -1);
                  expect (endpointPairing::pair ({ orbaOut, midi2 }, 2).kind == Kind::midi1Unpaired);
              });

        test ("an endpoint that goes both ways over a byte stream is a MIDI 1.0 device on its own, whatever its name",
              [&] ()
              {
                  const Summary windowsOrba { 7, "Orba", true, true, true };
                  const std::vector<Summary> all { windowsOrba, midi2, orbaIn, orbaOut, Summary { 8, "Orba", true, true, true } };
                  const auto result = endpointPairing::pair (all, 7);
                  expect (result.kind == Kind::midi1Single);
                  expectEquals (result.partner, -1);
                  expect (endpointPairing::pair (all, 8).kind == Kind::midi1Single);
                  expect (endpointPairing::pair (all, 3).kind == Kind::ump);
                  expect (endpointPairing::pair (all, 1).kind == Kind::midi1Paired, "it does not get in a pair's way");
              });

        test ("one-way ports pair as before over a byte stream, as older macOS reports them",
              [&] ()
              {
                  const std::vector<Summary> all { Summary { 1, "Orba", true, false, true },
                                                   Summary { 2, "Orba", false, true, true } };
                  expect (endpointPairing::pair (all, 1).kind == Kind::midi1Paired);
                  expectEquals (endpointPairing::pair (all, 1).partner, 2);
              });

        test ("halves with different names do not pair",
              [&] ()
              {
                  const std::vector<Summary> all { orbaIn, Summary { 4, "Other", false, true } };
                  expect (endpointPairing::pair (all, 1).kind == Kind::midi1Unpaired);
                  expect (endpointPairing::pair (all, 4).kind == Kind::midi1Unpaired);
              });

        test ("three ports sharing a name are ambiguous, from each of them",
              [&] ()
              {
                  const std::vector<Summary> all { orbaIn, orbaOut, Summary { 5, "Orba", true, false } };
                  for (int i : { 1, 2, 5 })
                      expect (endpointPairing::pair (all, i).kind == Kind::midi1Ambiguous);
              });

        test ("two devices with the same name are ambiguous, and nothing is paired",
              [&] ()
              {
                  const std::vector<Summary> all { orbaIn, orbaOut, Summary { 5, "Orba", true, false },
                                                   Summary { 6, "Orba", false, true } };
                  for (int i : { 1, 2, 5, 6 })
                  {
                      const auto result = endpointPairing::pair (all, i);
                      expect (result.kind == Kind::midi1Ambiguous);
                      expectEquals (result.partner, -1);
                  }
              });
    }
};

static Test_EndpointPairing test_EndpointPairing;
